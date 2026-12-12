from studio import *


def whisper(a, L, level, pan, invert=False):
    t = timeline(L)
    for j in [-1, 1]:
        air = noise(t, 1300, 15000, 2)
        slow = 0.65 + 0.15 * lfo(t, 11)
        slow *= sm(0.52 + 0.17 * lfo(t, 1.4))
        x = noise(t, 2000, 3450) * 0.71 + noise(t, 6600, 12700) * 0.37 + 0.41 * air
        x *= slow * step(t, 0, 0.04) * step(t, L, L * 0.83) * np.exp(-t * 4 / L)
        if invert:
            x = x[::-1]
        near(a, x, level, j * 0.36 + pan, 0.26, 0.47, 0.72)


def metal(t0, n, L, amp, pan):
    t = timeline(L)
    p = hz(n)
    for i, m in enumerate([1, 1.012, 1.501, 2.01, 2.74, 3.98, 4.77, 6.021, 8.81, 11.72, 14.36, 17.05]):
        if p * m > 16800:
            break
        z = 1 if i < 2 else uni(0.16, 0.5)
        x = np.sin(tau * t * p * m + uni(0, tau) + 0.036 * noise(t, 1, 8)) + 0.11 * noise(
            t, p * m * 0.97, p * m * 1.03
        )
        y = x * z * env(t, L, uni(0.001, 0.01), 0.07) * np.exp(-t * (4 + 0.29 * m) / L)
        near(
            t0, y, amp, pan + uni(-0.21, 0.21), 0.37, 0.88, 0.61, echo=(0.72 if 28 < t0 < 39 else 0.12)
        )


def flecks(t0, L, level, notes):
    for i in range(84):
        u = uni(0, L)
        n = gen.choice(notes) + uni(-0.3, 0.3)
        a = step(u, 0, L * 0.51) * step(u, L, L * 0.89)
        t = timeline(uni(0.12, 1.17))
        p = hz(n)
        y = np.sin(tau * p * t) + 0.7 * np.sin(tau * p * 2.71 * t) + 0.46 * noise(t, 4600, 13100)
        near(
            t0 + u,
            env(t, t[-1], 0.004, 0.04) * y * np.exp(-t * 10 / t[-1]),
            level * a * uni(0.18, 1.1),
            uni(-0.89, 0.89),
            0.28,
            0.73,
        )


metal(2.61, 86, 6, 0.002, -0.23)
whisper(0.36, 2.41, 0.004, -0.33, True)
whisper(3.5, 1.92, 0.0036, -0.16)
flecks(3.06, 4.13, 0.0014, [81, 86, 93, 100])
whisper(7.21, 3.82, 0.009, 0.35, True)
whisper(11, 5.7, 0.012, 0.28)
metal(10.99, 62, 8, 0.005, 0.12)
whisper(16.11, 1.03, 0.011, -0.24, True)
whisper(16.86, 3.3, 0.014, 0.26)
flecks(21, 4, 0.0018, [86, 93, 96, 100])
whisper(22.39, 4.83, 0.009, -0.26)
whisper(26.9, 2.19, 0.015, 0.17, True)
metal(29.04, 69, 4.6, 0.004, -0.38)
whisper(29, 2.72, 0.015, -0.12)
for i in range(5):
    t = 33.34 + 0.684 * i
    metal(t, [74, 81, 86, 87, 93][i], 1.67, 0.004, (-1) ** i * 0.44)
    whisper(t, 1.39, 0.021, (-1) ** i * 0.51)
whisper(36.81, 1.25, 0.015, 0.13, True)
whisper(37.96, 4.22, 0.019, 0.11)
flecks(39.26, 6.19, 0.0025, [82, 87, 89, 94, 101])
whisper(41.26, 4.72, 0.016, -0.21, True)
metal(46, 81, 7, 0.004, 0.24)
whisper(46.03, 5, 0.009, -0.32)
whisper(51.4, 3.5, 0.013, 0.29, True)
metal(54.99, 64, 6, 0.0034, 0.48)
flecks(55.66, 7.52, 0.0032, [81, 82, 87, 93, 97, 102])
whisper(60.86, 2.44, 0.016, -0.18, True)
metal(64, 74, 7, 0.008, 0.16)
whisper(64, 4.1, 0.023, 0.07)
whisper(68.93, 3.11, 0.013, -0.16)
flecks(71.88, 5.22, 0.003, [82, 86, 89, 93, 100])
whisper(73.17, 3.8, 0.022, -0.14, True)
whisper(76.96, 4.81, 0.031, 0.11)
metal(76.96, 74, 6, 0.009, -0.27)
metal(83.79, 81, 5, 0.0012, 0.39)
whisper(89.07, 1.1, 0.004, 0.1, True)
metal(90, 74, 5, 0.0031, 0.26)
render("glass")
