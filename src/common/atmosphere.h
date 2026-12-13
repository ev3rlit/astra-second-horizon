// One source for the CPU march and the Metal kernel. The two backends
// supply the same noise tables, shadow depths and preintegrated sunlight.
// The Metal include is inside a sampler with per-frame, read-only fields.
float litFog(V p) {
    p -= shadeCtr;
    float x = dot(p, shadeX) * invdx + SM * .5f, y = dot(p, shadeY) * invdx + SM * .5f;
    if (x < 0 || y < 0 || x >= SM - 1 || y >= SM - 1) return 1;
    int i = int(x), j = int(y);
    float z = dot(p, sun);
    auto d = &shmap[i + j * SM];
    return mix(mix(float(d[0] < z), float(d[1] < z), x - i), mix(float(d[SM] < z), float(d[SM + 1] < z), x - i),
               y - j);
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
#ifndef ASTRA_SHORE
    if (shot == 7) den -= .152f * ss(.77f, .21f, abs(p.x) / (1700 + abs(p.z)));
#endif
    if (den < -.27f) return fog;
    V uv = q * 23.2f;
    den += .79f * tex3(uv);
    if (!coarse && den > -.108f) den += .32f * tex3(uv * 3.94f + 11.f) + .117f * tex3(uv * 13.3f);
    return fog + profile * sat(den * 4.6f) * (upper ? .0038f : .0041f);
}
float cloudDepthAt(int k, float y) {
    return mix(float(ctex[k]), float(ctex[k + 1]), y);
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
    int t = (a + c * CW) * CH + b, next = t + CW * CH;
    return mix(mix(cloudDepthAt(t, y), cloudDepthAt(t + CH, y), x),
               mix(cloudDepthAt(next, y), cloudDepthAt(next + CH, y), x), z) / 2048;
}
float hg(float g, float mu) {
    float f = 1 + g * g - 2 * g * mu;
    return (1 - g * g) / (f * sqrtf(f));
}
#ifndef ASTRA_SHORE
V lampPoint(float x, int k) {
    float u = clamp(x, -650.f, 650.f);
    float y = 1930.f + 103.f * sq(.5f * k - 1.f);
    return V(u, y + .049f * abs(u) + max(0.f, abs(u) - 366.f) * .49f, 11217.f + k * 658.f);
}
float arcLight(int k) {
    float x = timeS - (4.277f + k * .68432f);
    return ss(-.17f, .12f, x) * (.28f + .92f * expf(-sq((x - .09f) * 4.f)));
}
#endif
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
#ifndef ASTRA_SHORE
    if (shot == 6) {
        quality *= .81f;
    }
#endif
    if (d.y < 0) limit = min(limit, (-120 - o.y) / d.y);
    if (d.y > 0) limit = min(limit, (60000 - o.y) / d.y);
    Fog f;
    float step = 0;
    for (float t = 0; t < limit && f.T > .0018f; t += step) {
        float y = o.y + d.y * t;
        step = (y > 8250 ? (670 + max(0.f, y - 8250) * .28f) : (y > 2450 ? 125.f : 55.f) + t * .009f) * quality;
#ifndef ASTRA_SHORE
        if (shot == 6 && y >= 8250 && y <= 14200) step = min(step, quality * (252 + t * .012f));
#endif
        if (t < 1200 && y < 1500) step = min(step, (12 + t * .065f) * quality);
        step = min(step, limit - t);
        V p = o + d * (t + step * jitter);
        float a = expf(-max(0.f, p.y) * .000187f);
        float air = (.000039f * a + .000047f * sq(sq(a)) + .0000047f * expf(-max(0.f, p.y) * .000062f)) * haze;
        float cloud = dens(p - wind);
#ifndef ASTRA_SHORE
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
#endif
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
#ifndef ASTRA_SHORE
        if (shot == 6) {
            V q = core - p;
            float r = len(q);
            float a = (timeS - 12.91f) * 44200;
            float v = ss(21300, 0, abs(r - a));
            float light = (.023f * wake + .47f * v) * sq(64000 / max(28000.f, r));
            L += V(1, .34f, .103f) * (light * (.88f + .23f * mu));
        }
#endif
        f.c += L * (f.T * opacity);
        f.T *= 1 - opacity;
    }
#ifndef ASTRA_SHORE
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
#endif
    return f;
}
