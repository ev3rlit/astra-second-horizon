// Metal is confined to the atmospheric integral. Geometry, motion blur, the
// adaptive sampling decision, reflections and post remain in the C++ renderer.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <vector>
#include "volume.h"

namespace {
const char *source =
#include "volume_source.inc"
;

void require(bool ok, const char *message, NSError *error = nil) {
    if (ok) return;
    if (error) fprintf(stderr, "%s\n", error.localizedDescription.UTF8String);
    throw std::runtime_error(message);
}

// Split long exposures into short commands so the display compositor can run
// between them. The kernel has no cross-ray dependencies or reductions.
constexpr int chunk = 32768;
struct Job {
    id<MTLCommandBuffer> command;
    int start, count;
};
struct Batch {
    id<MTLBuffer> input, output;
    std::vector<Job> pending;
};

struct Integrator {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLComputePipelineState> pipeline;
    id<MTLBuffer> shadow, depth, noise, cloud;
    Batch batches[2];
    VolumeParams params{};
    double elapsed = 0, lastEnd = 0;

    Integrator() {
        @autoreleasepool {
            device = MTLCreateSystemDefaultDevice();
            require(device && device.hasUnifiedMemory, "Metal requires a unified-memory GPU.");
            queue = [device newCommandQueue];
            require(queue, "Cannot create Metal command queue.");
            NSError *error = nil;
            MTLCompileOptions *options = [MTLCompileOptions new];
            options.languageVersion = MTLLanguageVersion3_0;
            id<MTLLibrary> lib = [device newLibraryWithSource:[NSString stringWithUTF8String:source]
                                                    options:options error:&error];
            require(lib, "Metal atmosphere did not compile.", error);
            id<MTLFunction> function = [lib newFunctionWithName:@"integrate"];
            require(function, "Missing Metal atmosphere kernel.");
            pipeline = [device newComputePipelineStateWithFunction:function error:&error];
            require(pipeline, "Cannot create Metal pipeline.", error);
            fprintf(stderr, "Metal atmosphere / %s / SIMD %lu\n", device.name.UTF8String,
                    (unsigned long)pipeline.threadExecutionWidth);
        }
    }
    id<MTLBuffer> allocate(size_t bytes) {
        id<MTLBuffer> buffer = [device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
        require(buffer, "Cannot allocate shared GPU buffer.");
        return buffer;
    }
    id<MTLBuffer> copy(const void *src, size_t bytes) {
        id<MTLBuffer> buffer = allocate(bytes);
        memcpy(buffer.contents, src, bytes);
        return buffer;
    }
    Job launch(Batch &b, int start, int count) {
        id<MTLCommandBuffer> command = [queue commandBuffer];
        id<MTLComputeCommandEncoder> e = [command computeCommandEncoder];
        require(e, "Metal encoder unavailable.");
        [e setComputePipelineState:pipeline];
        [e setBytes:&params length:sizeof(params) atIndex:0];
        [e setBuffer:shadow offset:0 atIndex:1];
        [e setBuffer:depth offset:0 atIndex:2];
        [e setBuffer:noise offset:0 atIndex:3];
        [e setBuffer:cloud offset:0 atIndex:4];
        [e setBuffer:b.input offset:start * sizeof(VolumeRay) atIndex:5];
        [e setBuffer:b.output offset:start * sizeof(VolumeResult) atIndex:6];
        NSUInteger width = std::min<NSUInteger>(128, pipeline.maxTotalThreadsPerThreadgroup);
        [e dispatchThreads:MTLSizeMake(count, 1, 1) threadsPerThreadgroup:MTLSizeMake(width, 1, 1)];
        [e endEncoding];
        [command commit];
        return {command, start, count};
    }
    bool completed(const Job &job) {
        id<MTLCommandBuffer> c = job.command;
        [c waitUntilCompleted];
        if (c.status != MTLCommandBufferStatusCompleted) return false;
        // Queued work can overlap. Do not count the same time interval twice.
        elapsed += std::max(0., c.GPUEndTime - std::max(lastEnd, c.GPUStartTime));
        lastEnd = std::max(lastEnd, c.GPUEndTime);
        return true;
    }
};

Integrator &context() {
    static Integrator integrator;
    return integrator;
}
} // namespace

namespace gpu {
void begin(const VolumeParams &p, int capacity, const float *shadow, const unsigned short *depth,
           const float *noise, const float *cloud, bool moving) {
    @autoreleasepool {
        auto &g = context();
        g.params = p;
        g.elapsed = g.lastEnd = 0;
        // A renderer process owns one shot. Only the orbiting geometry changes
        // the directional shadow buffer after the first frame.
        const size_t bytes = size_t(p.SM) * p.SM * sizeof(float);
        if (!g.shadow) {
            g.shadow = g.copy(shadow, bytes);
            g.depth = g.copy(depth, size_t(p.CW) * p.CW * p.CH * sizeof(unsigned short));
            g.noise = g.copy(noise, 1024 * 1024 * sizeof(float));
            g.cloud = g.copy(cloud, 128 * 128 * 128 * sizeof(float));
            for (auto &b : g.batches) {
                b.input = g.allocate(capacity * sizeof(VolumeRay));
                b.output = g.allocate(capacity * sizeof(VolumeResult));
            }
        } else if (moving) {
            memcpy(g.shadow.contents, shadow, bytes);
        }
    }
}

VolumeRay *inputs(int slot) {
    auto &b = context().batches[slot];
    require(b.pending.empty(), "Metal input still in use.");
    return static_cast<VolumeRay *>(b.input.contents);
}

void submit(int slot, int count) {
    @autoreleasepool {
        auto &g = context();
        auto &b = g.batches[slot];
        require(count > 0 && count * sizeof(VolumeRay) <= b.input.length, "Invalid Metal batch size.");
        require(b.pending.empty(), "Metal batch already submitted.");
        for (int start = 0; start < count; start += chunk)
            b.pending.push_back(g.launch(b, start, std::min(chunk, count - start)));
    }
}

const VolumeResult *finish(int slot) {
    @autoreleasepool {
        auto &g = context();
        auto &b = g.batches[slot];
        require(!b.pending.empty(), "No pending Metal batch.");
        for (const auto &job : b.pending) {
            if (g.completed(job)) continue;
            NSError *error = job.command.error;
            bool interrupted = ([error.domain isEqualToString:MTLCommandBufferErrorDomain] &&
                                error.code == MTLCommandBufferErrorTimeout) ||
                               [error.localizedDescription containsString:@"kIOGPUCommandBufferCallbackErrorImpactingInteractivity"];
            require(interrupted, "Metal atmosphere failed.", error);
            // Only a scheduling interruption is recoverable. Recompute every
            // ray of the failed job once from its unchanged input, or abort
            // before the CPU can read any of this batch's output.
            fprintf(stderr, "Metal retry of %d rays: %s\n", job.count, error.localizedDescription.UTF8String);
            [NSThread sleepForTimeInterval:.25];
            constexpr int small = chunk / 8;
            int end = job.start + job.count;
            for (int i = job.start; i < end; i += small) {
                auto retry = g.launch(b, i, std::min(small, end - i));
                if (!g.completed(retry))
                    require(false, "Metal atmosphere retry failed.", retry.command.error);
            }
        }
        b.pending.clear();
        return static_cast<const VolumeResult *>(b.output.contents);
    }
}
double seconds() { return context().elapsed; }
} // namespace gpu
