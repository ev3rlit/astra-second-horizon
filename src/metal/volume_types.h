// Layout shared by the host and the runtime-compiled Metal library.
// A ray occupies two float4s. The return value is linear RGB and transmittance.
#ifdef __METAL_VERSION__
using VolumeVec = metal::packed_float3;
#else
struct VolumeVec { float x, y, z; };
#endif
struct VolumeParams {
    VolumeVec sun, solar, wind, shadeX, shadeY, shadeCtr, shear, cbase, core, gold;
    int shot, SM, CW, CH;
    float invdx, cscale, cy, haze, cover, timeS, darkening, wake, quality;
};
struct VolumeRay {
    VolumeVec o;
    float dist;
    VolumeVec d;
    float jitter;
};
static_assert(sizeof(VolumeParams) == 172, "Volume parameters layout");
static_assert(sizeof(VolumeRay) == 32, "Volume ray layout");
