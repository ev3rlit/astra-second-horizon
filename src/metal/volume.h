#pragma once
#include "volume_types.h"

struct VolumeResult {
    VolumeVec c;
    float T;
};
static_assert(sizeof(VolumeResult) == 16);

namespace gpu {
void begin(const VolumeParams &params, int capacity, const float *shadow, const unsigned short *depth,
           const float *noise, const float *cloud, bool moving);
VolumeRay *inputs(int slot);
void submit(int slot, int count);
const VolumeResult *finish(int slot);
double seconds();
} // namespace gpu
