#pragma once
struct Img {
    int w, h;
    vector<V> arr;
    Img(int w, int h) : w(w), h(h), arr(w * h) {}
    V at(int x, int y) const { return arr[clamp(y, 0, h - 1) * w + clamp(x, 0, w - 1)]; }
    V sample(float x, float y) const {
        int i = floorf(x), j = floorf(y);
        float u = x - i, v = y - j;
        return mix(mix(at(i, j), at(i + 1, j), u), mix(at(i, j + 1), at(i + 1, j + 1), u), v);
    }
    Img down() {
        Img dst((w + 1) / 2, (h + 1) / 2);
#pragma omp parallel for
        for (int y = 0; y < dst.h; y++)
            for (int x = 0; x < dst.w; x++)
                dst.arr[y * dst.w + x] = .25f * (at(x * 2, y * 2) + at(x * 2 + 1, y * 2) +
                                                 at(x * 2, y * 2 + 1) + at(x * 2 + 1, y * 2 + 1));
        return dst;
    }
    Img blur(int rad, float ratio = 1.f) {
        Img a(w, h), b(w, h);
        auto pass = [&](Img &dst, Img &src, int n, int dx, int dy) {
            vector<float> k;
            float s = 0;
            for (int i = -n; i <= n; i++) {
                float v = expf(-2.f * sq(i / (n + .01f)));
                s += v;
                k.push_back(v);
            }
#pragma omp parallel for
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    V sum = 0;
                    for (int i = -n; i <= n; i++)
                        sum += src.at(x + dx * i, y + dy * i) * k[i + n];
                    dst.arr[y * w + x] = sum / s;
                }
        };
        pass(a, *this, rad, 1, 0);
        pass(b, a, roundf(rad * ratio), 0, 1);
        return b;
    }
};
V grade(V c) {
    c = maxv(c, 0);
    float l = lum(c);
    c = mix(V(l), c, .82f);
    c *= V(.92f, 1.023f, .993f);
    c *= mix(V(.75f, 1.04f, 1.095f), V(1.07f, 1, .893f), ss(.065f, .98f, l));
    V x = powv(c, .98f);
    // soft film toe, black floor and rolled highlights
    V k = powv(x, 1.69f);
    V col = k / (k + .325f);
    col = mix(col, V(lum(col)), ss(.58f, 1.f, lum(col)) * .37f);
    col = powv(sat(col), .46f);
    col = V(.009f, .016f, .024f) + V(.991f, .984f, .976f) * col;
    return col;
}
void save(string name) {
    Img full(W, H);
    full.arr.swap(frame);
    Img half = full.down();
    Img near = half.blur(3);
    Img med = half.down().blur(6);
    Img far = med.down().down().blur(8);
    Img broad = far.down().blur(9);
    Img star = half.down();
    for (V &c : star.arr)
        c = maxv(c - 1.65f, 0.f);
    star = star.blur(W / 25, .018f);
    vector<unsigned char> rgb(W * H * 3);
#pragma omp parallel for
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            float u = (i * 2.f - W) / W, v = (j * 2.f - H) / W;
            float r = (u * u + v * v);
            float ca = W * .00049f * r;
            V c = full.at(i, j);
            c.x = full.sample(i + u * ca, j + v * ca).x;
            c.z = full.sample(i - u * ca * .81f, j - v * ca * .81f).z;
            float x = i + .5f, y = j + .5f;
            V a = near.sample(x * .5f - .5f, y * .5f - .5f);
            V b = med.sample(x * .25f - .5f, y * .25f - .5f);
            V h = far.sample(x / 16 - .5f, y / 16 - .5f);
            V f = broad.sample(x / 32 - .5f, y / 32 - .5f);
            V gl = star.sample(x * .25f - .5f, y * .25f - .5f);
            V hl = a * .092f + b * .05f + h * .027f + f * .017f;
            c = c * .91f + hl * V(1, .87f, .73f) + gl * V(.092f, .095f, .12f);
            c *= powf((.11f + lum(c)) / (.11f + lum(h)), .157f);
            c = grade(c * (exposure * (1 - .34f * r)));
            float grain = (rnd(i + j * W + int(timeS * 24) * 342313u) + rnd(i + j * W + 768723u) - 1) * .012f;
            for (int k = 0; k < 3; k++)
                rgb[(j * W + i) * 3 + k] = roundf(255 * sat(c[k] + grain));
        }
    FILE *f = fopen(name.c_str(), "wb");
    if (!f) throw runtime_error("Could not open " + name + " (" + strerror(errno) + ")");
    bool ok = fprintf(f, "P6\n%d %d\n255\n", W, H) > 0 && fwrite(rgb.data(), 1, rgb.size(), f) == rgb.size();
    int rc = fclose(f);
    if (!ok || rc) throw runtime_error("Incomplete frame. Check free space and permissions in " + name);
    timer("save");
}
