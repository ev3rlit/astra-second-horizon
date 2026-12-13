#include <metal_stdlib>
#include "volume_types.h"
using namespace metal;
using V = float3;
inline float expf(float x) { return exp(x); }
inline float sqrtf(float x) { return sqrt(x); }
inline float len(V a) { return sqrt(dot(a,a)); }
inline float sat(float x) { return saturate(x); }
inline float sq(float x) { return x * x; }
inline float sm(float x) { return x * x * (3 - 2 * x); }
inline float ss(float a, float b, float x) { return sm(sat((x - a) / (b - a))); }
inline float pulse(float a, float b, float c, float d, float x) { return ss(a, b, x) * ss(d, c, x); }

struct Medium {
    V sun, solar, wind, shadeX, shadeY, shadeCtr, shear, cbase, core, gold;
    int shot, SM, CW, CH;
    float invdx, cscale, cy, haze, cover, timeS, darkening, wake;
    device const float *shmap;
    device const ushort *ctex;
    device const float *table;
    device const float *billow;

    float tab(int x, int y) {
        return table[(x & 1023) + 1024 * (y & 1023)];
    }
    float noise(V p) {
        int3 cell = int3(floor(p));
        float3 u = p - float3(cell);
        u = u * u * (3.f - 2.f * u);
        int x = cell.x + cell.z * 193;
        int y = cell.y + cell.z * 73;
        return mix(mix(mix(tab(x, y), tab(x + 1, y), u.x), mix(tab(x, y + 1), tab(x + 1, y + 1), u.x), u.y),
                   mix(mix(tab(x + 193, y + 73), tab(x + 194, y + 73), u.x),
                       mix(tab(x + 193, y + 74), tab(x + 194, y + 74), u.x), u.y), u.z);
    }
    float tex3(V p) {
        int3 cell = int3(floor(p));
        float3 w = p - float3(cell);
        int3 a = (cell & 127) * int3(1,128,16384);
        int3 b = ((cell+1) & 127) * int3(1,128,16384);
        return mix(
            mix(mix(billow[a.x+a.y+a.z], billow[b.x+a.y+a.z], w.x),
                mix(billow[a.x+b.y+a.z], billow[b.x+b.y+a.z], w.x), w.y),
            mix(mix(billow[a.x+a.y+b.z], billow[b.x+a.y+b.z], w.x),
                mix(billow[a.x+b.y+b.z], billow[b.x+b.y+b.z], w.x), w.y), w.z);
    }

#include "../common/atmosphere.h"
};

kernel void integrate(constant VolumeParams &u [[buffer(0)]],
                      device const float *shmap [[buffer(1)]],
                      device const ushort *ctex [[buffer(2)]],
                      device const float *table [[buffer(3)]],
                      device const float *billow [[buffer(4)]],
                      device const VolumeRay *rays [[buffer(5)]],
                      device float4 *results [[buffer(6)]],
                      uint id [[thread_position_in_grid]]) {
    Medium medium{u.sun, u.solar, u.wind, u.shadeX, u.shadeY, u.shadeCtr, u.shear, u.cbase, u.core, u.gold,
                  u.shot, u.SM, u.CW, u.CH, u.invdx, u.cscale, u.cy, u.haze, u.cover, u.timeS,
                  u.darkening, u.wake, shmap, ctex, table, billow};
    VolumeRay r = rays[id];
    auto fog = medium.fogRay(r.o, r.d, r.dist, r.jitter, u.quality);
    results[id] = float4(fog.c, fog.T);
}
