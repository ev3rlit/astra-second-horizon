#pragma once
void pilgrim() {
    // crossing the eastern cordillera
    RNG r{538};
    auto pos = [](float t) {
        return V(1150 + 6400 * (sinf(t * .000093f)), -t * .011f + 1800 + 310 * sinf(t * .000048f), -t);
    };
    for (int k = -6; k < 97; k++) {
        float a = k * 1550;
        V p = pos(a), b = pos(a + 1550);
        V d = norm(b - p), x = norm(cross(d, Y)), y = cross(x, d);
        float w = 157;
        for (int j = 0; j < 8; j++) {
            V start = pos(a + j * 193.75f), end = pos(a + (j + 1) * 193.75f);
            V z = norm(end - start), x = norm(cross(z, Y)), y = cross(x, z);
            for (int h : {1, -1}) {
                V u = x * h;
                arch.beam(start + u * w * .54f - z * 11, end + u * w * .54f + z * 11, x * w * .47f,
                          y * w * .54f, PLATE);
                arch.beam(start + u * w * .97f - z * 8, end + u * w * .97f + z * 8, x * w * .11f, y * w * .18f,
                          RIB);
                arch.beam(start + u * w * 1.079f - z * 8, end + u * w * 1.079f + z * 8, x * w * .008f,
                          y * w * .012f, SLIT);
                arch.beam(start + u * w * .64f - y * w * .81f - z * 6,
                          end + u * w * .64f - y * w * .81f + z * 6, x * w * .083f, y * w * .1f, STEEL);
                arch.beam(start + u * w * .75f + y * w * .63f - z * 7,
                          end + u * w * .75f + y * w * .63f + z * 7, x * w * .073f, y * w * .041f, BRASS);
                arch.box(start + u * w * .85f, x * w * .31f, y * w * .78f, z * 12, RIB);
                if (k < 24) {
                    for (int i = 0; i < 11; i++) {
                        float q = r.r(0, 193);
                        {
                            const float draw0 = r.r(3, 41);
                            const float draw1 = r.r(.5f, 5.f);
                            const float draw2 = r.r(.6f, 23.f);
                            const float draw3 = r.r(.14f, .84f);
                            arch.box(start + z * q + u * w * draw3 + y * w * .54f, x * draw2, y * draw1,
                                     z * draw0, i % 3 ? BASALT : STEEL);
                        }
                    }
                }
            }
            arch.beam(start - z * 5, end + z * 5, x * w * .09f, y * w * .38f, SLIT);
        }
        float ht = p.y + 400;
        for (int j : {-1, 1}) {
            V u = x * j;
            arch.beam(p + u * 112 - Y * ht, p + u * 112 + Y * 190, u * 82, d * 154, BASALT, .62f, .39f);
            arch.beam(p + u * 178 - Y * ht, p + u * 178 + Y * 161, u * 36, d * 64, STEEL, .58f, .57f);
            arch.beam(p + u * 105 - Y * ht * .51f, p + u * 105 - Y * 40, u * 40, d * 95, PLATE, 1.6f, 4.72f);
            for (int q = 0; q < 9; q++) {
                float t = r.r(0, 1);
                V off = d * ((t - .5f) * 236);
                {
                    const float draw0 = r.r(1.5f, 7.f);
                    const float draw1 = r.r(70, 270);
                    arch.beam(p + u * 201 + off - Y * ht, p + u * 201 + off + Y * draw1, u * draw0, d * 6, RIB);
                }
            }
            if (k % 5 == 0) {
                float high = p.y + r.r(2100, 4400);
                blade(p + u * 417 - Y * ht, x * 181, d * 325, Y * high + u * high * .16f, .36f, .71f, k + 150,
                      j > 0);
            }
        }
    }
}
