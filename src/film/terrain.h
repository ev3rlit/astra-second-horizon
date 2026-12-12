#pragma once
// Analytic derivatives for ridges
struct Ht {
    float h, x, z;
    Ht operator+(Ht a) const { return {h + a.h, x + a.x, z + a.z}; }
    Ht operator*(float a) const { return {h * a, x * a, z * a}; }
};
Ht dn(float x, float z) {
    int i = floorf(x), j = floorf(z);
    float u = x - i, v = z - j, a = tab(i, j), b = tab(i + 1, j) - a, c = tab(i, j + 1) - a,
          d = tab(i + 1, j + 1) - b - c - a;
    return {a + b * sm(u) + c * sm(v) + d * sm(u) * sm(v), 6 * u * (1 - u) * (b + d * sm(v)),
            6 * v * (1 - v) * (c + d * sm(u))};
}
float crags(float x, float z, float step) {
    x += fb(x * .00031f + 2.7f, z * .00031f, 5) * 1700;
    z += fb(x * .00034f, z * .00034f + 7, 5) * 1600;
    float c = .89f, s = .456f, wl = 5500, a = 1, w = 1;
    Ht sum = {0, 0, 0};
    for (int i = 0; i < 14 && wl > step * .5f; i++) {
        Ht v = dn((c * x + s * z) / wl + 78 + i * 3.45f, (c * z - s * x) / wl + 18 + i * 7.81f);
        float b = 2 * v.h - 1, ab = sqrtf(b * b + .0002f);
        float r = 1 - ab;
        float slope = -4 * r * b / ab / wl;
        sum = sum + Ht{r * r, (v.x * c - v.z * s) * slope, (v.x * s + v.z * c) * slope} * (a * w);
        w = mix(.24f, 1.f, sat(r * r * w * 2.4f));
        float t = c;
        c = c * .60f - s * .8f;
        s = s * .60f + t * .8f;
        a *= .478f;
        wl *= .493f;
    }
    return sum.h;
}
float stream(float z) {
    return 850 * sinf(.00048f * z) + 380 * sinf(.00125f * z) + 135 * sinf(.00264f * z);
}
float terrain(float x, float z, float step) {
    float dist = fabsf(x - stream(z) * ss(720, 4500, z));
    float valley = abs(x + 1300 * sinf(z * .00037f) + 6500 * ss(19000, 44000, z) * sinf(z * .00018f));
    float basin = ss(950, 6800, valley + 2700 * fb(x * .00036f, z * .00036f, 4));
    float foothill = ss(220, 3600, dist + 830 * fb(z * .001f, x * .001f, 4));
    float rugged = crags(x, z, step);
    float broad = ss(-.25f, .26f, fb(x * .00008f + 5, z * .000072f + 7, 4));
    float mtn = (.085f + .72f * rugged) * (basin * (1450 + broad * 2450) + foothill * 430);
    float coast = fb(x * .0038f, z * .0038f, 8, .53f);
    float h = mtn + min(60.f, (dist - 190) * .07f) + coast * max(24.f, 88 * ss(100, 950, dist));
    if (shot == 0 || shot == 7) {
        float r = hypotf(x, z);
        if (r < 580) {
            float f = fb(x * .13f, z * .13f, 8, .54f);
            float beach = -.21f - .064f * z + .11f * x + f * 1.15f + fb(x * .64f + 7, z * .64f, 7, .54f) * .26f;
            beach = max(beach, -1.5f) + fb(x * .047f + 8, z * .047f, 5) * min(7.f, r * .034f);
            h = mix(beach, h, ss(95, 580, r));
        }
    }
    if (shot == 6) {
        float rock = ss(3600, 20500, abs(x)) * ss(0, 21000, -z);
        h += (.025f + 1.04f * rugged) * (1650 + 2950 * broad) * rock;
    }
    if (shot == 8) {
        float q = abs(x - (1150 - 6400 * sinf(z * .000093f)));
        float fade = ss(1440, 6300, q);
        h *= 1 - .38f * expf(-sq((x - 2500) * .00028f) - sq((z + 15700) * .0004f));
        h = h * (.111f + .889f * fade) - 115 * (1 - fade);
    }
    return h;
}
void makeLand(V origin, float step, int n, float maxrad) {
    // square rings with edge stitching, centered on camera path
    int prev = 0;
    for (int l = 0; l < 24; l++, step *= 2) {
        int first = land.v.size(), L = n * 2 + 1;
        land.v.resize(first + L * L);
        auto index = [&](int i, int j) { return first + (j + n) * L + i + n; };
#pragma omp parallel for schedule(dynamic, 8)
        for (int j = -n; j <= n; j++)
            for (int i = -n; i <= n; i++) {
                int k = max(abs(i), abs(j));
                if (l && k < n / 2) continue;
                float x = origin.x + step * i, z = origin.z + step * j;
                V p(x, terrain(x, z, step), z);
                if (l && k == n / 2) p = land.v[prev + (j * 2 + n) * L + i * 2 + n].p;
                land.v[index(i, j)].p = p;
            }
        for (int j = -n; j < n; j++)
            for (int i = -n; i < n; i++) {
                int h = n / 2;
                if (l && max(abs(i * 2 + 1), abs(j * 2 + 1)) < n) continue;
                int a = index(i, j), b = a + 1, c = b + L, d = a + L;
                auto mid = [&](int x, int z) { return prev + (z + n) * L + x + n; };
                if (l && abs(2 * i + 1) < n && (j == h || j == -h - 1)) {
                    if (j == h) {
                        int e = mid(2 * i + 1, n);
                        land.tri(a, e, d, LAND);
                        land.tri(e, c, d, LAND);
                        land.tri(e, b, c, LAND);
                    } else {
                        int e = mid(2 * i + 1, -n);
                        land.tri(d, e, a, LAND);
                        land.tri(e, b, a, LAND);
                        land.tri(e, c, b, LAND);
                    }
                } else if (l && abs(2 * j + 1) < n && (i == h || i == -h - 1)) {
                    if (i == h) {
                        int e = mid(n, 2 * j + 1);
                        land.tri(a, b, e, LAND);
                        land.tri(e, b, c, LAND);
                        land.tri(e, c, d, LAND);
                    } else {
                        int e = mid(-n, 2 * j + 1);
                        land.tri(b, a, e, LAND);
                        land.tri(e, a, d, LAND);
                        land.tri(e, d, c, LAND);
                    }
                } else if (abs(land.v[a].p.y - land.v[c].p.y) < abs(land.v[b].p.y - land.v[d].p.y))
                    land.quad(a, b, c, d, LAND);
                else
                    land.quad(b, c, d, a, LAND);
            }
        prev = first;
        if (step * n >= maxrad) break;
    }
    land.normals();
    timer("terrain");
}
void stone(V p, float r, RNG &g) {
    float a = g.r(0, tau), tilt = g.r(-.56f, .56f);
    const float scaleRand0 = g.r(.46f, 1.1f);
    const float scaleRand1 = g.r(.36f, 1.12f);
    V scale = V(1, scaleRand1, scaleRand0) * r;
    int n = r > .35f ? 22 : r > .1f ? 12 : 6, h = r > .35f ? 12 : r > .1f ? 7 : 3, start = rocks.v.size();
    V seed = g.sphere() * 170;
    for (int j = 0; j <= h; j++) {
        int a0 = rocks.v.size();
        for (int i = 0; i < n; i++) {
            const float vRand0 = g.r(-.29f, .29f);
            const float vRand1 = g.r(-.24f, .24f);
            V v = rotY(rotX(Z, (vRand1 + j) * 2.6f / h - 1.3f), tau * (i + vRand0) / n);
            v *= 1 / (.66f + .34f * max({abs(v.x), abs(v.y), abs(v.z)}));
            v *= 1 + fb(v * 1.9f + seed, 5) * .69f;
            rocks.add(p + rotY(rotZ(v * scale, tilt), a));
            rocks.v.back().n = norm(rotY(rotZ(v / scale, tilt), a));
        }
        if (j) rocks.join(a0 - n, a0, n, ROCK);
    }
    rocks.cap(start, n, ROCK);
    rocks.cap(start + h * n, n, ROCK);
}
void scree() {
    RNG g{377};
    for (int i = 0; i < 62000; i++) {
        float d = powf(g(), 2.1f), x = g.r(-1, 1) * (7 + 100 * d), z = g.r(-6, 12) + 80 * d;
        float e = terrain(x, z, .01f);
        float r = .012f * powf(1 - g() * .9998f, -.64f) * (1 + 4 * d);
        r = min(r, 2.5f);
        if (e < -.85f * r || e > 4 || abs(x) < 1.4f && r > .32f) continue;
        if (fb(x * .36f, z * .36f, 3) + g.r(-.15f, .15f) < -.015f) continue;
        stone(V(x, e, z), r, g);
    }
    for (int j : {-1, 1})
        for (int i = 0; i < 1600; i++) {
            float z = g.r(6, 330), x = j * g.r(6, 80) * (.32f + z / 70);
            float r = g.r(.35f, 1.6f) * (1 + .022f * z) * sq(g());
            float y = terrain(x, z, .15f);
            if (y > -r * .65f) stone(V(x, y, z), r, g);
        }
    timer("rocks");
}
