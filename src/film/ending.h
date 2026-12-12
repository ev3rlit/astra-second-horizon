#pragma once
void aftermath() {
    V off(0, 0, 82700);
    for (auto &v : arch.v)
        v.p += off;
    for (auto &v : orb.v)
        v.p += off;
    for (auto &m : motion)
        m.pivot += off;
    core += off;
    for (int j : {1, -1}) {
        float s = j;
        for (int i = 0; i < 8; i++) {
            float x = s * (25100 + 6500 * i), z = 68100 + i * 2050;
            float h = 15000 + 3900 * sinf(i * 1.4f) + 2200 * cosf(.3f * i);
            blade({x, 0, z}, X * s * 1130, Z * 2310, Y * h + X * s * h * .22f + Z * h * .18f, .27f, .53f,
                  158 + i, 0);
        }
    }
}
void chain() {
    RNG g{44714};
    for (float sign : {1.f}) {
        Axis A(V(39000, 131000, 185000), -10, 80, 0);
        for (int k = 0; k < 4; k++) {
            float r = 126000 + 4400 * k;
            A.ring(r, 890.f, 0, 2310, 0, tau, BASALT, 640);
            A.ring(r - 1100, 105, 0, 380, 0, tau, BRASS, 720);
            if (k == 2) A.ring(r - 2200, 63, -500, 120, 0, tau, SLIT, 800);
        }
        for (int j = 0; j < 174; j++) {
            float a = j * tau / 174;
            float r = 134000 + g.r(-1630, 1540);
            float h = (j % 6 == 0 ? 18700 : 7300) * g.r(.69f, 1.72f);
            arch.beam(A.P(a, r + 1460, -1760), A.P(a, r - h, -380), A.T(a) * 1420, A.uz * 2370, BASALT, .36f,
                      .48f);
            for (int k = 0; k < 7; k++) {
                float a1 = a + g.r(-.012f, .012f);
                {
                    const float draw0 = g.r(100, 490);
                    const float draw1 = g.r(7800, 12100);
                    arch.beam(A.P(a1, r - 4500, -2150), A.P(a1, r + draw1, -3740), A.T(a1) * draw0, A.uz * 1380,
                              k % 3 ? PLATE : RIB, .57f, .5f);
                }
            }
        }
        A.track(89100, 370, 4200, 204, 1777);
        for (int i = 0; i < 82; i++) {
            float a = tau * i / 82;
            float l = g.r(13200, 65000);
            V pt = A.P(a, 132200, 0);
            V down = -Y * l;
            arch.beam(pt, pt + down, A.T(a) * 2210, A.N(a) * 3300, BASALT, .29f, .41f);
            RNG fin{uint32_t(22 * i + 215)};
            for (int j = 0; j < 16; j++) {
                float t = a + fin.r(-.014f, .014f);
                V p = A.P(t, 132200 + fin.r(-3700, 3700), 0);
                V end = p + down * fin.r(.3f, 1.33f);
                arch.beam(p, end, A.T(a) * fin.r(65, 580), A.N(a) * 970, j % 3 ? RIB : PLATE, .34f, .25f);
            }
            if (i % 3 == 1) blade(pt, A.T(a) * 3340, A.N(a) * 3210, down * 1.5f, .14f, .23f, 500 + i, 0);
        }
        A.track(96900, 155, -4000, 252, 1778);
        A.track(127400, 252, -3300, 216, 1779);
    }
}
