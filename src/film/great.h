#pragma once
void transept() {
    RNG g{9751};
    for (int dir : {-1, 1}) {
        float s = dir;
        // Ranks of buttresses widening into a basin
        for (int i = 0; i < 9; i++) {
            float z = -36600 - i * 6340;
            float x = (14300 + i * (1880 + 82 * i)) * s;
            float size = (1.04f - .27f * sinf(i * .86f)) * (i == 0 ? 1.15f : 1.f);
            float h = (14500 - i * 635) * size;
            V p(x, 0, z), dy = Y * h + X * (s * h * .16f) + Z * (h * .15f);
            blade(p, X * s * 1140 * size, Z * 1640 * size, dy, .36f, .42f, dir + 93 * i, i < 8);
            blade(p + X * (s * 1760 * size) + Z * 1840, X * size * 690, Z * size * 1230, dy * .85f, .31f, .51f,
                  dir + 11 * i, 0);
            for (int j = 0; j < 5; j++) {
                float a = g.r(.3f, .7f);
                const float ptRand0 = g.r(-3100, 3380);
                const float ptRand1 = g.r(-1350, 1350);
                V pt = p + V(ptRand1, 0, ptRand0);
                {
                    const float draw0 = g.r(140, 520);
                    const float draw1 = g.r(60, 370);
                    arch.beam(pt, pt + dy * a, X * draw1, Z * draw0, RIB, .21f, .32f);
                }
            }
        }
        for (int j = 0; j < 3; j++) {
            float r = 57000 + j * 23400;
            for (int i = 0; i < 62; i++) {
                float a = .34f + .0197f * i;
                float x = s * sinf(a) * r, z = 19000 + cosf(a) * r;
                V p(x, 0, z), tilt(X * (x * .09f) + Z * 4200);
                float h = (7100 + g.r(-1000, 3000) + 4200 * cosf(a * 12)) * (1 + j * .29f);
                blade(p, X * 560, Z * 1030, Y * h + tilt, .45f, .78f, 341 + j + i, 0);
            }
        }
    }
}
