#pragma once
#include "heartbeat.h"
struct Axis {
    V center, ux, uy, uz;
    Axis(V o, float flip, float tilt, float angle) : center(o) {
        auto rot = [&](V d) { return rotY(rotX(rotZ(d, angle * deg), tilt * deg), flip * deg); };
        ux = rot(X);
        uy = rot(Y);
        uz = rot(Z);
    }
    V N(float a) { return ux * sinf(a) - uy * cosf(a); }
    V T(float a) { return ux * cosf(a) + uy * sinf(a); }
    V P(float a, float R, float z) { return center + N(a) * R + uz * z; }
    void ring(float rad, float w, float z, float depth, float a, float b, int mat, int count = 0) {
        if (!count) count = max(1, int(ceilf(abs(b - a) * sqrtf(rad / max(1.f, w)) * .9f)));
        int start = arch.v.size();
        for (int i = 0; i <= count; i++) {
            float k = mix(a, b, i / float(count));
            int u = arch.square(P(k, rad, z), N(k) * w, uz * depth);
            if (i == 0 || i == count) arch.cap(u, 4, mat);
            if (i) arch.join(u - 4, u, 4, mat);
        }
    }
    void track(float r, float w, float z, int n, int seed) {
        RNG g{uint32_t(seed)};
        ring(r, w, z, w * 1.6f, 0, tau, BASALT, 720);
        ring(r - w * 1.1f, w * .071f, z - w * 1.57f, w * .13f, 0, tau, SLIT, 720);
        for (int i = 0; i < n; i++) {
            float t = tau * i / n, k = tau / n;
            ring(r, w * 1.33f, z, w * 2.1f, t, t + .87f * k, PLATE);
            if (r > 30000) {
                ring(r + w * 1.84f, w * .24f, z, w * 1.16f, t, t + k, RIB, 6);
                ring(r - w * 1.76f, w * .12f, z, w * .4f, t, t + k, BRASS, 6);
                for (int j = 0; j < 8; j++) {
                    float a = t + j * k / 8;
                    arch.box(P(a, r, z), T(a) * w * .093f, N(a) * w * 2.7f, uz * w * 2.17f, RIB);
                }
            }
            if (i % 3 == 0) {
                float d = w * g.r(2, 8);
                arch.beam(P(t, r - d, z), P(t, r + d, z), T(t) * w * 1.55f, uz * w * 2.4f, STEEL, .37f, .71f);
                for (int j = -3; j <= 3; j++) {
                    float a = t + j * .0037f;
                    {
                        const float draw0 = g.r(.47f, 1.12f);
                        const float draw1 = g.r(.57f, 1.6f);
                        arch.beam(P(a, r - d * draw1, z - w * 1.89f), P(a, r + d * draw0, z - w * .91f),
                                  T(a) * w * .165f, uz * w * .79f, j ? RIB : BRASS, .31f, .42f);
                    }
                }
            }
        }
    }
};
Axis axis(core, -7, 11, 0);
void crown() {
    RNG g{342};
    auto &A = axis;
    // ceramic black sun
    orb.uvball(core, marble, 384, VOIDMAT);
    int M = arch.v.size();
    A.track(16600, 145, 250, 120, 1832);
    spin(M, core, A.uz, -1.17f);
    M = arch.v.size();
    A.track(18400, 59, 400, 60, 158);
    A.ring(15300, 28, -50, 41, 0, tau, BRASS, 768);
    A.ring(15480, 13, 90, 13, 0, tau, SLIT, 768);
    spin(M, core, A.uz, 1.53f);
    M = arch.v.size();
    for (int j = 0; j < 9; j++) {
        float a = tau * (j - .38f) / 9, b = a + tau * .76f / 9;
        A.ring(20400, 680, 800, 1140, a, b, BASALT, 48);
        A.ring(20400, 540, 800, 1210, a + .02f, b - .02f, PLATE, 48);
        A.ring(20580, 50, -417, 22, a, b, SLIT, 44);
        for (int k = 0; k < 56; k++) {
            float t = mix(a, b, g()), r = g.r(19400, 21700), d = g.r(150, 430);
            {
                const float draw0 = g.r(160, 350);
                const float draw1 = g.r(60, 250);
                arch.box(A.P(t, r, -280), A.T(t) * d, A.N(t) * draw1, A.uz * draw0, k % 7 ? RIB : BRASS);
            }
        }
    }
    spin(M, core, A.uz, .56f);
    // split, stepped annulus
    A.track(29100, 301, 1000, 96, 222);
    A.track(38600, 159, -100, 120, 225);
    A.ring(39400, 31, -700, 70, 0, tau, STEEL, 1056);
    for (int j = 0; j < 24; j++) {
        float a = tau * (j - .5f) / 24, b = a + tau / 24;
        float h = 1 + .43f * cosf(a * 4);
        float w = g.r(860, 1560) * h;
        if (j == 12 || j == 11 || j == 13) w *= .43f;
        float z = g.r(-2200, 1300);
        A.ring(33300, w * 1.51f, z, 2850, a + .006f, b - .006f, BASALT, 17);
        A.ring(33300, w * 1.16f, z - 210, 3060, a + .026f, b - .020f, PLATE, 17);
        A.ring(33600, w * .058f, z - 3400, 220, a + .006f, b - .006f, BRASS, 18);
        A.ring(33600, w * .014f, z - 3620, 42, a + .008f, b - .008f, SLIT, 18);
        A.ring(31600, .35f * w, z + 1700, 3340, a - .016f, b - .026f, STEEL, 19);
        for (int k = 0; k < 113; k++) {
            float t = g.r(a, b), r = 33300 + g.r(-1.63f, 1.63f) * w, d = g.r(100, 1300);
            int m = g() < .1f ? STEEL : g() < .34f ? PLATE : RIB;
            {
                const float draw0 = g.r(120, 680);
                const float draw1 = g.r(45, 304);
                arch.box(A.P(t, r, z - 3030), A.T(t) * d, A.N(t) * draw1, A.uz * draw0, m);
            }
            if (k < 18) {
                float head = 33300 - w * 1.52f;
                {
                    const float draw0 = g.r(98, 740);
                    const float draw1 = g.r(43, 211);
                    const float draw2 = g.r(750, 3100);
                    arch.beam(A.P(t, head, z), A.P(t, head - draw2, z + 1050), A.T(t) * draw1, A.uz * draw0,
                              RIB, .27f, .32f);
                }
            }
        }
        for (int k = 0; k < 13; k++) {
            float t = a + (b - a) * k / 13;
            float L = 3600 + 1200 * cosf((k - 6) * .48f) + g.r(-800, 960);
            if (k == 6) L *= 1.66f;
            float u = k == 6 ? 570 : g.r(92, 272);
            arch.beam(A.P(t, 33000, z), A.P(t, 33000 + L, z + 1040), A.T(t) * u, A.uz * 2170, BASALT, .61f,
                      .51f);
            arch.beam(A.P(t, 33000, z - 2100), A.P(t, 32800 + L, z - 100), A.T(t) * (u * .71f), A.uz * 290,
                      STEEL, .43f, .39f);
        }
    }
    M = arch.v.size();
    for (int i = 0; i < 360; i++) {
        float t = i * tau / 360;
        float r = g.r(24100, 26700);
        float d = g.r(400, 2250);
        if (i % 15 == 0) d = 4210;
        arch.beam(A.P(t, r + d, 0), A.P(t, r - d, -1250), A.T(t) * g.r(39, 120), A.uz * 470, BASALT, .47f,
                  .67f);
    }
    spin(M, core, A.uz, -.49f);
    // long blade fins anchored on the same radial lines
    for (int i = 0; i < 12; i++) {
        float t = (i + .5f) * tau / 12;
        float r = 33300;
        float size = 1 + .3f * cosf(t * 4);
        blade(A.P(t, r, 0), A.T(t) * 620, A.uz * 1400, A.N(t) * (10800 * size) - A.uz * 2800, .12f, .2f,
              653 + i, 0);
        blade(A.P(t, r - 1800, -3000), A.T(t) * 830, A.uz * 1030, -A.N(t) * (9840 * size) + A.uz * 2100, .28f,
              .22f, 663 + i, 0);
    }
    // off-axis orbital rails
    M = arch.v.size();
    Axis B(core, 12, 57, 0);
    B.track(41300, 224, 0, 180, 24);
    B.ring(41960, 57, 0, 123, 0, tau, BRASS, 936);
    spin(M, core, B.uz, .37f);
    M = arch.v.size();
    Axis Cc(core, -17, -69, 0);
    Cc.track(36700, 113, 0, 144, 25);
    Cc.ring(37300, 112, 0, 175, 0, tau, RIB, 980);
    spin(M, core, Cc.uz, -.38f);
    if (shot == 5 || shot == 6 || shot == 7)
        debris();
    else
        motion.clear();
}
