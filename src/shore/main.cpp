#include "base.h"
#include "geo.h"
#include "terrain.h"
#include "city.h"
#include "crown.h"
#include "details.h"
#include "road.h"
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
#include "reflection.h"
void render() {
    cam = take(local);
    moveRocks();
    wind = V(19, 0, -7) * timeS;
    footprint = cam.tanfov * 2 / W;
    frame.resize(W * H);
    aperture = 0;
    focus = 1000;
    if (shot == 0 || shot == 7) {
        aperture = shot == 0 ? .014f : .018f;
        focus = mix(5.f, 420.f, powf(ss(.36f, .64f, local), 5.f));
        if (shot == 7) focus = 440;
    }
    vector<Camera> samples;
    int count = 1024;
    for (int k = 0; k < count; k++)
        samples.push_back(take(local + ((k + .5f) / count - .5f) * shutter[shot] * dt / duration[shot]));
    vector<Pass> layers(W * H);
    vector<WaterLight> lights(W * H);
    vector<float> radius(W * H);
    cerr << cam.o << " fwd " << cam.f << "\n";
    float densityStep = (Q ? .79f : 1.36f) / max(1, metalSteps());
    struct First {
        V o, d;
        float phase;
        Hit h;
    };
    auto primary = [](V o, V d) {
        float sea = seaDistance(o, d);
        return trace(o, d, .002f, sea > .002f && sea < 120000.f ? sea + .01f : 500000.f);
    };
    auto prepare = [&](int i, int j, First &first, VolumeRay (&rays)[1]) {
        V o, d;
        RNG g = pixelRNG(i + j * W);
        LensSamples lens(g);
        lens.ray(samples, i, j, 0, .35f * g(), o, d);
        first = {o, d, phaseS, primary(o, d)};
        rays[0] = {pack(o), min(first.h.t, seaDistance(o, d)), pack(d), fogJitter(i, j)};
        return 1;
    };
    auto shade = [&](int i, int j, const First *first, VolumeCache volume) {
        uint32_t index = i + j * W;
        RNG g = pixelRNG(index);
        LensSamples lens(g);
        float jitter = fogJitter(i, j);
        V sum = 0;
        Fog fog[4];
        float distance[4] = {};
        int slots = 0;
        Pass accum;
        WaterLight light;
        for (int k = 0; k < spp; k++) {
            V o, d;
            Hit h;
            float offset = .35f * g();
            if (!k && first) {
                o = first->o;
                d = first->d;
                phaseS = first->phase;
                h = first->h;
            } else {
                lens.ray(samples, i, j, k, offset, o, d);
                h = primary(o, d);
            }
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
            else if (sea) {
                V glow = 0;
                c = water(o, d, t, g, glow);
                light.emission += glow * fog[f].T;
                light.coverage++;
            } else if (h.m < 0)
                c = sky(o, d);
            else {
                c = surface(o, d, h, g, false, &indirect, &ao);
                accum.diffuse += indirect * fog[f].T;
                accum.ao += ao;
                accum.n += h.n;
                accum.w++;
                accum.z += h.t;
            }
            sum += fog[f].apply(c);
        }
        frame[index] = sum / spp;
        lights[index] = {light.emission / spp, light.coverage / spp};
        if (aperture > 0) radius[index] = aperture * abs(1.f / focus - 1.f / distance[0]) / footprint;
        if (accum.w) {
            accum.ao /= accum.w;
            accum.z /= accum.w;
            accum.n = norm(accum.n);
            accum.diffuse *= 1.f / spp;
        }
        layers[index] = accum;
        phaseS = .5f;
        return spp;
    };
    tracePixels<First, 1>(densityStep, 0, 0, false, prepare, shade);
    timer("trace");
#pragma omp parallel for
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            int k = j * W + i;
            frame[k] += waterCorrection(lights, W, H, i, j);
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

constexpr bool shoreline = true;
void checkRenderer() {
    arch.add(V(-1, -1, 5));
    arch.add(V(1, -1, 5));
    arch.add(V(0, 1, 5));
    arch.tri(0, 1, 2, BASALT);
    commit();
    if (abs(trace(V(0), Z).t - 5.f) > .001f) throw runtime_error("Ray test failed");
    checkVolume();
    // A bright edge, a fractional pixel and a dry pixel, including the image boundary.
    for (int width : {96, 2592}) {
        vector<WaterLight> lights(width);
        lights[0] = {V(1, 2, 3), 1};
        lights[1].coverage = .25f;
        V spread = waterCorrection(lights, width, 1, 1, 0);
        if (spread.x <= 0 || len(spread + waterCorrection(lights, width, 1, 0, 0)) > 1e-6f ||
            len(waterCorrection(lights, width, 1, 2, 0)) > 0)
            throw runtime_error("Water light conservation test failed");
    }
}
#include "driver.h"
