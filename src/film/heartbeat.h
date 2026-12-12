#pragma once
float marble = 11900;
float wake, darkening, shock, breath, drift;
struct Spin {
    int a, b;
    V pivot, axis;
    float angle;
};
vector<Spin> motion;
vector<Vertex> positions;
void spin(int base, V center, V normal, float speed) {
    motion.push_back({base, int(arch.v.size()), center, normal, speed});
}
void debris() {
    RNG g{9194};
    for (int i = 0; i < 4; i++) {
        int start = arch.v.size();
        float side = (i % 2 ? 1 : -1);
        V axis = norm(V(.21f * i - .34f, .35f * side, 1));
        V ux = norm(cross(axis, Y)), uy = cross(axis, ux);
        for (int j = 0; j < 3500; j++) {
            float a = tau * g();
            float t = sinf(a * 11 + 1) * .37f + .63f;
            float distance = marble + g.r(610, 3420) * t + i * 245;
            V n = ux * cosf(a) + uy * sinf(a), s = cross(axis, n);
            float r = 1 + sq(sq(g())) * 64;
            if (g() < .017f) r *= 3;
            V p = core + n * distance + axis * g.r(-960, 960);
            {
                const float draw0 = g();
                const float draw1 = g.r(1.4f, 4.7f);
                arch.beam(p - n * r, p + n * r * draw1, s * r * .37f, axis * r * .67f,
                          draw0 < .08f ? BRASS : BASALT, .5f, .31f);
            }
        }
        spin(start, core, axis, side * (.83f + .35f * i));
    }
}
void separateRings() {
    if (motion.empty()) return;
    vector<int> index(arch.v.size(), -1);
    for (Spin &s : motion) {
        int start = mobile.v.size();
        for (int i = s.a; i < s.b; i++) {
            assert(index[i] < 0);
            index[i] = mobile.v.size();
            mobile.v.push_back(arch.v[i]);
        }
        s.a = start;
        s.b = mobile.v.size();
    }
    vector<Face> keep;
    keep.reserve(arch.f.size());
    for (auto tri : arch.f) {
        int a = index[tri.a], b = index[tri.b], c = index[tri.c];
        assert((a < 0) == (b < 0) && (a < 0) == (c < 0));
        if (a < 0)
            keep.push_back(tri);
        else
            mobile.tri(a, b, c, tri.mat);
    }
    arch.f.swap(keep);
}
struct Restore {
    V pivot, u, x0, x1, y0, y1, z0, z1;
    V inv(V p) const {
        V X = mix(x0, x1, phaseS), Y = mix(y0, y1, phaseS), Z = mix(z0, z1, phaseS);
        return V(dot(X, p), dot(Y, p), dot(Z, p));
    }
};
vector<Restore> localSys;
vector<int> localRef;
void animate() {
    darkening = 0;
    wake = 0;
    shock = 0;
    breath = 0;
    drift = 0;
    if (shot == 5) {
        drift = timeS - 9;
        breath = .23f * ss(.06f, .95f, local) + .18f * pulse(.45f, .81f, .84f, .99f, local);
    }
    if (shot == 6) {
        drift = timeS;
        darkening = ss(.215f, .693f, local);
        breath = ss(.23f, .741f, local);
        shock = expf(-sq((timeS - 13.12f) / .53f));
        wake = ss(12.23f, 13.22f, timeS);
    }
    if (shot == 7) {
        wake = 1;
        breath = .8f;
        darkening = 1;
        drift = 17 + timeS;
    }
    if (!motion.size()) return;
    if (!positions.size()) {
        positions = mobile.v;
        localRef.resize(mobile.v.size(), -1);
        localSys.resize(motion.size());
        for (int j = 0; j < motion.size(); j++) {
            auto &s = motion[j];
            for (int i = s.a; i < s.b; i++)
                localRef[i] = j;
        }
    }
    for (int j = 0; j < motion.size(); j++) {
        auto &s = motion[j];
        float d = .5f * shutter[shot] * dt;
        float a = drift + wake * 1.66f;
        float opening = shot == 6 ? (ss(12.23f, 13.22f, timeS + d) - ss(12.23f, 13.22f, timeS - d)) * 1.66f : 0;
        float arc = movingBlur() ? d + .5f * opening : 0;
        Restore &space = localSys[j];
        space.pivot = s.pivot;
        for (int v = 0; v < 1 + int(movingBlur()); v++) {
            float t = (v == 0 ? -1 : 1) * arc;
            float angle = s.angle * deg * (a + t);
            float c = cosf(angle), b = sinf(angle);
            auto rot = [&](V p) { return p * c + cross(s.axis, p) * b + s.axis * (dot(s.axis, p) * (1 - c)); };
            if (!v) {
                space.x0 = space.x1 = rot(X);
                space.y0 = space.y1 = rot(Y);
                space.z0 = space.z1 = rot(Z);
            } else {
                space.x1 = rot(X);
                space.y1 = rot(Y);
                space.z1 = rot(Z);
            }
            auto &vertices = v ? closeVerts : mobile.v;
            for (int i = s.a; i < s.b; i++)
                vertices[i].p = s.pivot + rot(positions[i].p - s.pivot);
        }
    }
    RTCGeometry geo = rtcGetGeometry(scene, 5);
    rtcUpdateGeometryBuffer(geo, RTC_BUFFER_TYPE_VERTEX, 0);
    if (movingBlur()) rtcUpdateGeometryBuffer(geo, RTC_BUFFER_TYPE_VERTEX, 1);
    rtcCommitGeometry(geo);
    rtcCommitScene(scene);
}
V field(V o, V d, float t, bool orbHit) {
    V q = core - o;
    float along = dot(q, d);
    if (along <= 0 || (!orbHit && t < along - 800)) return V(0);
    V delta = (d * along - q) / marble;
    float r = len(delta);
    if (r > 1.64f && (wake <= 0 || abs(delta.x) > .43f)) return V(0);
    V axis = norm(q), right = norm(cross(Y, axis)), up = cross(axis, right);
    float x = dot(delta, right), y = dot(delta, up);
    float u = atan2f(y, x);
    float k = abs(r - 1);
    float edge = clamp(footprint * along / marble, .00014f, .09f);
    V c = 0;
    if (r > .81f && r < 1.63f) {
        float star = powf(.5f + .5f * cosf(u * 2 + timeS * .26f), 4);
        float swirl = fb(u * 8 - drift * .57f, r * 4, 5, .59f);
        float f = fb(delta * (19.f + swirl * .15f) + drift * .71f, 4);
        float ray = fb(u * 157 + drift * .21f, r * 22 + drift * .62f, 4, .64f);
        if (u > 3.039f) {
            float t = ss(3.039f, pi, u);
            ray = mix(ray, fb((u - tau) * 157 + drift * .21f, r * 22 + drift * .62f, 4, .64f), t);
            swirl = mix(swirl, fb((u - tau) * 8 - drift * .57f, r * 4, 5, .59f), t);
        }
        float flame = (.25f + star * .69f + ray + f) * (1 + swirl);
        float halo = expf(-k * (orbHit ? 62.f : 16.f)) * max(.0f, .32f + flame);
        float rim = expf(-k / (.0021f + .63f * edge)) * .0045f / (.0042f + edge);
        float curl =
            expf(-abs(r - 1.021f - f * .037f - .015f * swirl) / (.0036f + edge)) * max(0.f, .7f + swirl + ray);
        float hot = .18f + .35f * star + f * .6f;
        float g = (shot == 5 ? .24f + 3.36f * breath : .096f + 1.33f * breath + 3 * shock);
        c += V(1, .295f, .063f) * (g * max(0.f, hot) * (.33f * halo + 1.18f * curl));
        c += V(1, .58f, .221f) * (g * rim * (1.26f + 6.f * hot));
        if (shot == 5 && r > .835f && r < 1.052f) {
            // Eddies of polarized light riding along the inner limb
            float az = u + pi * .5f;
            float travel = .3f * sinf(az * 1.4f - drift * .24f) + .056f * swirl;
            float surge = 0;
            for (int beat = 0; beat < 3; beat++) {
                float t = timeS - 1.437f - 1.67f * beat - travel;
                surge += (.52f + .23f * beat) * (expf(-sq(t * 3.7f)) + .28f * expf(-sq((t - .31f) * 6.2f)));
            }
            float plasma = .17f * ss(.18f, .93f, local) + surge;
            float z = 1 - r;
            float s =
                fb(az * 31.f - drift * .77f + swirl * .39f, (z - .019f * drift) * 56.f + f * .71f, 5, .65f);
            float w = fb(az * 71.f + s * 1.78f - drift * 1.21f, z * 68.f + swirl + drift * .63f, 4, .61f);
            float arc = expf(-abs(z - .017f - .057f * s - .04f * w) / (.0025f + edge * .86f));
            float veil = ss(.087f, .36f, w + .51f * s + .25f * swirl + .49f * f) * ss(.151f, .012f, z);
            float threads =
                ss(.69f, .88f, noise(az * 618 + swirl * 5.7f - drift * 2, z * 100.f + 5 * tau * w)) * .29f;
            c += V(1, .366f, .107f) * (plasma * (.37f + hot)) *
                 ((.47f + .52f * ray) * arc + (.27f + threads) * veil) * ss(-.02f, .0f, z);
            c += V(1, .51f, .192f) * plasma * 1.33f * expf(-abs(z) * 80.f) * max(0.f, .48f + f + s + ray);
        }
        if (r > 1) c += gold * (ss(.58f, .83f, local) * .047f * halo);
    }
    if (wake > 0) {
        float onset = ss(12.45f, 13.39f, drift);
        float a = abs(x), b = abs(y);
        float m = ss(1.05f, .81f, b);
        float width = .003f + .047f * powf(max(0.f, 1 - b * b), 2.8f) * onset;
        float width2 = width * (.38f + .62f * wake);
        float v = ss(width2 + edge, width2 - edge, a);
        float rip = fb(y * 7.7f + timeS * 2.31f, x * 56, 5);
        float beam = (.73f + rip * .81f) * expf(-a * (16 + 9 * b)) * ss(2.51f, .93f, b);
        float fog = expf(-a * (5.2f + 3 * b)) * ss(1.5f, .21f, b);
        float pulse = (.96f + .04f * cosf(timeS * 6.3f)) * (1 + shock * 2.61f);
        float power = pulse * wake * (shot == 7 ? .79f : 1.f);
        float decay = ss(1.635f, 1.025f, r);
        c += V(1, .187f, .026f) * power * (beam * 1.05f * ss(.38f, .20f, a) + fog * .162f);
        c += V(1, .64f, .26f) * power * v * (.56f + 8 * m) * (1 + rip);
        c += V(1, .44f, .21f) * power * decay * 2.8f / (1 + sq(a * 18) + sq(b * 4.3f));
        if (shot == 6) {
            float ring = abs(r - 1.04f - (timeS - 13.f) * .67f);
            c += V(1, .48f, .16f) * (expf(-ring * 34) * shock * .65f * ss(1.625f, 1.46f, r));
        }
    }
    return c;
}
