from studio import *


def opening(start, L, n, amp, attack, release, pan=0, travel=0, bend=0, drive=1):
    t = timeline(L)
    mod = step(t, 0, attack) * step(t, L, L - release)
    soft = np.clip(0.51 + 0.46 * mod + 0.052 * lfo(t, 0.41), 0, 1)
    # an immense, slowly drifting, two-lipped pipe
    for i in [-1, 1]:
        f = hz(n) * 2 ** (
            (lfo(t, 0.8) * 2.7 + 4 * i + 34 * np.exp(-t * 1.42) + bend * step(t, 0.12 * L, L)) / 1200
        )
        p = phase(f, uni(0, tau))
        a = p * 0.4992 + uni(-2, 2)
        roar = noise(t, 12, 97)
        y = np.sin(p + 0.037 * roar + 0.14 * np.sin(a * 1.007))
        y += 0.48 * np.sin(2.002 * p + 0.41 * np.sin(a) + 0.13 * roar)
        z = np.sin(3.002 * p + 0.13 * np.cos(a * 0.99) + 0.08 * roar) + 0.68 * np.sin(
            5.006 * p + 0.17 * roar
        )
        z += 0.57 * np.cos(7.018 * p + 0.44 * np.sin(a) + 0.23 * roar)
        z += 0.37 * np.sin(9.031 * p + np.sin(a * 0.72) + 0.25 * roar) + 0.17 * np.cos(
            13.071 * p + 0.46 * roar
        )
        y = y * 0.86 + 0.47 * z * soft**4
        y = np.tanh(y * (0.79 + drive * soft)) * mod
        put(start, y, amp, pan + 0.22 * i + travel * (t / L - 0.5), 0.38, 0.52)


def sub(start, L, n, vol, a=0.33, r=1.43, bend=0):
    t = timeline(L)
    p = phase(hz(n) * 2 ** ((bend * step(t, L * 0.05, L) + lfo(t, 0.9) * 1.78) / 1200))
    y = np.sin(p) + 0.23 * np.sin(2 * p + 0.09 * np.sin(0.49 * p)) + 0.094 * np.cos(3 * p)
    put(start, env(t, L, a, r) * y * (0.89 + 0.11 * np.sin(3.93 * t)), vol, 0, 0.05, 0.024)


def slam(start, vol, f=38, L=5, sharp=0.54, pan=0):
    t = timeline(L)
    # Striking a hollow mass. Early fracture and three groups of elastic modes.
    p = phase(f * (0.91 + 0.58 * np.exp(-5 * t) + 1.9 * np.exp(-54 * t)))
    y = np.sin(p) + 0.39 * np.sin(1.87 * p + 0.105 * noise(t, 2, 16)) + 0.16 * np.cos(3.5 * p)
    y = np.tanh(y * 1.42) * np.exp(-t * 5.1 / L)
    y += 0.59 * noise(t, 25, 112) * np.exp(-t * 6.8 / L)
    put(start, y * env(t, L, 0.024, 0.76), vol, pan * 0.22, 0.26, 0.23)
    for i in [-1, 1]:
        z = noise(t, 110, 441) * 0.57 + noise(t, 628, 5200) * 0.19 + noise(t, 6000, 13800) * 0.06
        z *= np.exp(-t * 22 / L) * env(t, L, 0.002, 0.01)
        h = 0
        for j, m in enumerate([1.39, 2.36, 3.22, 5.13, 8.11, 9.72, 16.81, 22.16, 31.89, 46.02]):
            h += (
                np.sin(tau * t * f * m * uni(0.98, 1.02) + uni(-2, 2))
                * (0.27 / (1 + 0.33 * j))
                * np.exp(-t * uni(2.6, 6.6) / L)
            )
        put(
            start + uni(-0.011, 0.019),
            z + h * env(t, L, 0.04, 1.06),
            vol * sharp,
            pan + i * 0.46,
            0.46,
            0.59,
        )


def pull(start, L, vol, lo, high):
    t = timeline(L)
    q = t / L
    for i in [-1, 1]:
        a = lo * 2 ** (math.log2(high / lo) * q)
        f = a * (1 + i * 0.013 + 0.009 * lfo(t, 1.7))
        y = np.zeros_like(t)
        for m in [1, 1.504, 2.02, 4.037, 6.31, 9.04]:
            k = f * m
            y += (
                np.sin(phase(k, uni(-2, 2)) + 0.09 * noise(t, 4, 31))
                * np.exp(-sq(np.log2(k / 196) / 2.14))
                * 0.38
            )
        y += noise(t, 91, 1370) * 0.155
        put(start, y * q**1.73 * env(t, L, 0.05, L * 0.16), vol, i * 0.62, 0.25, 0.31)


def sq(x):
    return x * x


def crack(start, vol, lo=39):
    for j in range(10):
        b = gen.exponential(0.39)
        L = uni(0.15, 2.67)
        t = timeline(L)
        f = lo * uni(1, 2.5) * (1 + 0.47 * np.exp(-t * 9.61))
        y = noise(t, 38, 430) * 0.52 + noise(t, 770, 6700) * 0.087 + 0.55 * np.sin(phase(f))
        put(
            start + b,
            y * env(t, L, 0.001, 0.072) * np.exp(-t * 9 / L),
            vol * math.exp(-b * 3.1),
            uni(-0.64, 0.64),
            0.48,
            0.59,
        )


# Pre-echo
sub(0.2, 10.72, 26, 0.033, 4.08, 2.7, -26)
opening(1.7, 8.9, 38, 0.015, 4.36, 3.1, -0.26, 0.58, -51)
slam(2.61, 0.031, 42, 4.2, 0.34, -0.29)
crack(3.33, 0.017, 91)
opening(4.61, 7.1, 33, 0.031, 2.96, 3.4, 0.17, -0.61, -76)
pull(6.32, 4.57, 0.021, 34, 132)
# causeway
slam(11, 0.126, 36.8, 7.8, 0.34, 0.11)
sub(11, 8.04, 26, 0.078, 0.24, 1.72)
opening(10.87, 8.76, 38, 0.033, 0.95, 3.61, -0.11, 0.35, 0)
opening(11.35, 7.2, 45, 0.023, 2.5, 3.31, 0.26, -0.46, -12)
sub(17.26, 6.58, 22, 0.066, 1.87, 1.4)
slam(18.97, 0.074, 31, 4.9, 0.16, -0.15)
opening(19.03, 7.19, 34, 0.026, 1.81, 3.36, -0.1, 0.2, 0)
crack(22.65, 0.031, 71)
sub(23.4, 5.37, 29, 0.054, 1.44, 1.75)
pull(23.21, 5.78, 0.029, 40, 137)
opening(24.19, 5.71, 29, 0.027, 3.21, 2.46, 0.17, -0.23, -75)
# gate
slam(28.99, 0.134, 39, 6, 0.45)
sub(29, 7.8, 26, 0.084, 0.14, 2.84)
opening(29, 7.89, 38, 0.043, 0.53, 1.69, -0.23, 0.22, -43, 1.44)
opening(29.45, 7.76, 45, 0.022, 2.46, 2.1, 0.19, -0.52, -117)
for i in range(5):
    t = 33.36 + 0.684 * i
    slam(t, 0.031 + 0.005 * i, [66, 55, 73, 55, 38][i], 2.61, 0.5, (-1) ** i * 0.31)
    pull(t - 0.42, 0.5, 0.016, 100, 282)
crack(34.87, 0.02)
sub(35.6, 2.38, 21, 0.055, 0.14, 0.96, -257)
pull(36.19, 1.76, 0.036, 32, 215)
# vertical ascent
slam(37.995, 0.146, 39, 6.25, 0.42)
opening(37.92, 8.13, 39, 0.041, 0.48, 1.63, 0.01, 0.51, 25, 1.26)
opening(38.71, 6.91, 46, 0.028, 1.51, 2.22, -0.31, 0.51, 213)
crack(38.21, 0.042)
sub(38, 7.77, 27, 0.073, 0.76, 1.74)
pull(38.62, 7.26, 0.047, 25, 231)
pull(40.22, 5.57, 0.023, 90, 346)
opening(42.31, 4.4, 53, 0.023, 2.46, 1.71, 0.24, 0.33, 71)
# half-light
slam(46, 0.047, 33, 4.98, 0.18)
sub(46, 8, 26, 0.036, 1.13, 3.26)
opening(47.6, 7.6, 38, 0.016, 2.82, 2.31, 0.19, -0.48, 0)
pull(51.02, 3.91, 0.024, 66, 173)
# voice of the sphere
slam(54.994, 0.146, 31, 7.14, 0.28)
opening(54.87, 8.59, 33, 0.047, 0.87, 1.26, 0.14, -0.53, -97, 1.44)
sub(55, 8.24, 21, 0.106, 0.12, 0.83, -35)
for j in range(4):
    t0 = 56.34 + j * 1.67
    if j < 3:
        slam(t0, 0.052 + j * 0.012, 44, 2.53, 0.15, -0.2)
        slam(t0 + 0.31, 0.026 + j * 0.007, 57, 1.96, 0.14, 0.14)
opening(56.14, 7.11, 40, 0.032, 3.67, 0.58, -0.19, 0.53, -154)
pull(57.05, 6.42, 0.05, 32, 347)
pull(58.72, 4.66, 0.032, 69, 502)
crack(61.45, 0.051)
# the entire machine
for j, (t, L, n) in enumerate(
    [(63.98, 5.86, 26), (68.96, 5.09, 24), (73.17, 4.46, 22), (76.94, 4.24, 26)]
):
    slam(t, [0.18, 0.1, 0.119, 0.19][j], hz(n), L + 1.03, 0.3 if j != 3 else 0.58)
    sub(t, L, n, 0.098, 0.22, 0.93)
    opening(t, L + 0.27, n + 12, 0.047, 0.52, 1.44, -0.09, 0.44, 0, 1.78)
    opening(t + 0.14, L - 0.07, n + 19, 0.026, 1.13, 1.36, 0.2, -0.22, 5, 1.37)
crack(64.03, 0.054)
pull(70.67, 6.23, 0.041, 28, 291)
pull(73.21, 3.76, 0.045, 38, 401)
crack(76.84, 0.059)
# Return
sub(81.27, 8.2, 26, 0.033, 1.16, 3.31)
opening(82.98, 7.2, 33, 0.017, 3.12, 2.64, 0.07, 0.19, -14)
pull(86.75, 3.16, 0.019, 35, 85)
slam(90, 0.119, 36.71, 5.74, 0.15)
sub(90, 5.67, 26, 0.058, 0.08, 4.35)
opening(89.97, 5.87, 38, 0.025, 0.43, 4.22, -0.13, -0.23, -11)
render("scale")
