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
            float a = ss(.32f, .19f, f) * ss(.41f, .1f, g);
            if (tab(floorf(u * 4), floorf(v * 44)) > .61f) glow += gold * (a * w * .93f);
        }
    }
    al *= max(.21f, (.91f + .52f * (grain - .5f) + grunge * .81f + .65f * stain) * b);
    if (m == SLIT || m == LIT || m == EMBERS) {
        glow += gold *
                (m == LIT    ? 7.f
                 : m == SLIT ? (2.9f + 11.f * expf(-sq((timeS - (p.y * .00041f + 3.61f)) * .98f)))
                             : .79f) *
                (.91f + .5f * noise(p * .02f));
    }
    return al;
}
V surface(V o, V d, Hit h, RNG &g, bool reflected = false, V *indirect = nullptr,
          float *visibility = nullptr, V *emission = nullptr) {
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
        al = structure(p, n, h.m, dx, glow, gloss);
        n = bump(n, p * .021f, dx * .021f, .13f);
        metal = .42f;
    }
    V hp = p + h.ng * max(.00045f, max(len(p) * .0000015f, dx * .0008f));
    float cs = sat(dot(n, sun)), view = sat(dot(n, -d));
    float ao = 1;
    if (!reflected) {
        V dir = norm(h.ng + g.sphere());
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
        *visibility = ao;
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
    if (emission && (h.m == SLIT || h.m == LIT || h.m == EMBERS)) *emission = glow;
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
V water(V o, V d, float t, RNG &g, V &reflectedLight) {
    V p = o + d * t;
    V n = waterNormal(p, t * footprint);
    V r = reflect(d, n);
    r.y = abs(r.y);
    float f = .034f + .966f * pow5(1 - sat(-dot(d, n)));
    Hit h = trace(p, r, .005f, 85000);
    V l = h.m < 0 ? sky(p, r) : surface(p, r, h, g, true, nullptr, nullptr, &reflectedLight);
    Fog fog = fogRay(p, r, min(60000.f, h.t), .5f, 5.7f);
    reflectedLight *= (fog.T * f) * V(.81f, .89f, .94f);
    return mix(V(.012f, .029f, .037f), fog.apply(l) * V(.81f, .89f, .94f), f) +
           solar * (min(1.6f, .018f * spec(d, n, .22f)) * cloudSun(p));
}
