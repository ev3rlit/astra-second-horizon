#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <omp.h>
#include <embree4/rtcore.h>
using namespace std;
constexpr float pi = 3.14159265359f, tau = 2 * pi, deg = pi / 180;
float sat(float x) {
    return min(max(x, 0.f), 1.f);
}
float frac(float x) {
    return x - floorf(x);
}
float sq(float x) {
    return x * x;
}
float cube(float x) {
    return x * x * x;
}
float pow5(float x) {
    return sq(sq(x)) * x;
}
float sm(float x) {
    return x * x * (3 - 2 * x);
}
float ss(float a, float b, float x) {
    return sm(sat((x - a) / (b - a)));
}
float pulse(float a, float b, float c, float d, float x) {
    return ss(a, b, x) * ss(d, c, x);
}
template <typename T> T mix(T a, T b, float t) {
    return a + (b - a) * t;
}
struct V {
    float x, y, z;
    V() = default;
    constexpr V(float x, float y, float z) : x(x), y(y), z(z) {}
    constexpr V(float v) : x(v), y(v), z(v) {}
    float operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }
    V operator-() const { return {-x, -y, -z}; }
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(V b) const { return {x * b.x, y * b.y, z * b.z}; }
    V operator*(float b) const { return {x * b, y * b, z * b}; }
    V operator/(float b) const { return *this * (1 / b); }
    V operator/(V b) const { return {x / b.x, y / b.y, z / b.z}; }
    V &operator+=(V b) { return *this = *this + b; }
    V &operator-=(V b) { return *this = *this - b; }
    V &operator*=(V b) { return *this = *this * b; }
};
V operator*(float a, V b) {
    return b * a;
}
constexpr V X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
V cross(V a, V b) {
    return {a.y * b.z - b.y * a.z, a.z * b.x - b.z * a.x, a.x * b.y - b.x * a.y};
}
float dot(V a, V b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
float len(V a) {
    return sqrtf(dot(a, a));
}
V norm(V a) {
    return a * (1 / sqrtf(1.e-24f + dot(a, a)));
}
V reflect(V i, V n) {
    return i - n * (2 * dot(i, n));
}
V absv(V a) {
    return {fabsf(a.x), fabsf(a.y), fabsf(a.z)};
}
V maxv(V a, V b) {
    return {max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)};
}
V minv(V a, V b) {
    return {min(a.x, b.x), min(a.y, b.y), min(a.z, b.z)};
}
V sat(V a) {
    return minv(1, maxv(0, a));
}
V expv(V a) {
    return {expf(a.x), expf(a.y), expf(a.z)};
}
V powv(V a, float b) {
    return {powf(a.x, b), powf(a.y, b), powf(a.z, b)};
}
float lum(V a) {
    return dot(a, {.2126f, .7152f, .0722f});
}
V rotY(V a, float t) {
    return {cosf(t) * a.x + sinf(t) * a.z, a.y, cosf(t) * a.z - sinf(t) * a.x};
}
V rotX(V a, float t) {
    return {a.x, cosf(t) * a.y - sinf(t) * a.z, cosf(t) * a.z + sinf(t) * a.y};
}
V rotZ(V a, float t) {
    return {cosf(t) * a.x - sinf(t) * a.y, cosf(t) * a.y + sinf(t) * a.x, a.z};
}
ostream &operator<<(ostream &os, V v) {
    return os << "(" << v.x << "," << v.y << "," << v.z << ")";
}
uint32_t hash1(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
float rnd(uint32_t v) {
    return (hash1(v) >> 8) * 0x1p-24f;
}
// Draws passed to geometry functions are explicitly sequenced. Argument evaluation
// order differs between Apple's Clang and GCC and must not change the world layout.
struct RNG {
    uint32_t s;
    float operator()() { return rnd(s++); }
    float r(float lo, float hi) { return mix(lo, hi, (*this)()); }
    int i(int n) { return int(n * (*this)()); }
    V sphere() {
        float a = tau * (*this)(), z = r(-1, 1), b = sqrtf(1 - z * z);
        return {cosf(a) * b, sinf(a) * b, z};
    }
};
constexpr int N = 1024;
float table[N * N];
float tab(int x, int y) {
    return table[(x & (N - 1)) + N * (y & (N - 1))];
}
void initnoise() {
    for (int i = 0; i < N * N; i++)
        table[i] = rnd(i + 4237);
}
float noise(float x, float y) {
    int i = floorf(x), j = floorf(y);
    float a = sm(x - i), b = sm(y - j);
    return mix(mix(tab(i, j), tab(i + 1, j), a), mix(tab(i, j + 1), tab(i + 1, j + 1), a), b);
}
float noise(V p) {
    int x = floorf(p.x), y = floorf(p.y), z = floorf(p.z);
    float a = sm(p.x - x), b = sm(p.y - y), c = sm(p.z - z);
    x += z * 193;
    y += z * 73;
    return mix(mix(mix(tab(x, y), tab(x + 1, y), a), mix(tab(x, y + 1), tab(x + 1, y + 1), a), b),
               mix(mix(tab(x + 193, y + 73), tab(x + 194, y + 73), a),
                   mix(tab(x + 193, y + 74), tab(x + 194, y + 74), a), b),
               c);
}
float fb(float x, float y, int n = 5, float gain = .5f) {
    float s = 0, a = 1 - gain;
    for (int i = 0; i < n; i++) {
        s += a * (noise(x, y) - .5f);
        float t = x;
        x = 1.62f * x - 1.21f * y + 4.2f;
        y = 1.21f * t + 1.62f * y + 9.1f;
        a *= gain;
    }
    return s;
}
float fb(V p, int n = 5, float gain = .5f) {
    float s = 0, a = 1 - gain;
    for (int i = 0; i < n; i++) {
        s += a * (noise(p) - .5f);
        p = V(p.z + p.y * .17f, p.x, p.y) * 2.03f + 4.7f;
        a *= gain;
    }
    return s;
}
double t0;
void timer(const string &msg) {
    double t = omp_get_wtime();
    cerr << msg << " " << fixed << setprecision(2) << t - t0 << " s\n";
    t0 = t;
}

int shot = 0, W = 960, H = 400, Q = 0, spp = 1;
float timeS, local, dt = 1 / 24.f, scale = 1;
V sun, solar, ambient;
struct Camera {
    V o, f, x, y;
    float tanfov, roll;
    Camera(V p, float yaw, float pitch, float hfov, float bank = 0)
        : o(p), tanfov(tanf(hfov * deg / 2)), roll(bank * deg) {
        f = rotY(rotX(Z, -pitch * deg), yaw * deg);
        x = rotY(X, yaw * deg);
        y = cross(f, x);
        x = x * cosf(roll) + y * sinf(roll);
        y = cross(f, x);
    }
    V dir(float u, float v) const {
        float a = (u * 2 - W) / W, b = (H - 2 * v) / W;
        float k = tanfov * (1 + .024f * (a * a + b * b));
        return norm(f + (x * a + y * b) * k);
    }
};
Camera cam(0, 0, 0, 60);
int frameID = 0;
float duration[] = {11, 10, 9, 8, 9, 9, 17, 9, 8};
float shutter[] = {.48f, .52f, .52f, .52f, .48f, .5f, .5f, .48f, .49f};
float activation, focus, aperture;
float footprint;
V flow;

// Some macOS SDKs predate std::atomic_ref. The generic atomic operations
// work with float on both Clang and GCC and keep depth updates race-free.
inline void raiseDepth(float &value, float candidate) {
    float current;
    __atomic_load(&value, &current, __ATOMIC_RELAXED);
    while (candidate > current &&
           !__atomic_compare_exchange(&value, &current, &candidate, true, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
    }
}
