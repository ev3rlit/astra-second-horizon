#include "base.h"
#include "geo.h"
#include "packet.h"
#include "terrain.h"
#include "city.h"
#include "crown.h"
#include "details.h"
#include "road.h"
#include "great.h"
#include "ending.h"
#include "sky.h"
#include "shade.h"
#include "film.h"
#include "probe.h"
vector<V> frame;
struct Pass {
    V diffuse = 0, n = 0;
    float ao = 0, z = 0, w = 0;
};
#include "mist.h"
#include "primary.h"
void render() {
    cam = take(local);
    moveRocks();
    animate();
    if (!motion.empty()) makeShadow(shadeCtr, spanLen, true);
    wind = V(19, 0, -7) * timeS;
    footprint = cam.tanfov * 2 / W;
    mirrorPass();
    frame.resize(W * H);
    aperture = 0;
    focus = 1000;
    if (shot == 0 || shot == 7) {
        aperture = shot == 0 ? .014f : .018f;
        focus = mix(5.f, 420.f, powf(ss(.36f, .64f, local), 5.f));
        if (shot == 7) focus = 440;
    }
    float densityStep = Q ? ((shot == 6 || shot == 7) ? .624f : shot == 5 ? .717f : .685f) : 1.36f;
    vector<Camera> samples;
    int count = 1024;
    for (int k = 0; k < count; k++)
        samples.push_back(take(local + ((k + .5f) / count - .5f) * shutter[shot] * dt / duration[shot]));
    vector<Pass> layers(W * H);
    vector<float> radius(W * H);
    cerr << cam.o << " fwd " << cam.f << "\n";
    densityStep /= max(1, metalSteps());
    auto shoot = [&](Packet &package, int i, int j, const LensSamples &lens, int base, int end, int countS) {
        uint32_t seed = hash1(i + j * W + 43214) ^ hash1(frameID + 982);
        for (int u = base; u < end; u++) {
            float off = u < spp ? 0 : (countS == 2 * spp ? .5f : (u < 2 * spp ? .33333f : .66667f));
            V o, d;
            lens.ray(samples, i, j, u, .31f * rnd(seed + u) + off, o, d);
            package.write(u - base, o, d, phaseS);
        }
        package.send(end - base);
    };
    auto prepare = [&](int i, int j, Packet &first, VolumeRay (&rays)[4]) {
        RNG g = pixelRNG(i + j * W);
        shoot(first, i, j, LensSamples(g), 0, min(spp, packetWidth), spp);
        int slots = 0;
        const auto &r = first.r.ray;
        for (int k = 0; k < min(spp, packetWidth) && slots < 4; k++) {
            V o(r.org_x[k], r.org_y[k], r.org_z[k]), d(r.dir_x[k], r.dir_y[k], r.dir_z[k]);
            float hit = first.r.hit.geomID[k] != RTC_INVALID_GEOMETRY_ID ? r.tfar[k] : 1.e6f;
            float dist = min(hit, seaDistance(o, d));
            int f = 0;
            while (f < slots && !sameDepth(rays[f].dist, dist)) f++;
            if (f == slots) rays[slots++] = {pack(o), dist, pack(d), fogJitter(i, j)};
        }
        return slots;
    };
    auto shade = [&](int i, int j, const Packet *first, VolumeCache volume) {
        uint32_t index = i + j * W;
        RNG g = pixelRNG(index);
        LensSamples lens(g);
        float jitter = fogJitter(i, j);
        V sum = 0;
        Fog fog[4];
        float distance[4] = {};
        int slots = 0;
        Pass accum;
        int countS = spp;
        float sumL = 0, sumQ = 0;
        float theta = g(), height = g();
        Packet package;
        int base = -1, end = 0;
        for (int k = 0; k < countS; k++) {
            if (k == end) {
                base = k;
                end = min(countS, k + packetWidth);
                if (!base && first)
                    package = *first;
                else
                    shoot(package, i, j, lens, base, end, countS);
            }
            V o, d;
            Hit h = package.read(k - base, o, d);
            float t = seaDistance(o, d);
            bool sea = t < h.t;
            if (sea) h.t = t;
            int f = 0;
            while (f < slots && !sameDepth(distance[f], h.t))
                f++;
            if (f == slots) {
                bool cached = f < volume.range.count;
                if (slots == 4)
                    f = 3;
                else
                    slots++;
                fog[f] = cached ? volume[f] : fogRay(o, d, h.t, jitter, densityStep);
                distance[f] = h.t;
            }
            V indirect = 0;
            float ao = 1;
            V c;
            if (fog[f].T < .0011f)
                c = 0;
            else if (sea)
                c = water(o, d, t, g);
            else if (h.m < 0)
                c = sky(o, d);
            else {
                if (accum.w < 5) {
                    float z = 2.f * frac(height + accum.w * .2f) - 1.f;
                    float r = sqrtf(1.f - z * z), a = tau * (theta + .381966011f * accum.w);
                    V dir(r * cosf(a), r * sinf(a), z);
                    c = surface(o, d, h, g, false, &indirect, &ao, dir);
                    accum.ao += ao;
                } else
                    c = surface(o, d, h, g, false, &indirect);
                accum.diffuse += indirect * fog[f].T;
                accum.n += h.n;
                accum.w++;
                accum.z += h.t;
            }
            if (shot >= 5 && shot <= 7) c += field(o, d, h.t, h.m == VOIDMAT);
            V radiance = fog[f].apply(c);
            sum += radiance;
            // Concentrate time, lens and subpixel samples on fast-moving geometry and fine highlights.
            if (k < spp) {
                float intensity = lum(radiance) + lum(indirect) * (.83f * fog[f].T);
                sumL += intensity;
                sumQ += sq(intensity);
                if (k + 1 == spp) {
                    float avg = sumL / spp;
                    float var = max(0.f, sumQ / spp - avg * avg);
                    float rel = var / sq(.061f + avg);
                    float r = frac(lens.rx + .434f * lens.ry);
                    if (rel > mix(.46f, 1.39f, r))
                        countS = 3 * spp;
                    else if (rel > mix(.035f, .20f, r))
                        countS = 2 * spp;
                }
            }
        }
        phaseS = .5f;
        frame[index] = sum / countS;
        if (aperture > 0) radius[index] = aperture * abs(1.f / focus - 1.f / distance[0]) / footprint;
        if (accum.w) {
            accum.ao /= min(5.f, accum.w);
            accum.z /= accum.w;
            accum.n = norm(accum.n);
            accum.diffuse *= 1.f / countS;
        }
        layers[index] = accum;
        return countS;
    };
    uint64_t scount = tracePixels<Packet, 4>(densityStep, darkening, wake, !motion.empty(), prepare, shade);
    cerr << "average SPP " << float(scount) / (W * H) << "\n";
    timer("trace");
#pragma omp parallel for
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            int k = j * W + i;
            auto &a = layers[k];
            if (!a.w) continue;
            float b = a.ao, w = 1;
            float dz = 1 / max(.0003f, a.z * .026f);
            for (int v = max(0, j - 3); v <= min(j + 3, H - 1); v++)
                for (int u = max(0, i - 3); u <= min(i + 3, W - 1); u++) {
                    auto &l = layers[v * W + u];
                    if (!l.w) continue;
                    float f = sq(sat(dot(a.n, l.n))) * sat(1 - abs(l.z - a.z) * dz) /
                              (1 + .26f * (sq(u - i) + sq(v - j)));
                    b += f * l.ao;
                    w += f;
                }
            frame[k] += a.diffuse * (b / w);
        }
    if (aperture > 0) {
        vector<V> tmp = frame;
#pragma omp parallel for
        for (int j = 0; j < H; j++)
            for (int i = 0; i < W; i++) {
                int k = j * W + i;
                float r = radius[k];
                if (r < .51f) continue;
                int h = min(6, 1 + int(r * .48f));
                float scale = min(2.4f, r * .355f);
                V sum = 0;
                float w = 0;
                for (int y = max(0, j - h); y <= min(j + h, H - 1); y++)
                    for (int x = max(0, i - h); x <= min(i + h, W - 1); x++) {
                        float m = expf(-.5f * (sq(x - i) + sq(y - j)) / sq(scale));
                        sum += tmp[y * W + x] * m;
                        w += m;
                    }
                frame[k] = sum / w;
            }
    }
    spray(layers);
    timer("filter");
}
#include "post.h"

constexpr bool shoreline = false;
void checkRenderer() {
    arch.add(V(-1, -1, 5));
    arch.add(V(1, -1, 5));
    arch.add(V(0, 1, 5));
    arch.tri(0, 1, 2, BASALT);
    commit();
    if (abs(trace(V(0), Z).t - 5.f) > .001f) throw runtime_error("Ray test failed");
    Packet packet;
    for (int i = 0; i < packetWidth; ++i)
        packet.write(i, V(0), Z, .5f);
    packet.send(packetWidth);
    V o, d;
    for (int i = 0; i < packetWidth; ++i)
        if (abs(packet.read(i, o, d).t - 5.f) > .001f) throw runtime_error("Packet test failed");
    cerr << "Primary packet: " << packetWidth << " lanes\n";
    for (shot = 1; shot <= 8; ++shot) {
        timeS = shot == 6 ? 13.12f : 5.42f;
        darkening = shot == 6 ? .85f : 0.f;
        wake = shot == 6 ? .64f : 0.f;
        checkVolume(darkening, wake);
    }
}
#include "driver.h"
