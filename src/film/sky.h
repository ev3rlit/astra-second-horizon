#pragma once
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
float litFog(V p) {
    p -= shadeCtr;
    float x = dot(p, shadeX) * invdx + SM * .5f, y = dot(p, shadeY) * invdx + SM * .5f;
    if (x < 0 || y < 0 || x >= SM - 1 || y >= SM - 1) return 1;
    int i = int(x), j = int(y);
    float z = dot(p, sun);
    const float *d = shmap.data() + i + j * SM;
    return mix(mix(float(d[0] < z), float(d[1] < z), x - i), mix(float(d[SM] < z), float(d[SM + 1] < z), x - i),
               y - j);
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
float dens(V p, bool coarse = false) {
    float y = p.y;
    if (y > 8100 || y < -50) return 0;
    // wind torn sea fog, low fractus, high storm clouds
    float fog = 0;
    if (y < 1250) {
        float h = y * .001f;
        float s = noise(p * V(.00032f, .0013f, .00035f) + 17.4f);
        float e = 1 - h * .78f + .28f * (s - .5f);
        if (e > .16f) {
            float t = tex3(p * V(.004f, .017f, .005f) + 36.7f);
            fog = .00018f * sq(e) * sat((s + .68f * t - .34f) * 2.7f);
        }
    }
    float low = pulse(460, 1130, 1270, 2410, y);
    float high = pulse(2490, 3700, 4600, 8100, y);
    bool upper = y >= 2490;
    float profile = upper ? high : low;
    if (y < 1770) {
        float thin = pulse(140, 420, 660, 1540, y);
        float s = noise(p * V(.00036f, .0019f, .00048f) + 5.7f);
        if (s > .39f) fog += .0014f * thin * sat((s + .81f * tex3(p * V(.007f, .033f, .009f)) - .668f) * 3);
    }
    if (profile < .001f) return fog;
    V q = upper ? p * V(.000136f, .00031f, .000133f) : p * V(.00026f, .00086f, .00023f) + 36.f;
    float l = noise(q * .43f + 11.5f);
    float f = .55f * noise(q) + .27f * l + .18f * noise(q * 2.18f + 32.7f);
    float den = f + profile * .31f - (upper ? .75f : .85f) + cover;
    if (shot == 7) den -= .152f * ss(.77f, .21f, abs(p.x) / (1700 + abs(p.z)));
    if (den < -.27f) return fog;
    V uv = q * 23.2f;
    den += .79f * tex3(uv);
    if (!coarse && den > -.108f) den += .32f * tex3(uv * 3.94f + 11.f) + .117f * tex3(uv * 13.3f);
    return fog + profile * sat(den * 4.6f) * (upper ? .0038f : .0041f);
}
int CW, CH;
float cscale, cy;
V cbase, shear;
vector<uint16_t> ctex;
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
float lightdepth(V p) {
    if (p.y > 8160) return 0;
    V pt = (p - shear * p.y - cbase) * cscale;
    float x = pt.x, y = max(0.f, p.y * cy), z = pt.z;
    if (x < 0 || z < 0 || x >= CW - 1 || z >= CW - 1) return .6f * ss(8000, 3000, p.y);
    if (y >= CH - 1) return 0;
    int a = x, b = y, c = z;
    x -= a;
    y -= b;
    z -= c;
    auto t = ctex.data() + (a + c * CW) * CH + b;
    auto at = [&](int k) { return t[k] + (t[k + 1] - t[k]) * y; };
    return mix(mix(at(0), at(CH), x), mix(at(CW * CH), at(CW * CH + CH), x), z) / 2048;
}
float cloudSun(V p) {
    return .085f + .915f * expf(-.76f * lightdepth(p - wind));
}
float hg(float g, float mu) {
    float f = 1 + g * g - 2 * g * mu;
    return (1 - g * g) / (f * sqrtf(f));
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
V lampPoint(float x, int k) {
    float u = clamp(x, -650.f, 650.f);
    float y = 1930.f + 103.f * sq(.5f * k - 1.f);
    return V(u, y + .049f * abs(u) + max(0.f, abs(u) - 366.f) * .49f, 11217.f + k * 658.f);
}
float arcLight(int k) {
    float x = timeS - (4.277f + k * .68432f);
    return ss(-.17f, .12f, x) * (.28f + .92f * expf(-sq((x - .09f) * 4.f)));
}
struct Fog {
    V c = 0;
    float T = 1;
    V apply(V l) const { return c + l * T; }
};
Fog fogRay(V o, V d, float dist, float jitter, float quality = 1) {
    float mu = dot(d, sun), phase = hg(.66f, mu), forward = hg(.88f, mu);
    V blue = V(.38f, .58f, .89f) * (.8f + .20f * mu * mu);
    V insun = solar * (.046f + .039f * phase + .009f * forward);
    V clight = solar * (.083f * hg(.49f, mu) + .057f * hg(.83f, mu));
    V cfill = solar * (.036f * hg(.32f, mu));
    float limit = min(dist, 160000.f);
    if (shot == 6) {
        quality *= .81f;
    }
    if (d.y < 0) limit = min(limit, (-120 - o.y) / d.y);
    if (d.y > 0) limit = min(limit, (60000 - o.y) / d.y);
    Fog f;
    float step = 0;
    for (float t = 0; t < limit && f.T > .0018f; t += step) {
        float y = o.y + d.y * t;
        step = (y > 8250 ? (670 + max(0.f, y - 8250) * .28f) : (y > 2450 ? 125.f : 55.f) + t * .009f) * quality;
        if (shot == 6 && y >= 8250 && y <= 14200) step = min(step, quality * (252 + t * .012f));
        if (t < 1200 && y < 1500) step = min(step, (12 + t * .065f) * quality);
        step = min(step, limit - t);
        V p = o + d * (t + step * jitter);
        float a = expf(-max(0.f, p.y) * .000187f);
        float air = (.000039f * a + .000047f * sq(sq(a)) + .0000047f * expf(-max(0.f, p.y) * .000062f)) * haze;
        float cloud = dens(p - wind);
        if (shot == 6 && p.y > 4200 && p.y < 14200) {
            // a break in the cloud deck
            if (p.z > -53000)
                cloud *= 1 - .89f * ss(-53000, -33000, p.z) * ss(-3000, -16200, p.z) *
                                 ss(17200, 6700, abs(p.x)) * ss(4700, 6060, p.y);
            float profile = pulse(4200, 6510, 7990, 14200, p.y);
            float s = noise(p * V(.000053f, .000193f, .000051f) + 43.06f);
            float h = s + .43f * tex3((p - wind * 2) * V(.0019f, .005f, .0017f));
            cloud += .000205f * profile * ss(.64f, .97f, h) * ss(6500, 27900, abs(p.x));
        }
        float sigma = air + cloud;
        float opacity = 1 - expf(-step * sigma);
        float shadow = litFog(p);
        float ld = lightdepth(p - wind);
        float direct = expf(-.76f * ld) * shadow;
        float vis = .09f + .91f * direct;
        V L = blue * (.35f + .65f * vis) + insun * vis;
        if (cloud > 0) {
            float multi = expf(-.128f * ld);
            float ambientFill = mix(.18f, .68f, ss(0, 6300, p.y));
            V G = V(.31f, .47f, .69f) * (ambientFill * (.23f + .77f * multi)) + clight * direct +
                  cfill * (multi * (.37f + .63f * shadow));
            L = mix(L, G, cloud / sigma);
        }
        if (shot == 6) {
            V q = core - p;
            float r = len(q);
            float a = (timeS - 12.91f) * 44200;
            float v = ss(21300, 0, abs(r - a));
            float light = (.023f * wake + .47f * v) * sq(64000 / max(28000.f, r));
            L += V(1, .34f, .103f) * (light * (.88f + .23f * mu));
        }
        f.c += L * (f.T * opacity);
        f.T *= 1 - opacity;
    }
    if (shot == 6) f.c *= mix(V(1), V(.177f, .265f, .38f), darkening);
    if (shot == 2) {
        V q = V(0, 1810, 11800) - o;
        float t = clamp(dot(q, d), 0.f, dist);
        float r = len(q - d * t);
        float power = .17f + 1.34f * expf(-sq((timeS - 6.26f) / .88f));
        float glow = (.29f / (1 + sq(r / 203)) + .051f / (1 + sq(r / 960.f))) * power;
        f.c += gold * glow;
        if (timeS > 4.09f && d.z > .17f) {
            for (int k = 0; k < 5; k++) {
                float power = arcLight(k);
                if (power < .001f) continue;
                float t = (11217.f + k * 658.f - o.z) / d.z;
                if (t < 0 || t > dist + 470.f) continue;
                V p = o + d * t;
                V diff = lampPoint(p.x, k) - p;
                float dist2 = dot(diff, diff) - sq(dot(diff, d));
                float flare = (.225f / (1 + dist2 / 2200.f) + .043f / (1 + dist2 / 49400.f));
                f.c += gold * (power * ss(-415, 12, dist - t) * ss(0, 224, t) * flare);
            }
        }
    }
    return f;
}
