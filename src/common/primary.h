#pragma once
#include "../metal/volume.h"

// Keep the lens and shutter draws identical in the CPU and pipelined paths.
// The shore renderer deliberately consumes its own interleaved RNG stream.
struct LensSamples {
    float rt, rx, ry, ra, rb;
    explicit LensSamples(RNG &g) : rt(g()), rx(g()), ry(g()), ra(g()), rb(g()) {}
    void ray(const vector<Camera> &samples, int i, int j, int k, float timeOffset, V &o, V &d) const {
        float x = i + frac(rx + .754877666f * k), y = j + frac(ry + .569840296f * k);
        int count = int(samples.size());
        int id = min(count - 1, int(count * frac(rt + (k + timeOffset) / spp)));
        phaseS = (id + .5f) / count;
        const Camera &s = samples[id];
        o = s.o;
        d = s.dir(x, y);
        if (aperture > 0) {
            float rad = aperture * sqrtf(frac(ra + k * .414213562f)), a = tau * frac(rb + k * .324717957f);
            V delta = rad * (s.x * cosf(a) + s.y * sinf(a));
            d = norm(d * focus - delta);
            o += delta;
        }
    }
};

RNG pixelRNG(uint32_t index) { return {hash1(index) ^ hash1(frameID + 532)}; }
float fogJitter(int i, int j) {
    return frac(52.982f * frac(.06711056f * i + .00583715f * j + frameID * .012367f));
}
float seaDistance(V o, V d) {
    float t = d.y < 0 ? -o.y / d.y : 1.e6f;
    return t < 120000.f ? t : 1.e6f;
}

int metalSteps() {
    const char *e = getenv("ASTRA_METAL");
    if (!e || !strcmp(e, "0")) return 0;
#ifdef ASTRA_HAS_METAL
    for (int n : {1, 2, 4, 8}) {
        if (to_string(n) == e) return n;
    }
    throw invalid_argument("ASTRA_METAL must be 0, 1, 2, 4 or 8.");
#else
    throw runtime_error("This build does not include Metal.");
#endif
}

VolumeVec pack(V p) { return {p.x, p.y, p.z}; }
V unpack(VolumeVec p) { return V(p.x, p.y, p.z); }

VolumeParams volumeParams(float quality, float dark, float awake) {
    return {pack(sun), pack(solar), pack(wind), pack(shadeX), pack(shadeY), pack(shadeCtr),
            pack(shear), pack(cbase), pack(core), pack(gold), shot, SM, CW, CH, invdx, cscale,
            cy, haze, cover, timeS, dark, awake, quality};
}

// --check runs a short CPU/GPU comparison without building the film world.
// Use a partial thread group, negative noise coordinates and nonuniform maps.
void checkVolume(float dark = 0, float awake = 0) {
    int steps = metalSteps();
    if (!steps) return;
#ifdef ASTRA_HAS_METAL
    initnoise();
    for (int i = 0; i < C * C * C; i++) billow[i] = .42f * (rnd(i + 70) - .5f);
    lighting();
    wind = {19, 0, -7};
    shadeX = norm(cross(Y, sun));
    shadeY = cross(sun, shadeX);
    SM = 32;
    invdx = SM / 24000.f;
    shmap.resize(SM * SM);
    for (int i = 0; i < SM * SM; i++) shmap[i] = 5000 * rnd(i + shot);
    CW = 32;
    CH = 16;
    cscale = CW / 80000.f;
    cy = CH / 8200.f;
    cbase = V(-40000, 0, -40000);
    shear = sun / sun.y;
    ctex.resize(CW * CW * CH);
    for (size_t i = 0; i < ctex.size(); i++) ctex[i] = hash1(i) % 8192;

    constexpr int count = 193;
    VolumeParams p = volumeParams(.7f / steps, dark, awake);
    gpu::begin(p, count, shmap.data(), ctex.data(), table, billow, true);
    int slot = shot % 2;
    VolumeRay *rays = gpu::inputs(slot);
    for (int i = 0; i < count; i++) {
        V o(-2700, 12 + 50 * i, -480);
        V d = norm(V(rnd(i) - .5f, rnd(i + 301) - .5f, 1));
        rays[i] = {pack(o), 3500 + 18000 * rnd(i + 12), pack(d), rnd(i + 93)};
    }
    gpu::submit(slot, count);
    const VolumeResult *out = gpu::finish(slot);
    float error = 0;
    for (int i = 0; i < count; i++) {
        auto r = rays[i];
        Fog ref = fogRay(unpack(r.o), unpack(r.d), r.dist, r.jitter, p.quality);
        float diff = len(unpack(out[i].c) - ref.c) + abs(out[i].T - ref.T);
        if (!(diff < .005f)) throw runtime_error("Metal atmospheric integral differs from CPU.");
        error = max(error, diff);
    }
    fprintf(stderr, "Metal vs CPU, take %d: %d rays, maximum linear error %.7g\n", shot, count, error);
#endif
}

// Reuse neighbouring rays' BVH and volume working sets within one core's cache.
// Small tiles allow faster cores to take more work without pinning any thread.
template<class Fn>
uint64_t tiles(int begin, int end, Fn fn) {
    uint64_t total = 0;
#pragma omp parallel for collapse(2) schedule(dynamic, 1) reduction(+ : total)
    for (int y = begin; y < end; y += 8)
        for (int x = 0; x < W; x += 32)
            for (int j = y; j < min(y + 8, end); j++)
                for (int i = x; i < min(x + 32, W); i++)
                    total += fn(i, j);
    return total;
}

bool sameDepth(float first, float next) {
    return abs(first - next) <= max(4.f, next * .072f);
}

// A packet often sees more than one surface through cables, mist and openings.
// Keep first rays contiguous for coherent reads and compact the rarer extra
// segments after them. Only new depths beyond the packet need a CPU march.
struct DepthRange {
    int extra, count;
};
struct VolumeCache {
    const VolumeResult *results;
    int pixel, exposures;
    DepthRange range;
    Fog operator[](int slot) const {
        int first = (slot == 0 ? pixel : range.extra + slot - 1) * exposures;
        if (exposures == 1) return {unpack(results[first].c), results[first].T};
        V c = 0;
        float T = 0;
        for (int k = 0; k < exposures; ++k) {
            c += unpack(results[first + k].c);
            T += results[first + k].T;
        }
        return {c / exposures, T / exposures};
    }
};

// Crossing a moving shadow during a single exposure can change scattering
// abruptly. Integrate each distinct depth over the shutter, independently
// of which stochastic lens sample happened to identify the surface first.
struct VolumeShutter {
    vector<Camera> views;
    int count;
    // The bridge ascent and retreat from the rings cross moving shadows.
    // Backlit cloud layers also need integration across the whole shutter.
    // Keep 1x as the reference for CPU comparisons.
    explicit VolumeShutter(int steps)
        : count((shot == 3 || shot == 6 || sampleCloudMotion()) && steps > 1 ? 16 : 1) {
        if (count == 1) return;
        for (int k = 0; k < count; k++) {
            float phase = (k + .5f) / count - .5f;
            views.push_back(take(local + phase * shutter[shot] * dt / duration[shot]));
        }
    }
    void write(VolumeRay *dest, int i, int j, VolumeRay r) const {
        if (count == 1) {
            *dest = r;
            return;
        }
        for (int k = 0; k < count; k++) {
            const auto &v = views[k];
            V d = v.dir(i + .5f, j + .5f);
            V end = unpack(r.o) - v.o + unpack(r.d) * r.dist;
            float dist = max(.002f, dot(end, d));
            float offset = frac(r.jitter + k * .61803398875f);
            dest[k] = {pack(v.o), dist, pack(d), offset};
        }
    }
};

// The CPU shades the previous band while Metal integrates the current band.
// No frame history is needed, including when resuming in the middle of a shot.
template<class First, int MaxDepths, class Prepare, class Shade>
uint64_t tracePixels(float quality, float dark, float awake, bool moving, Prepare prepare, Shade shade) {
#ifdef ASTRA_HAS_METAL
    if (int steps = metalSteps()) {
        const VolumeShutter shutterSamples(steps);
        const int exposures = shutterSamples.count;
        // Bound the double-buffered working set on the multi-pose shots.
        const int rows = exposures == 1 ? 48 : 16;
        int capacity = W * min(H, rows);
        VolumeParams p = volumeParams(quality, dark, awake);
        gpu::begin(p, capacity * MaxDepths * exposures, shmap.data(), ctex.data(), table, billow, moving);
        vector<DepthRange> depths[2];
        for (auto &band : depths) band.resize(capacity);
        vector<First> first[2];
        for (auto &band : first) band.resize(capacity);
        uint64_t total = 0;
        double wait = 0;
        int batches = (H + rows - 1) / rows;
        for (int b = 0; b <= batches; b++) {
            if (b < batches) {
                int slot = b % 2, start = b * rows, end = min(H, start + rows);
                VolumeRay *input = gpu::inputs(slot);
                atomic<int> used{(end - start) * W};
                tiles(start, end, [&](int i, int j) {
                    int idx = (j - start) * W + i;
                    VolumeRay rays[MaxDepths];
                    int n = prepare(i, j, first[slot][idx], rays);
                    shutterSamples.write(input + idx * exposures, i, j, rays[0]);
                    int extra = n > 1 ? used.fetch_add(n - 1, memory_order_relaxed) : 0;
                    for (int k = 1; k < n; k++)
                        shutterSamples.write(input + (extra + k - 1) * exposures, i, j, rays[k]);
                    depths[slot][idx] = {extra, n};
                    return 0;
                });
                gpu::submit(slot, used.load(memory_order_relaxed) * exposures);
            }
            if (!b) continue;
            int slot = (b - 1) % 2, start = (b - 1) * rows, end = min(H, start + rows);
            double before = omp_get_wtime();
            auto result = gpu::finish(slot);
            wait += omp_get_wtime() - before;
            total += tiles(start, end, [&](int i, int j) {
                int idx = (j - start) * W + i;
                return shade(i, j, &first[slot][idx], VolumeCache{result, idx, exposures, depths[slot][idx]});
            });
        }
        cerr << "Metal GPU " << gpu::seconds() << " s, wait " << wait << " s\n";
        return total;
    }
#endif
    return tiles(0, H, [&](int i, int j) { return shade(i, j, nullptr, VolumeCache{}); });
}
