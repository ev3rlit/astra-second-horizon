#pragma once
// All lanes sample the same pixel at different times within the shutter.
// Homebrew Embree on Apple Silicon supports two NEON vectors per 8-ray packet.
#if defined(__AVX512F__) && !defined(ASTRA_PORTABLE)
constexpr int packetWidth = 16;
using RayBundle = RTCRayHit16;
auto const intersectBundle = rtcIntersect16;
#elif (defined(__AVX2__) || defined(ASTRA_HAS_METAL)) && !defined(ASTRA_PORTABLE)
constexpr int packetWidth = 8;
using RayBundle = RTCRayHit8;
auto const intersectBundle = rtcIntersect8;
#else
constexpr int packetWidth = 4;
using RayBundle = RTCRayHit4;
auto const intersectBundle = rtcIntersect4;
#endif
struct alignas(64) Packet {
    RayBundle r{};
    alignas(64) int valid[packetWidth];
    void write(int j, V o, V d, float phase) {
        auto &b = r.ray;
        b.org_x[j] = o.x;
        b.org_y[j] = o.y;
        b.org_z[j] = o.z;
        b.tnear[j] = .002f;
        b.dir_x[j] = d.x;
        b.dir_y[j] = d.y;
        b.dir_z[j] = d.z;
        b.time[j] = phase;
        b.mask[j] = ~0u;
        b.id[j] = 0;
        b.flags[j] = 0;
        // Water is opaque for primary rays. Keep a small overlap at the shoreline.
        float sea = d.y < 0 ? -o.y / d.y : 1.e6f;
        b.tfar[j] = sea > .002f && sea < 120000.f ? sea + .01f : 500000.f;
        r.hit.geomID[j] = RTC_INVALID_GEOMETRY_ID;
        valid[j] = -1;
    }
    void send(int count) {
        for (int j = count; j < packetWidth; j++)
            valid[j] = 0;
        RTCIntersectArguments a;
        rtcInitIntersectArguments(&a);
        a.flags = RTC_RAY_QUERY_FLAG_COHERENT;
        intersectBundle(valid, scene, &r, &a);
    }
    Hit read(int j, V &o, V &d) const {
        auto &b = r.ray;
        o = V(b.org_x[j], b.org_y[j], b.org_z[j]);
        d = V(b.dir_x[j], b.dir_y[j], b.dir_z[j]);
        phaseS = b.time[j];
        Hit h;
        if (r.hit.geomID[j] != RTC_INVALID_GEOMETRY_ID) {
            h.t = r.ray.tfar[j];
            auto &g = geo[r.hit.geomID[j]];
            auto &face = g.f[r.hit.primID[j]];
            h.ng = norm(V(r.hit.Ng_x[j], r.hit.Ng_y[j], r.hit.Ng_z[j]));
            h.mesh = r.hit.geomID[j];
            h.m = face.mat;
            h.id = r.hit.primID[j];
            if (dot(h.ng, d) > 0) h.ng = -h.ng;
            h.n = h.ng;
            if (h.m == LAND || h.m == VOIDMAT || h.m == ROCK) {
                auto &a = g.v[face.a];
                auto &b = g.v[face.b];
                auto &c = g.v[face.c];
                float u = r.hit.u[j], v = r.hit.v[j];
                h.n = norm(a.n * (1 - u - v) + b.n * u + c.n * v);
                if (h.m == ROCK) h.n = norm(mix(h.ng, h.n, .67f));
                h.ao = a.ao * (1 - u - v) + b.ao * u + c.ao * v;
            }
        }
        return h;
    }
};
