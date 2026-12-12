from studio import *


def gust(start, L, level, tilt, at, rel, pan=0):
    t = timeline(L)
    m = env(t, L, at, rel)
    # banded pressure noise and whistling winds in the clefts
    for i in range(2):
        low = noise(t, 32, 105)
        mid = noise(t, 90, 420)
        air = noise(t, 530, 3200)
        hiss = noise(t, 2850, 10900)
        flow = sm(0.67 + 0.13 * lfo(t, 0.78) + 0.062 * lfo(t, 4))
        f = tilt * (222 + 47 * lfo(t, 0.39) + 6 * lfo(t, 1.6))
        whine = np.cos(phase(f)) * noise(t, 2, 14)
        h = (low * 0.89 + mid * 0.54 + air * 0.091 * tilt + hiss * 0.032 * tilt + whine * 0.175) * flow
        s = 0.54 + 0.18 * lfo(t, 0.8) + 0.12 * lfo(t, 4.6)
        put(start, (h + air * 0.068 * s) * m, level, np.clip((i - 0.5) * 1.43 + pan, -1, 1), 0.23, 0.07)


def flyby(t0, level, L=2.25, side=1, weight=1, air=1.0, metal=0.42):
    t = timeline(L) - L * 0.51
    u = t / L
    r = np.sqrt(1 + np.square(18 * u))
    a = 1 / r
    pan = side * 0.83 * (18 * u / r)
    q = t - 0.31 * L * r / 18
    f0 = 66 / weight
    hum = np.sin(tau * q * f0 + noise(t, 1.8, 8) * 0.08) + 0.48 * np.sin(tau * q * f0 * 2.03)
    hum += 0.21 * np.sin(tau * q * f0 * 5.04) + 0.14 * np.sin(tau * q * f0 * 7.7)
    w = (
        noise(t, 32, 146) * 1.12
        + noise(t, 135, 634) * 0.53
        + noise(t, 423, 3000) * 0.171 * air
        + noise(t, 3200, 7600) * 0.066 * air
    )
    h = (0.74 + 0.1 * lfo(t - t[0], 21) + 0.19 * noise(t, 1.25, 10)) * w
    h += noise(t, 32, 84) * 0.77
    h = h * a**1.43 + hum * a * metal
    near(
        t0 - L * 0.51,
        h * env(t + L * 0.51, L, L * 0.21, L * 0.21),
        level,
        pan,
        0.34,
        0.19,
        0.73 if 29 < t0 < 47 else 0.27,
        echo=(0.84 if 27 < t0 < 43 else 0.22),
    )


def spall(start, L, amp, pan=0.2, small=True, count=110):
    for i in range(count):
        q = gen.exponential(0.29)
        if q > 1:
            continue
        onset = start + L * q
        v = uni(0.12, 0.88) * math.exp(-q * 2)
        h = uni(0.031, 0.28)
        t = timeline(h)
        f = uni(255, 1700) if small else uni(49, 530)
        z = noise(t, f * 0.46, f * 2.2)
        a = (z + 0.45 * np.sin(tau * t * f) + 0.36 * np.sin(tau * t * f * 1.65)) * np.exp(
            -t * uni(11, 43) / h
        )
        a += 0.14 * np.sin(tau * t * f * 2.94) * np.exp(-5 * t / h)
        near(
            onset,
            a * env(t, h, 0.00049, 0.015),
            amp * v,
            np.clip(pan + uni(-0.55, 0.55), -1, 1),
            0.36,
            0.18,
        )


def bubble(t0, amp, base, pan):
    d = 0.23 * (720 / base) ** 0.59
    t = timeline(d)
    f = base * (1 + 0.22 * (1 - np.exp(-22 * t)))
    y = np.sin(phase(f)) * np.exp(-t * 9.3 / d)
    y += 0.29 * noise(t, base * 0.55, min(base * 4.7, 17500)) * np.exp(-t * 23 / d)
    near(t0, y * env(t, d, 0.00082, d * 0.22), amp, pan, 0.19, 0.13)


def splash(start, amp, pan=0, deep=1):
    t = timeline(0.93)
    y = noise(t, 120 / deep, 550 / deep) + 0.36 * noise(t, 510, 2650) + 0.24 * noise(t, 3120, 12800)
    y *= env(t, 0.93, 0.023, 0.57) * np.exp(-t * 5.4)
    near(start, y, amp * 0.82, pan, 0.24, 0.13, -0.78)
    for i in range(77):
        a = gen.exponential(0.145)
        f = min(3540, uni(372, 1450) * (1 + a * 2.4) / deep)
        bubble(
            start + a,
            amp * uni(0.075, 0.65) * np.exp(-2 * a),
            f,
            np.clip(pan + uni(-0.14, 0.14), -1, 1),
        )


def tide(start, L, amp):
    for i in range(2):
        t = timeline(L)
        a = noise(t, 81, 462) + 0.46 * noise(t, 550, 3100) + 0.29 * noise(t, 3500, 9800)
        mod = sm(0.55 + 0.31 * lfo(t, 0.6) + 0.11 * lfo(t, 8.7))
        put(start, a * mod * env(t, L, 0.93, 2.5), amp, 0.74 * (i * 2 - 1), 0.11, 0.04)
    for i in range(int(L * 52)):
        s = uni(0, L - 0.1)
        bubble(
            start + s, amp * uni(0.023, 0.81) * env(s, L, 0.9, 2.6), uni(410, 3710), uni(-0.86, 0.86)
        )


tide(0, 10.85, 0.0061)
tide(81, 9, 0.004)
splash(1.43, 0.0038, 0.61, 0.85)
splash(2.68, 0.007, -0.59, 1.21)
splash(3.42, 0.011, -0.24, 1.56)
splash(3.94, 0.006, 0.64, 1.01)
splash(4.66, 0.007, -0.27)
splash(5.49, 0.0044, -0.48, 0.76)
splash(82.21, 0.005, 0.36)
splash(86.76, 0.0035, -0.58, 0.8)
spall(3.01, 4.55, 0.009, -0.13, True, 146)
spall(5.25, 2.69, 0.007, 0.38)
# swells of wind, loose grit
for q in [
    (0, 11.04, 0.016, 0.81, 2.4, 1.21),
    (8.95, 10.56, 0.021, 1.52, 2.25, 1.99),
    (18.1, 12.2, 0.023, 1.12, 1.63, 2.8),
    (25.3, 10.9, 0.024, 1.34, 3.11, 3.6),
    (34.94, 11.2, 0.034, 1.11, 3.51, 2.66),
    (44, 11.03, 0.014, 0.83, 3.47, 2.83),
    (53.68, 10.4, 0.018, 0.69, 1.51, 0.98),
    (63.85, 17.31, 0.029, 1.01, 4, 1.14),
    (80.87, 9.4, 0.012, 1.3, 0.89, 1.94),
]:
    gust(*q)
for args in [
    (5.81, 0.018, 0.86, -1, 0.72, 0.95, 0.11),
    (10.82, 0.037, 3.52, 1, 1.32, 1.14, 0.37),
    (14.32, 0.019, 2.71, -1, 0.89, 0.58, 0.41),
    (16.84, 0.081, 2.62, -1, 1.12, 1.27, 0.62),
    (17.62, 0.055, 1.37, 1, 0.91, 0.87, 0.37),
    (19.18, 0.033, 3.18, -1, 1.23, 0.83, 0.23),
    (22.27, 0.051, 3.07, 1, 1.4, 1.33, 0.19),
    (24.32, 0.032, 2.93, -1, 1.54, 0.87, 0.21),
    (28.57, 0.064, 3.32, -1, 1.51, 1.36, 0.52),
    (32.79, 0.047, 2.76, 1, 1.03, 0.81, 0.53),
    (35.42, 0.068, 2.16, -1, 1.38, 0.92, 0.6),
    (37.95, 0.055, 2.35, 1, 0.93, 1.39, 0.58),
    (41.14, 0.045, 4.3, 1, 1.46, 0.97, 0.37),
    (45.92, 0.032, 4.14, -1, 1.28, 0.67, 0.15),
    (54.98, 0.05, 3.4, 1, 1.41, 1.01, 0.69),
    (63.43, 0.039, 2.34, -1, 1.36, 1.54, 0.39),
    (65.14, 0.061, 3.19, 1, 1.29, 1.31, 0.44),
    (70.37, 0.035, 3.73, -1, 1.25, 1.04, 0.22),
    (76.92, 0.078, 4.42, 1, 1.4, 1.47, 0.42),
]:
    flyby(*args)
for j in range(5):
    flyby(35.05 + j * 0.693, 0.031 + 0.003 * j, 0.695, (-1) ** j, 1.24 - 0.092 * j, 1.24, 0.35)
    spall(34.81 + j * 0.693, 0.71, 0.011, (-1) ** j * 0.39, False, 32)
spall(28.69, 2.2, 0.011, -0.2, False)
spall(38.17, 5.34, 0.018, -0.26, False, 293)
spall(58.73, 4.5, 0.017, 0.12, False, 265)
spall(74.22, 4.8, 0.023, -0.2, False, 342)
render("elements")
