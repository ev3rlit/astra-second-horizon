#pragma once
struct Drift {
    V p, axis;
    float rad, speed, onset;
    int a, b;
};
vector<Drift> floating;
vector<Vertex> original;
void pebbles() {
    RNG r{1297};
    swap(geo[4], rocks);
    for (int i = 0; i < 75; i++) {
        float x = r.r(-8, 8), z = r.r(7.8f, 25);
        if (abs(x) < 1.9f && z < 8) continue;
        float size = .012f + r() * r() * r() * .104f;
        if (i == 0) {
            x = -1.34f;
            z = 4.14f;
            size = .211f;
        }
        if (i == 1) {
            x = 2.71f;
            z = 7.68f;
            size = .173f;
        }
        if (i == 2) {
            x = -4.4f;
            z = 13.91f;
            size = .246f;
        }
        float y = max(.0f, terrain(x, z, .031f)) - .39f * size;
        if (y > 0) continue;
        Drift h{V(x, y, z), r.sphere(), size, r.r(.67f, 1.21f), r.r(2.4f, 5.4f), int(rocks.v.size())};
        if (i < 3) {
            h.onset = 2.45f + i * .30f;
            h.speed = 1.19f - i * .07f;
        }
        stone(h.p, size, r);
        h.b = rocks.v.size();
        if (!i) {
            for (int j = h.a; j < h.b; j++) {
                auto &v = rocks.v[j];
                V q = rotZ(v.p - h.p, -.39f);
                q.y += .49f * q.x + .013f * sinf(32 * q.z + 17 * q.x);
                q.x += .027f * cosf(24 * q.z) + .21f * q.y;
                q *= V(1.06f, 1.43f, 1.17f);
                q *= 1.f + .26f * (noise(q * 19.f) - .5f);
                v.p = h.p + q;
                v.n = norm(V(v.n.x - .23f * v.n.y, v.n.y, v.n.z));
            }
        }
        floating.push_back(h);
    }
    original = rocks.v;
    swap(geo[4], rocks);
}
void moveRocks() {
    if (floating.empty()) return;
    for (int j = 0; j < 2; j++)
        for (auto d : floating) {
            auto &verts = j ? closeVerts : geo[4].v;
            float a = max(timeS + (j - .5f) * shutter[shot] * dt - d.onset + (shot == 7 ? 4.5f : 0), 0.f);
            float rise = a * d.speed * (.26f + .84f * ss(.8f, 6.7f, a)) * ss(-.2f, 2.3f, a);
            float b = rise * (d.speed - .89f) * 1.62f;
            V delta = V(.1f * rise * sinf(d.axis.z + rise * .6f), rise, d.axis.x * rise * .11f);
            auto rot = [&](V x) {
                return x * cosf(b) + cross(d.axis, x) * sinf(b) + d.axis * dot(d.axis, x) * (1 - cosf(b));
            };
            for (int i = d.a; i < d.b; i++) {
                verts[i].p = d.p + delta + rot(original[i].p - d.p);
                verts[i].n = rot(original[i].n);
            }
        }
    RTCGeometry geom = rtcGetGeometry(scene, 4);
    rtcUpdateGeometryBuffer(geom, RTC_BUFFER_TYPE_VERTEX, 0);
    rtcUpdateGeometryBuffer(geom, RTC_BUFFER_TYPE_VERTEX, 1);
    rtcCommitGeometry(geom);
    rtcCommitScene(scene);
}
V rings(V p) {
    V v = 0;
    if (shot != 0 || timeS < 2 || p.z > 37) return v;
    for (int i = 0; i < 5; i++) {
        auto &d = floating[i];
        V q = p - d.p;
        float t = timeS - d.onset;
        if (t < 0) continue;
        float r = sqrtf(q.x * q.x + q.z * q.z);
        float k = r - t * 1.11f - d.rad;
        float a = ss(.69f, .02f, abs(k)) * sinf(k * 23.f) * (1 - ss(.25f, 4.f, t));
        v += norm(V(q.x, 0, q.z)) * (.136f * a);
    }
    return v;
}
void threshold() {
    RNG r{980};
    for (float s : {-1, 1}) {
        for (int i = 0; i < 17; i++) {
            float x = 1130 - i * 48;
            float y = 1720 + 545 * sqrtf(i / 16.f);
            V p = V(s * x, 2390, 11770);
            arch.beam(p, V(s * x * .93f, y, 11780), X * 26, Z * 150, PLATE, .44f, .77f);
            arch.box(p - Z * 153, Y * 92, X * 9, Z * 6, i % 4 ? RIB : BRASS);
        }
        for (int i = 0; i < 53; i++) {
            float x = r.r(780, 1060);
            const float pRand0 = r.r(11800, 12350);
            const float pRand1 = r.r(2350, 2520);
            V p = V(s * x, pRand1, pRand0), q = p - Y * r.r(405, 1160);
            q.x += s * r.r(-25, 156);
            arch.rod(p, q, r.r(.72f, 4.1f), CABLE, 4);
        }
        for (int i = 0; i < 9; i++) {
            float x = 1010 - i * 80;
            V p = {s * x, 2470, 12200};
            arch.beam(p, p + Y * sq(x * .001f) * 730 + X * s * 197, X * 28, Z * 179, BASALT, .31f, .18f);
        }
        for (int k = 0; k < 6; k++) {
            float z = 13900 + k * 1700;
            float x = 1200 + k * 860;
            for (int i = 0; i < 9; i++) {
                V o(s * x, 0, z);
                float h = r.r(700, 2550);
                V dir = norm(V(s * .24f, 1, .13f));
                float size = r.r(5, 47);
                arch.beam(o, o + dir * h, X * size, Z * size * 2, PLATE, .39f, .48f);
                x += size * 2.5f;
            }
        }
    }
    // hanging tongue
    arch.beam({0, 2450, 11850}, {0, 1790, 11850}, X * 147, Z * 163, BASALT, .04f, .08f);
    for (int i = -7; i <= 7; i++) {
        float x = i * 18;
        V a(x, 2380, 11630), b(x * .2f, 1680 + abs(i) * 64, 11775);
        arch.beam(a, b, X * 8, Z * 48, i ? STEEL : SLIT, .26f, .22f);
    }
    for (int i = 0; i < 19; i++) {
        float x = r.r(-140, 140);
        {
            const float draw0 = r.r(.6f, 3.4f);
            const float draw1 = r.r(1440, 1830);
            arch.rod(V(x, 2470, 11900), V(x * .3f, draw1, 11855), draw0, CABLE, 4);
        }
    }
}
