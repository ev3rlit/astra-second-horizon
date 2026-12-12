#pragma once
V core(0, 36900, 37500);
float radius = 33500;
const V gold(1, .29f, .064f);
void blade(V foot, V dx, V dz, V rise, float top, float taper, int seed, int level) {
    // ribbed cleft
    RNG r{uint32_t(seed)};
    V y = rise;
    auto P = [&](float a, float b, float c) {
        return foot + dx * (a * mix(1.f, top, b)) + y * b + dz * (c * mix(1.f, taper, b));
    };
    auto B = [&](float x, float z, float w, float d, float a, float b, int m) {
        arch.beam(P(x, a, z), P(x, b, z), dx * (w * mix(1.f, top, a)), dz * (d * mix(1.f, taper, a)), m,
                  mix(1.f, top, b) / mix(1.f, top, a), mix(1.f, taper, b) / mix(1.f, taper, a));
    };
    B(0, 0, .81f, .89f, -.2f, .97f, BASALT);
    B(0, -.4f, .12f, .52f, 0, .96f, RIB);
    B(0, -.919f, .011f, .004f, .048f, .94f, SLIT);
    for (int sign : {1, -1}) {
        float s = sign;
        B(s * .518f, 0, .408f, 1, -.12f, 1, PLATE);
        B(s * .617f, 0, .419f, .82f, -.12f, .96f, BASALT);
        B(s * .89f, -.85f, .1f, .094f, -.12f, .98f, STEEL);
        B(s * .148f, -1.01f, .035f, .024f, .04f, .99f, BRASS);
        B(s * .55f, -1.02f, .32f, .036f, .072f, .82f, PLATE);
        B(s * .95f, .42f, .18f, .32f, .0f, .69f, PLATE);
        B(s * 1.11f, -.39f, .11f, .24f, -.1f, .56f, STEEL);
        B(s * 1.23f, -.51f, .048f, .063f, .046f, .67f, RIB);
        B(s * 1.19f, -.73f, .009f, .027f, .113f, .58f, BRASS);
        B(s * 1.305f, -.5f, .013f, .066f, .115f, .426f, STEEL);
        for (int i = 0; i < (level ? 68 : 14); i++) {
            float p = r.r(.07f, .92f), end = min(.998f, p + r.r(.014f, .18f)), a = r.r(.234f, .846f),
                  w = r.r(.007f, .073f);
            int m = r() < .17 ? STEEL : (r() < .27 ? RIB : PLATE);
            B(s * a, -1.052f, w, r.r(.011f, .054f), p, end, m);
            {
                const float draw0 = r.r(.007f, .052f);
                const float draw1 = r.r(-.8f, .78f);
                B(s * 1.03f, draw1, draw0, w, p, end, m);
            }
        }
        for (int i = 0; i < (level ? 36 : 7); i++) {
            float x = r.r(.28f, 1.22f), z = r.r(-.8f, .93f), hi = r.r(.79f, 1.053f);
            {
                const float draw0 = r.r(.41f, .7f);
                const float draw1 = r.r(.005f, .039f);
                const float draw2 = r.r(.005f, .037f);
                B(s * x, z, draw2, draw1, draw0, hi, RIB);
            }
        }
        if (level) {
            for (int i = 0; i < 19; i++) {
                float a = r.r(.11f, .76f), b = a + r.r(.035f, .137f);
                {
                    const float draw0 = r();
                    const float draw1 = r.r(-.7f, .8f);
                    const float draw2 = r.r(1.03f, 1.27f);
                    B(s * draw2, draw1, .009f, .014f, a, b, draw0 < .085f ? LIT : RIB);
                }
            }
            for (int i = 0; i < 9; i++) {
                float a = .09f + i * .093f;
                B(s * .54f, -1.057f, .31f, .025f, a, a + .0018f, RIB);
                B(s * .559f, -1.083f, .112f, .003f, a + .0017f, a + .0019f, EMBERS);
            }
            for (int j = 0; j < 26; j++) {
                float a = r.r(.02f, .13f), x = r.r(1.21f, 1.8f), z = r.r(-.82f, .71f);
                V h = P(s * 1.14f, a + .3f, z), l = P(s * x, a - .17f, z);
                arch.rod(h, l, r.r(.001f, .006f) * len(dx), CABLE, 4);
            }
        }
    }
}
void causeway(V start, V end, float w, float h, int n, int seed) {
    V x = norm(end - start), z = cross(x, Y), y = Y;
    float spanLen = len(end - start) / n;
    V step = (end - start) / n;
    RNG r{uint32_t(seed)};
    for (int k = 0; k < n; k++) {
        V a = start + step * k, b = a + step, c = a + .5f * step;
        float t = a.y;
        arch.beam(a - Y * (t * 1.3f), a, x * w * .4f, z * w * .84f, PLATE, .73f, .62f);
        arch.beam(a - Y * (t * .32f), a, x * w * .36f, z * w * .76f, BASALT, 1.7f, 1.22f);
        arch.box(c, x * (spanLen * .5f), y * h, z * w, BASALT);
        arch.box(c + y * h * 1.21f, x * (spanLen * .5f), y * h * .113f, z * w * .74f, STEEL);
        arch.box(c - y * h * 1.64f, x * (spanLen * .5f), y * h * .17f, z * w * .91f, PLATE);
        for (int s : {1, -1}) {
            arch.box(c + z * (w * 1.008f * s), x * (spanLen * .5f), y * h * .13f, z * w * .02f, RIB);
            arch.box(c + z * (w * 1.03f * s), x * (spanLen * .475f), y * h * .009f, z * w * .007f, EMBERS);
            arch.beam(a + z * (w * .85f * s) - Y * (t * 1.14f), a + z * (w * .85f * s) + Y * (h * 1.67f),
                      x * w * .09f, z * w * .2f, STEEL, .74f, .74f);
            for (int j = 0; j < 6; j++) {
                V p = c + z * (w * 1.02f * s) + step * r.r(-.49f, .49f) + Y * h * r.r(-1, 1);
                {
                    const float draw0 = r.r(.011f, .18f);
                    const float draw1 = r.r(.03f, .16f);
                    arch.box(p, x * spanLen * draw1, y * h * draw0, z * w * .07f, PLATE);
                }
            }
        }
        if (k % 5 == 1) {
            float ht = t * r.r(1.7f, 2.65f);
            blade(V(a.x, 0, a.z), x * w * 1.21f, z * w * 1.32f, Y * ht + x * ht * .052f, .39f, .48f, k + seed,
                  0);
        }
    }
}
void city() {
    for (int j : {-1, 1}) {
        float s = j;
        blade({s * 1570, 0, 11900}, X * 713 * s, Z * 1080, Y * 15400 + X * s * 2350 + Z * 3400, .53f, .71f,
              202 + j, 2);
        blade({s * 2400, 0, 13400}, X * 640 * s, Z * 1160, Y * 12720 + X * s * 2460 + Z * 3260, .46f, .66f,
              21 + j, 2);
        blade({s * 2700, 0, 10200}, X * 360 * s, Z * 560, Y * 5360 + X * s * 1640 + Z * 720, .37f, .41f,
              212 + j, 1);
        blade({s * 1070, 0, 9540}, X * 184 * s, Z * 210, Y * 2640 + X * s * 184 + Z * 330, .37f, .41f, 35 + j,
              1);
        for (int k = 0; k < 16; k++) {
            float a = (k + 1) * .155f;
            blade({s * (2020 + 1400 * k), 0, 15600 + 840.f * k}, X * (430 + 70 * cosf(a)), Z * 710,
                  Y * (9610 + 2750 * cosf(a)) + X * s * (2660 + 150 * k) + Z * 1250, .29f, .58f,
                  310 + 19 * k + j, k < 3);
        }
        causeway({s * 1200, 2140, 11540}, {s * 78500, 2140, 27500}, 160, 104, 51, 763 + j);
        causeway({s * 1120, 590, 9650}, {s * 53600, 590, -26600}, 69, 33, 75, 623 + j);
    }
    causeway({-1800, 2340, 12130}, {1800, 2340, 12130}, 275, 141, 1, 73);
}
