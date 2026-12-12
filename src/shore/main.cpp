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
    vector<float> radius(W * H);
    cerr << cam.o << " fwd " << cam.f << "\n";
#pragma omp parallel for schedule(dynamic, 2)
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            uint32_t index = i + j * W;
            RNG g{hash1(index) ^ hash1(frameID + 532)};
            float rt = g(), rx = g(), ry = g(), ra = g(), rb = g();
            float jitter = frac(52.982f * frac(.06711056f * i + .00583715f * j + frameID * .012367f));
            V sum = 0;
            Fog fog[4];
            float distance[4] = {};
            int slots = 0;
            Pass accum;
            for (int k = 0; k < spp; k++) {
                float x = i + frac(rx + .754877666f * k), y = j + frac(ry + .569840296f * k);
                Camera &s = samples[min(count - 1, int(count * frac(rt + (k + .35f * g()) / spp)))];
                phaseS = ((&s - samples.data()) + .5f) / count;
                V o = s.o, d = s.dir(x, y);
                if (aperture > 0) {
                    float rad = aperture * sqrtf(frac(ra + k * .414213562f)),
                          a = tau * frac(rb + k * .324717957f);
                    V delta = rad * (s.x * cosf(a) + s.y * sinf(a));
                    d = norm(d * focus - delta);
                    o += delta;
                }
                Hit h = trace(o, d, .002f);
                float t = d.y < 0 ? -o.y / d.y : 1e6f;
                bool sea = t < h.t && t < 120000;
                if (sea) h.t = t;
                int f = 0;
                while (f < slots && abs(distance[f] - h.t) > max(4.f, h.t * .072f))
                    f++;
                if (f == slots) {
                    if (slots == 4)
                        f = 3;
                    else
                        slots++;
                    fog[f] = fogRay(o, d, h.t, jitter, Q ? .79f : 1.36f);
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
            if (aperture > 0) radius[index] = aperture * abs(1.f / focus - 1.f / distance[0]) / footprint;
            if (accum.w) {
                accum.ao /= accum.w;
                accum.z /= accum.w;
                accum.n = norm(accum.n);
                accum.diffuse *= 1.f / spp;
            }
            layers[index] = accum;
        }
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

constexpr bool shoreline = true;
void checkTriangle() {
    arch.add(V(-1, -1, 5));
    arch.add(V(1, -1, 5));
    arch.add(V(0, 1, 5));
    arch.tri(0, 1, 2, BASALT);
    commit();
    if (abs(trace(V(0), Z).t - 5.f) > .001f) throw runtime_error("Ray test failed");
}
#include "driver.h"
