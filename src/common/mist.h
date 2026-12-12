#pragma once
// Suspended spindrift & water leaving the lifted rocks
struct LensPoint {
    float x, y, z;
};
LensPoint project(const Camera &c, V p) {
    V q = p - c.o;
    float z = dot(q, c.f);
    if (z < .00001f) return {0, 0, -1};
    float x = dot(q, c.x) / (z * c.tanfov), y = -dot(q, c.y) / (z * c.tanfov);
    float r = x * x + y * y;
    if (r > 3.7f) return {0, 0, -1};
    float b = 1;
    for (int i = 0; i < 3; i++)
        b = 1 / (1 + .024f * r * b * b);
    return {.5f * (x * b * W + W), .5f * (y * b * W + H), z};
}
void spray(vector<Pass> &layers) {
    if (shot != 0 && shot != 7 && shot != 2 && shot != 3) return;
    auto fleck = [&](V p, V vel, float rad, V col, float opacity) {
        LensPoint a = project(cam, p);
        if (a.z < .3f || opacity < .0001f || a.x < -90 || a.x >= W + 90 || a.y < -90 || a.y >= H + 90) return;
        LensPoint b = project(cam, p + vel * (dt * .42f));
        float m = b.x - a.x, n = b.y - a.y;
        float px = .5f * W / (a.z * cam.tanfov), d = rad * px;
        float coc = px * aperture * abs(1 - a.z / focus);
        float size = sqrtf(d * d + coc * coc + .37f);
        float alpha = opacity * d * d / (size * size);
        int iter = clamp(int(1 + hypotf(m, n) / size * 1.52f), 1, 55);
        for (int u = 0; u < iter; u++) {
            float t = (u + .5f) / iter - .5f, x = a.x + m * t, y = a.y + n * t;
            for (int i = max(0, int(x - size - 1)); i <= min(W - 1, int(x + size + 1)); i++)
                for (int j = max(0, int(y - size - 1)); j <= min(H - 1, int(y + size + 1)); j++) {
                    float r = (sq(x - i - .5f) + sq(y - j - .5f)) / sq(size);
                    if (r > 1.3f) continue;
                    int k = i + j * W;
                    float z = layers[k].z;
                    if (z > 0 && z < a.z) continue;
                    float v = ss(1.28f, .38f, r);
                    frame[k] = mix(frame[k], col, sat(v * alpha / iter));
                }
        }
    };
    if (shot == 0) {
        RNG rng{769};
        for (int i = 0; i < int(floating.size()); i++) {
            auto h = floating[i];
            for (int k = 0; k < (i < 3 ? 140 : 8); k++) {
                float onset = rng.r(.53f, 2.83f), a = timeS - h.onset - onset;
                float rise = onset * h.speed * (.26f + .84f * ss(.8f, 6.7f, onset)) * ss(-.2f, 2.3f, onset);
                float y = rise - h.rad * 1.13f + .12f * a - 3.3f * a * a;
                V offset = rng.sphere() * h.rad +
                           V(.1f * rise * sinf(h.axis.z + rise * .6f), 0, h.axis.x * rise * .11f);
                float size = rng.r(.001f, .0071f);
                V color = mix(V(.012f, .028f, .054f), V(2.6f, 2.12f, 1.31f), powf(rng(), 4));
                if (a < 0 || y < 0) continue;
                fleck(h.p + V(offset.x, y, offset.z), V(0, .12f - 6.6f * a, 0), size, color, .88f);
            }
        }
    }
    RNG g{22433};
    bool big = shot == 2 || shot == 3;
    for (int i = 0; i < (big ? 4800 : 1700); i++) {
        float k = big ? 240.f : 1.f;
        const float pRand0 = g.r(-18, 66);
        const float pRand1 = g.r(0, 19);
        const float pRand2 = g.r(-26, 26);
        V p = V(pRand2, pRand1, pRand0);
        const float velRand0 = g.r(-.5f, .2f);
        const float velRand1 = g.r(-.17f, .19f);
        const float velRand2 = g.r(-1.37f, -.69f);
        V vel = V(velRand2, velRand1 + .14f * ss(2, 5, timeS), velRand0);
        if (big) {
            p.y -= 6;
            p.z += 14;
            vel *= .078f;
        }
        p += vel * timeS;
        float a = g.r(0, tau);
        p += V(.16f * sinf(timeS * 1.3f + a), .12f * sinf(timeS * 1.69f + a), 0);
        float size = k * g.r(.0011f, .0081f);
        float glow = g();
        V c = glow < .72f ? V(.56f, .64f, .72f) : V(2.8f, 1.8f, .81f);
        if (big) c = V(.74f, .48f, .24f);
        V q = p * k;
        if (shot == 3) q += Z * 8600;
        float z = len(q - cam.o) / k;
        float f = .19f + .81f * pow5(sat(.5f + .5f * sinf(timeS * 2 + a * 7)));
        fleck(q, k * vel, size, c, ss(53, 6, z) * ss(.55f, 2.5f, z) * f * .61f);
    }
}
