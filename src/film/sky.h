#pragma once
// The causeway, mountain pass, upper cloud bank and final view expose
// moving layers against backlit terrain or the disc. The corridor is sheltered.
inline bool sampleCloudMotion() {
    return shot == 8 || shot == 1 || shot == 4 || shot == 5 || shot == 7;
}

V wind;
float haze = 1, cover = 0, cloudlight = 1;
V shadeX, shadeY, shadeCtr;
int SM = 4096;
float invdx, spanLen;
vector<float> shmap, baseShadow;
void makeShadow(V center, float width, bool update = false) {
    shadeCtr = center;
    shadeX = norm(cross(Y, sun));
    shadeY = cross(sun, shadeX);
    SM = Q ? 10240 : 4096;
    spanLen = width;
    invdx = SM / width;
    if (update)
        shmap = baseShadow;
    else
        shmap.assign(SM * SM, -1e6f);
    for (int g : {0, 3, 1, 5}) {
        if (update && g != 5) continue;
        if (!update && g == 5 && motion.size()) baseShadow = shmap;
        auto &mesh = geo[g];
        vector<V> proj(mesh.v.size());
#pragma omp parallel for
        for (int i = 0; i < (int)proj.size(); i++) {
            V p = (update && g == 5 && movingBlur() ? mix(mesh.v[i].p, closeVerts[i].p, .5f) : mesh.v[i].p) -
                  center;
            proj[i] = {dot(p, shadeX) * invdx + SM * .5f, dot(p, shadeY) * invdx + SM * .5f, dot(p, sun)};
        }
#pragma omp parallel for schedule(dynamic, 1024)
        for (int i = 0; i < (int)mesh.f.size(); i++) {
            auto t = mesh.f[i];
            V a = proj[t.a], b = proj[t.b], c = proj[t.c];
            V lo = maxv(0, minv(a, minv(b, c))), hi = minv(SM - 1, maxv(a, maxv(b, c)));
            if (lo.x > hi.x || lo.y > hi.y) continue;
            V e = b - a, f = c - a;
            float det = e.x * f.y - e.y * f.x;
            if (abs(det) < .000001f) continue;
            float u = f.y / det, v = -f.x / det, w = -e.y / det, r = e.x / det;
            for (int j = ceilf(lo.y); j <= hi.y; j++)
                for (int k = ceilf(lo.x); k <= hi.x; k++) {
                    float s = (k - a.x) * u + (j - a.y) * v, l = (k - a.x) * w + (j - a.y) * r;
                    if (s >= 0 && l >= 0 && s + l <= 1) {
                        float z = a.z + s * e.z + l * f.z;
                        raiseDepth(shmap[j * SM + k], z);
                    }
                }
        }
    }
    timer("shadow");
}
constexpr int C = 128;
float billow[C * C * C];
int ci(int x, int y, int z) {
    return (x & 127) + 128 * (y & 127) + 16384 * (z & 127);
}
float tex3(V p, const float *arr = billow) {
    int x = floorf(p.x), y = floorf(p.y), z = floorf(p.z);
    float a = p.x - x, b = p.y - y, c = p.z - z;
    int x0 = x & 127, x1 = (x + 1) & 127, y0 = 128 * (y & 127), y1 = 128 * ((y + 1) & 127),
        z0 = 16384 * (z & 127), z1 = 16384 * ((z + 1) & 127);
    return mix(
        mix(mix(arr[x0 + y0 + z0], arr[x1 + y0 + z0], a), mix(arr[x0 + y1 + z0], arr[x1 + y1 + z0], a), b),
        mix(mix(arr[x0 + y0 + z1], arr[x1 + y0 + z1], a), mix(arr[x0 + y1 + z1], arr[x1 + y1 + z1], a), b), c);
}
void initCloud() {
    vector<float> randt(C * C * C);
    for (int i = 0; i < C * C * C; i++)
        randt[i] = rnd(i + 51535);
#pragma omp parallel for
    for (int k = 0; k < C * C * C; k++) {
        int x = k & 127, y = k >> 7 & 127, z = k >> 14;
        V p(x, y, z);
        float sum = 0, amp = .52f;
        for (int i = 8; i >= 1; i >>= 1) {
            V q = p / i;
            int u = floorf(q.x), v = floorf(q.y), w = floorf(q.z), mask = C / i - 1;
            float minr = 3;
            for (int a = -1; a < 2; a++)
                for (int b = -1; b < 2; b++)
                    for (int c = -1; c < 2; c++) {
                        int j = ci((u + a) & mask, (v + b) & mask, (w + c) & mask);
                        V l =
                            V(u + a, v + b, w + c) +
                            V(randt[j], randt[(j + 12937) % randt.size()], randt[(j + 256342) % randt.size()]) -
                            q;
                        minr = min(minr, dot(l, l));
                    }
            sum += amp * (.53f - sqrtf(minr));
            amp *= .55f;
        }
        billow[k] = sum;
    }
    timer("cloud noise");
}
int CW, CH;
float cscale, cy;
V cbase, shear;
vector<uint16_t> ctex;

#include "atmosphere.h"

void makeCloud(V center, float width, bool update = false) {
    CW = Q ? 1536 : 576;
    CH = Q ? 98 : 48;
    cscale = CW / width;
    cy = CH / 8200.f;
    cbase = V(center.x - width * .5f, 0, center.z - width * .5f);
    shear = sun / sun.y;
    ctex.resize(size_t(CW) * CW * CH);
#pragma omp parallel for schedule(dynamic, 4)
    for (int z = 0; z < CW; z++)
        for (int x = 0; x < CW; x++) {
            V o = cbase + V(x, 0, z) / cscale;
            float od = 0;
            int j = (x + z * CW) * CH;
            for (int k = CH - 1; k >= 0; k--) {
                V p = o + shear * ((k + .5f) / cy);
                od += dens(p, true) / (sun.y * cy);
                ctex[j + k] = min(65534.f, od * 2048);
            }
        }
    timer("cloud light");
}
float cloudSun(V p) {
    return .085f + .915f * expf(-.76f * lightdepth(p - wind));
}
V sky(V o, V d) {
    float mu = dot(d, sun);
    float h = sat(d.y + .026f);
    float alt = ss(2000, 41000, o.y);
    V zen = mix(V(.073f, .171f, .305f), V(.015f, .045f, .1f), alt);
    V horizon = mix(V(.66f, .76f, .9f), V(.23f, .39f, .60f), alt);
    V c = mix(zen, horizon, expf(-h * 4.3f)) * (.73f + .27f * mu * mu);
    c += solar * (.021f * hg(.68f, mu) + .011f * hg(.93f, mu));
    if (d.y > 0 && o.y < 15500) {
        V q = o + (d * ((15500 - o.y) / (d.y + .012f))) - wind * 3.2f;
        float a = fb(q.x * .000068f, q.z * .00026f, 7, .54f);
        float b = fb(q.x * .000135f + a, q.z * .00022f + 4, 6, .58f);
        c = mix(c, V(.53f, .59f, .68f) + solar * (.056f * hg(.54f, mu)),
                ss(-.09f, .22f, a + .55f * b) * .47f * ss(0, .12f, h));
    }
    c += solar * (45 * ss(.999930f, .999952f, mu));
    if (shot == 6) {
        // storm canopy
        V q = o + d * ((29400 - o.y) / (max(.01f, d.y) + .035f)) - wind * 3.f;
        float a = fb(q.x * .000023f + 7, q.z * .00006f, 6, .54f);
        float b = fb(q.x * .00008f + .7f * a, q.z * .00014f + .3f * a, 6, .55f);
        float r = ss(.058f, .41f, abs(d.x)) * (1 - ss(.87f, .98f, mu));
        float s = ss(-.23f, .2f, a + .61f * b) * r;
        c = mix(c, V(.138f, .246f, .39f) * (.67f + b * .72f + .29f * hg(.57f, mu)), s * .91f);
        c *= mix(V(1), V(.126f, .20f, .292f), darkening);
    }
    return c;
}
