#pragma once
// A thin luminous strip may occupy only a fraction of a reflected pixel.
// Reconstruct its radiance separately, before the lens, glare and grade.
// The kernel is wider along the ripples. Each pair exchanges equal/opposite
// flux, so even a partly covered waterline conserves light and dry land
// receives none. Reflected textures, wave normals and sunlight stay sharp.
struct WaterLight {
    V emission = 0;
    float coverage = 0;
};

template<size_t NX, size_t NY>
V reflectedDelta(const vector<WaterLight> &lights, int w, int h, int i, int j,
                 const float (&kx)[NX], const float (&ky)[NY]) {
    const WaterLight &a = lights[j * w + i];
    if (a.coverage == 0) return 0;
    constexpr int rx = NX - 1, ry = NY - 1;
    V delta = 0;
    for (int y = max(j - ry, 0); y <= min(j + ry, h - 1); ++y)
        for (int x = max(i - rx, 0); x <= min(i + rx, w - 1); ++x) {
            const WaterLight &b = lights[y * w + x];
            float weight = kx[abs(x - i)] * ky[abs(y - j)];
            delta += (b.emission * a.coverage - a.emission * b.coverage) * weight;
        }
    return delta;
}
V waterCorrection(const vector<WaterLight> &lights, int w, int h, int i, int j) {
    constexpr float narrow[] = {.5f, .25f};
    constexpr float across[] = {70.f / 256, 56.f / 256, 28.f / 256, 8.f / 256, 1.f / 256};
    return w < 1536 ? reflectedDelta(lights, w, h, i, j, narrow, narrow)
                    : reflectedDelta(lights, w, h, i, j, across, narrow);
}
