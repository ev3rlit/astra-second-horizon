#pragma once
float exposure = .72f;
Camera take(float t) {
    switch (shot) {
    case 0:
        return Camera(V(-1.38f + t * 2.11f, .48f + t * .72f + 1.15f * sm(t), -5 + t * 11.6f), -4 + 7 * t,
                      -11 + 27 * sm(t), 64 + 13 * t, -1 + t);
    case 1:
        return Camera(
            V(-10300 + t * 8150, 2780 + 480 * sinf(t * pi) - 1050 * ss(.57f, 1.19f, t), 2700 + 4860 * t),
            61 - 34 * sm(t), -19 + 24 * sm(t), 78, -11 + 16 * sm(t));
    case 2:
        return Camera(V(-470 + 720 * sm(t), 855 + 485 * sm(t), 5520 + 8440 * t), 7 - 14 * sm(t),
                      14 - 10 * sm(t) + 4 * t, 85 + 6 * t, -5 + 9 * sm(t));
    case 3:
        return Camera(V(1100 - t * 450, 2360 + 5600 * t, 13550 + 2430 * t), 14 + 37 * t, 51 + 15 * t, 85,
                      12 - 25 * t);
    case 4:
        return Camera(V(-19400 + 8500 * t, 7100 + 1800 * t, 4100 + 2900 * t), 42 - 16 * t, -8 + 11 * t, 70,
                      -4 + t * 4);
    case 5:
        return Camera(V(20700, 10500, 24000 - 22000 * t), -34, 8 + t * 18, 84);
    case 6:
        return Camera(V(12500 - t * 7900, 8200 + 3100 * t, -44100 - 64600 * t), -7 + 5 * t, 18 - 8 * t,
                      87 + 2 * t);
    case 8:
        return Camera(V(200 + 7410 * t, 1370 + 1520 * t, -30100 + 8380 * t), 56 - 64 * sm(t), 2 - 14 * t, 79,
                      -7 + 13 * t);
    default:
        return Camera(V(0, 1, -1), 0, 7, 80);
    }
}
void lighting() {
    sun = norm(V(.541f, .284f, .812f));
    solar = V(6.8f, 4.11f, 2.34f);
    ambient = V(.312f, .437f, .578f);
    haze = .64f;
    cover = -.043f;
    if (shot >= 5) {
        haze = .35f;
        sun = norm(V(.19f, .29f, .96f));
    }
    exposure = shot == 0 ? 1.09f : .75f;
    if (shot == 0) {
        sun = norm(V(.438f, .25f, .862f));
        cover = -.076f;
        haze = .5f;
    }
    if (shot == 1) {
        sun = norm(V(.95f, .29f, .25f));
        cover = -.13f;
        haze = .65f;
    }
    if (shot == 8) {
        sun = norm(V(.86f, .32f, .41f));
        cover = -.145f;
        haze = .53f;
        exposure = .89f;
    }
    if (shot == 2) {
        sun = norm(V(.78f, .24f, .59f));
        cover = -.11f;
        haze = .59f;
        exposure = .91f;
    }
}
void world() {
    lighting();
    if (shot == 0 || shot == 7) {
        makeLand(0, .042f, Q ? 350 : 132, 110000);
        scree();
        pebbles();
    } else {
        makeLand(take(.5f).o * V(1, 0, 1), shot < 4 || shot == 8 ? 11 : 36, Q ? 690 : 265, 160000);
    }
    city();
    threshold();
    crown();
    if (shot == 8) pilgrim();
    if (shot == 1) causeway({-36500, 3050, -7000}, {-1370, 1970, 11900}, 127, 106, 24, 747);
    timer("architecture");
    commit();
    V center = take(.5f).o + Z * 12000;
    makeShadow(center, shot < 4 ? 62000 : 184000);
    makeCloud(center, shot < 4 ? 102400 : 204800);
}
