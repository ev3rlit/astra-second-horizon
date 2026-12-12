#pragma once
const V iron(.134f, .137f, .14f);

float rough(V p, float filter) {
    float a = .42f, s = 0;
    for (int i = 0; i < 6 && filter < 1.55f; i++) {
        s += a * (noise(p) - .5f) * ss(1.55f, .61f, filter);
        a *= .6f;
        filter *= 2.07f;
        p = V(p.y, p.z, p.x) * 2.07f + 2.3f;
    }
    return s;
}
V bump(V n, V p, float filter, float strength) {
    V v = V(rough(p, filter), rough(p + 3.1f, filter), rough(p + 7.3f, filter));
    return norm(n + (v - n * dot(n, v)) * strength);
}
float spec(V d, V n, float r) {
    float t = sat(dot(norm(sun - d), n));
    float a2 = sq(sq(r));
    return .25f * a2 / sq(1 - (1 - a2) * t * t);
}
V structure(V p, V n, int m, float dx, V &glow, float &gloss) {
    float x = p.x + .6f * p.z + 62, z = p.y;
    if (abs(n.x) > abs(n.z)) x = p.z + .6f * p.x + 86;
    if (abs(n.y) > .8f) z = p.z;
    float grain = noise(x * .084f, z * .0032f);
    float grunge = rough(p * .039f, dx * .039f);
    float stain = fb(x * .007f, z * .0013f, 4);
    V al = iron;
    if (m == BASALT) al = V(.058f, .064f, .067f);
    if (m == RIB || m == CABLE) al = V(.032f, .034f, .035f);
    if (m == STEEL) al = V(.221f, .216f, .201f);
    if (m == BRASS) al = V(.29f, .169f, .079f);
    gloss = m == BRASS ? .35f : m == STEEL ? .41f : .53f;
    float b = 1;
    for (float s : {185.f, 42.f, 9.f, 2.5f}) {
        float w = ss(.72f, .145f, dx / s);
        if (w < .01f) break;
        float u = x / s, v = z / (s * 2.3f);
        v += tab(floorf(u), 14);
        float k = tab(floorf(u), floorf(v));
        float edge = min(abs(frac(u + .5f) - .5f), abs(frac(v + .5f) - .5f) * 2.3f);
        float line = ss(.016f + dx / s * .6f, .0f, edge) * min(1.f, .032f * s / dx);
        b *= 1 + w * ((k - .5f) * .38f - .58f * line);
        if (k > .987f && s < 50 && m != CABLE) {
            float f = abs(frac((u * 4)) - .5f), g = abs(frac(v * 44) - .5f);
            float ey = ss(.18f, 1.24f, dx * 44.f / (s * 2.3f)), ex = ss(.21f, 1.14f, dx * 4.f / s);
            float lit = tab(floorf(u * 4), floorf(v * 44)) > .61f;
            float a = mix(ss(.32f, .19f, f), .51f, ex) * mix(ss(.41f, .1f, g) * lit, .51f * .39f, ey);
            glow += gold * (a * w * .93f);
        }
    }
    al *= max(.21f, (.91f + .52f * (grain - .5f) + grunge * .81f + .65f * stain) * b);
    if (m == GATELIGHT) {
        float a = timeS - (4.27f + (p.z - 11210) * .00104f);
        glow += gold * (ss(-.17f, .12f, a) * (2.8f + 13 * expf(-sq((a - .09f) * 4.4f))));
    }
    if (m == SLIT || m == LIT || m == EMBERS) {
        glow += gold *
                (m == LIT    ? 7.f
                 : m == SLIT ? (2.9f + 11.f * expf(-sq((timeS - (p.y * .00041f + 3.61f)) * .98f)))
                             : .79f) *
                (.91f + .5f * noise(p * .02f));
    }
    return al;
}
V surface(V o, V d, Hit h, RNG &g, bool reflected = false, V *indirect = nullptr, float *visibility = nullptr,
          V dirAO = 0) {
    V p = o + d * h.t, n = h.n;
    float dx = max(.00001f, h.t * footprint);
    V glow = 0, al;
    float gloss = .65f, metal = .0f, occ = 1;
    if (h.m == VOIDMAT) return V(.00004f);
    if (h.m == LAND || h.m == ROCK) {
        float detail = rough(p * .055f, dx * .055f);
        float tint = fb(p * .00197f, 5);
        float snow = ss(840, 1860, p.y + tint * 1230 + detail * 580);
        float s = ss(.79f - .26f * snow, .94f - .24f * snow, n.y + detail * .48f + .29f * tint);
        float grit = rough(p * 2.3f, dx * 2.3f);
        al = mix(V(.057f, .062f, .069f), V(.181f, .152f, .125f), sat(.54f + 2 * tint + detail));
        al *= .82f + .69f * detail + .66f * grit;
        if (h.m == ROCK) al *= .58f;
        float wet = ss(.37f, .014f, p.y + grit * .14f);
        al = mix(al * (1 - wet * .48f), V(.79f, .855f, .90f) * (.9f + detail * .21f), s * snow);
        n = bump(n, p * .08f, dx * .08f, .9f);
        n = bump(n, p * 2.1f, dx * 2.1f, 1.17f);
        n = bump(n, p * 87, dx * 87, .94f);
        gloss = .67f - .32f * wet + grit * .2f;
        occ = mix(.48f, 1.f, sat(n.y + .2f));
    } else {
        V q = p, ng = n;
        if (h.mesh == 5 && !localRef.empty()) {
            int j = localRef[mobile.f[h.id].a];
            if (j >= 0) {
                auto &space = localSys[j];
                q = space.pivot + space.inv(p - space.pivot);
                ng = space.inv(n);
            }
        }
        al = structure(q, ng, h.m, dx, glow, gloss);
        n = bump(n, q * .021f, dx * .021f, .13f);
        metal = .42f;
    }
    V hp = p + h.ng * max(.00045f, max(len(p) * .0000015f, dx * .0008f));
    float cs = sat(dot(n, sun)), view = sat(dot(n, -d));
    float ao = 1;
    if (visibility) {
        V dir = norm(h.ng + dirAO);
        float dst = h.m == ROCK ? 1.8f : h.m == LAND ? min(1600.f, 1.3f + h.t * .14f) : 1000;
        if (occluded(hp, dir, dst, .0001f)) ao = .125f;
    }
    V c = ambient * al * ((.36f + .64f * sat(.5f + .5f * n.y)) * occ);
    c += ambient * (.026f + .087f * metal) * (.21f + .79f * pow5(1 - view)) * sat(n.y * .5f + .5f);
    if (h.m == ROCK || h.m == LAND) {
        float wet = h.m == ROCK ? .93f : ss(.79f, .01f, p.y) * .3f;
        float skyreflection = ss(.015f, .35f, reflect(d, n).y);
        float r = sat((.051f + .67f * pow5(1 - view)) * wet);
        c += V(.32f, .47f, .66f) * (skyreflection * r);
        if (h.m == ROCK)
            c += V(.84f, .67f, .42f) * wet * (.15f + pow5(1 - view)) * powf(sat(dot(reflect(d, n), sun)), 12.f);
    }
    if (!reflected) {
        *indirect = c;
        if (visibility) *visibility = ao;
        c = 0;
    }
    if (cs > 0) {
        V l = norm(sun + g.sphere() * .0055f);
        if (dot(l, h.ng) > 0 && !occluded(hp, l, 500000, .0001f)) {
            float vis = cloudSun(p);
            float specular = spec(d, n, max(.19f, gloss)) * (.042f + .1f * metal);
            c += solar * (al + min(4.f, specular)) * (vis * cs);
        }
    }
    if (shot == 3 && h.m > ROCK && p.z < 17000) {
        float z = (p.z - 11900 - (p.y * .22078f)) / (1080 - 313.2f * (p.y / 15400));
        float k = expf(-sq((p.y - 3300 - timeS * 1470) / 1250));
        float f = .012f + .224f * k;
        c += V(1, .29f, .044f) * (f * (.22f + .78f * ss(.8f, .0f, abs(z + .34f)))) * (.55f + noise(p * .03f));
        if (p.x < 2800) {
            float v = abs(z + .28f);
            float strip = ss(.022f, .018f, v) + .4f * ss(.004f, .0012f, abs(v - .041f));
            float etch = ss(.98f, .997f, noise(.004f * p.y, .084f * p.z));
            float energy = .31f + 9 * k;
            c += V(1, .309f, .049f) * (strip * .93f + etch) * energy * (.48f + noise(p * .055f));
            c += V(1, .29f, .045f) * k * .12f * expf(-6 * v);
        }
    }
    if (shot == 2 && h.m > ROCK) {
        V center(0, 1830, 11800);
        float r = len(p - center);
        if (timeS > 4.09f && p.z > 10100 && p.z < 14800) {
            int k = clamp(int(roundf((p.z - 11217) / 658)), 0, 4);
            V q = lampPoint(p.x, k) - p;
            float falloff = 1.f / (1.f + dot(q, q) / 22770.f);
            float incidence = .31f + .69f * sat(dot(n, norm(q)));
            c += V(1.f, .347f, .079f) * (al + .028f) * (arcLight(k) * falloff * incidence * 5.87f);
        }
        V dir = norm(center - p);
        float power = .16f + 1.1f * expf(-sq((timeS - 6.18f) / 1.1f));
        c += gold * (al + .03f) * (.08f + .92f * sat(dot(n, dir))) * (power * 4.35f / (.68f + sq(r * .0014f)));
    }
    if (shot == 6) {
        c *= mix(V(1), V(.27f, .31f, .45f), darkening);
        glow *= 1 + breath * 1.12f + wake * 3.f + shock * 6.f;
        float r = len(core - p);
        float v = ss(26300, 0, abs(r - (timeS - 12.91f) * 44200));
        c += V(1, .39f, .13f) * al * ((wake * .34f + v * 5.2f) * sat(dot(n, norm(core - p))));
        if (h.m == LAND) c += V(.039f, .055f, .076f) * al * sat(n.y);
        if (h.m != LAND && p.y < 22000 && h.m != SLIT)
            c += gold * (.17f * v * ss(.84f, .99f, noise(p * .001f)));
    }
    return c + glow;
}
V waterNormal(V p, float dx) {
    float gust = fb((p.x - timeS * .75f) * .21f, p.z * .18f, 3);
    V q = V(p.x, 0, p.z) * V(.63f, 0, 1.6f);
    float a = 0, b = 0;
    for (int k = 0; k < 8; k++) {
        float freq = .094f * (1 << k);
        if (freq * dx > 2) break;
        float x = q.x * freq, z = q.z * freq;
        Ht h = dn(x + .3f * timeS * sqrtf(freq), z - .82f * timeS * sqrtf(freq));
        float amp = ss(2, .12f, freq * dx) * (.6f + gust);
        a += h.x * amp;
        b += h.z * amp;
        q = V(.89f * q.x - .456f * q.z, 0, .456f * q.x + .89f * q.z) + 21.7f;
    }
    return norm(V(a * .036f, 1, b * .063f) + rings(p));
}
vector<V> mirror;
int MW, MH;
void mirrorPass() {
    if (shot != 7) {
        mirror.clear();
        return;
    }
    MW = Q ? 1640 : 416;
    MH = MW * 38 / 100;
    mirror.resize(MW * MH);
#pragma omp parallel for schedule(dynamic, 2)
    for (int j = 0; j < MH; j++)
        for (int i = 0; i < MW; i++) {
            V p = V(cam.o.x, 0.f, cam.o.z);
            V r = norm(V((2.f * i / (MW - 1) - 1) * 1.58f, j * 1.25f / (MH - 1), 1));
            RNG g{hash1(j * MW + i)};
            Hit h = trace(p, r, 650.f, 365000);
            V l = h.m < 0 ? sky(p, r) : surface(p, r, h, g, true);
            l += field(p, r, h.t, h.m == VOIDMAT);
            Fog fog = fogRay(p, r, min(150000.f, h.t), .49f, Q ? 2.04f : 2.49f);
            mirror[j * MW + i] = fog.apply(l);
        }
    timer("water sky");
}
V seaLight(V p, V r, RNG &g) {
    if (!mirror.empty() && r.z > .42f && abs(r.x) < 1.578f * r.z && r.y < 1.247f * r.z) {
        Hit h = trace(p, r, .005f, 690.f);
        if (h.m >= 0) return surface(p, r, h, g, true);
        float x = (.5f + .5f * r.x / (1.58f * r.z)) * (MW - 1), y = r.y / (1.25f * r.z) * (MH - 1);
        int i = x, j = y;
        auto b = mirror.data() + i + j * MW;
        return mix(mix(b[0], b[1], x - i), mix(b[MW], b[MW + 1], x - i), y - j);
    }
    Hit h = trace(p, r, .005f, 365000);
    V l = h.m < 0 ? sky(p, r) : surface(p, r, h, g, true);
    if (shot == 7) l += field(p, r, h.t, h.m == VOIDMAT);
    Fog fog = fogRay(p, r, min(shot == 7 ? 150000.f : 60000.f, h.t), .5f, 4.6f);
    return fog.apply(l);
}
V water(V o, V d, float t, RNG &g) {
    V p = o + d * t;
    V n = waterNormal(p, t * footprint);
    V r = reflect(d, n);
    r.y = abs(r.y);
    float f = .034f + .966f * pow5(1 - sat(-dot(d, n)));
    V c = seaLight(p, r, g);
    return mix(V(.012f, .029f, .037f), c * V(.81f, .89f, .94f), f) +
           solar * (min(1.6f, .018f * spec(d, n, .22f)) * cloudSun(p));
}
