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
                      14 - 9 * sm(t) + 22 * ss(.68f, 1.15f, t) +
                          10.4f * ss(.105f, .51f, t) * (1 - ss(.77f, 1.18f, t)),
                      85 + 6 * t, -5 + 9 * sm(t));
    case 3:
        return Camera(V(765 + t * 1020, 2980 + 6020 * t, 12380 + 820 * t), 105 + 36 * t, 42 + 31 * t, 90,
                      -13 + 32 * t);
    case 4:
        return Camera(V(-20200 + 10800 * t, 7050 + 2340 * t, 3700 + 3400 * t), 49 - 28 * t, -9 + 12 * t, 72,
                      -4 + t * 5);
    case 5:
        return Camera(V(-14800 + 9200 * t, 18800 + 2600 * t, 22750 - 2800 * t), 47 - 37 * t, 8 + t * 20, 77,
                      12 - 20 * t);
    case 6: {
        float a = t * (1.61f - .61f * t);
        V p(7600 - 8380 * sm(t), 5780 + 2940 * a + 420 * sinf(pi * t), -11300 - 91500 * a);
        return Camera(p, atan2f(-p.x, 37500 - p.z) / deg, 8.9f + 2.14f * sm(a) + 7.3f * sinf(3.14159f * a),
                      65 + 17.f * a, 3.6f * sq(1 - t));
    }
    case 7:
        return Camera(V(-2.31f + 3 * t, 1.05f + .82f * t, 8.4f + 5.7f * t), .83f - 1.05f * t,
                      -9.4f + 29.8f * sm(t), 88 + 11 * t, -.49f + .55f * t);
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
    if (shot == 3) {
        sun = norm(V(.37f, .69f, -.62f));
        cover = -.061f;
        haze = .72f;
        exposure = .57f;
    }
    if (shot == 4) {
        sun = norm(V(.55f, .287f, .83f));
        cover = -.032f;
        haze = 1.34f;
        exposure = .72f;
    }
    if (shot == 6) {
        sun = norm(V(.016f, .207f, .974f));
        haze = .61f;
        cover = -.104f;
        exposure = .51f;
    }
    if (shot == 7) {
        sun = norm(V(.43f, .159f, .88f));
        haze = .221f;
        cover = -.171f;
        exposure = .86f;
        solar = V(6.7f, 2.68f, .82f);
    }
    if (shot == 5) {
        sun = norm(V(.72f, .2f, .6f));
        haze = .73f;
        exposure = .76f;
    }
}
void world() {
    lighting();
    if (shot == 0 || shot == 7) {
        makeLand(0, .042f, Q ? 350 : 132, 110000);
        scree();
        if (shot == 0) pebbles();
    } else {
        makeLand(take(.5f).o * V(1, 0, 1), shot < 4 || shot == 8 ? 11 : 36, Q ? 690 : 265, 160000);
    }
    city();
    threshold();
    crown();
    if (shot == 2 || shot == 3) gateRibs();
    if (shot == 8) pilgrim();
    if (shot == 6) transept();
    if (shot == 7) {
        aftermath();
        chain();
    }
    if (shot == 1) causeway({-36500, 3050, -7000}, {-1370, 1970, 11900}, 127, 106, 24, 747);
    separateRings();
    timer("architecture");
    commit();
    V center = take(.5f).o + Z * 12000;
    makeShadow(center, shot < 4 ? 62000 : 184000);
    makeCloud(center, shot < 4 ? 102400 : 204800);
}
