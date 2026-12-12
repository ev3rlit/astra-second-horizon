import os

os.environ["OPENBLAS_NUM_THREADS"] = "1"
os.environ["OMP_NUM_THREADS"] = "1"
import numpy as np
import scipy.signal as sg
import soundfile as sf
import re, math, json
from functools import lru_cache

R = 48000
dur = 96
N = R * dur
pi = np.pi
tau = 2 * pi
gen = np.random.default_rng(713)
uni = gen.uniform


def hz(n):
    return 440.0 * 2 ** ((n - 69.0) / 12.0)


def timeline(s):
    return np.arange(round(R * s), dtype=np.float64) / R


def rms(x):
    return np.sqrt(1.0e-17 + np.mean(x * x))


def unit(x):
    return x / rms(x)


def db(d):
    return 10 ** (d / 20.0)


def sm(x):
    x = np.clip(x, 0, 1)
    return x * x * (3.0 - 2 * x)


def step(t, a, b):
    return sm((t - a) / (b - a))


def env(t, L, a=0.2, r=1.0):
    return step(t, 0, a) * step(t, L, L - r)


def curve(t, points, smooth=True):
    x, y = np.array(points).T
    if not smooth:
        return np.interp(t, x, y)
    u = np.interp(t, x, np.arange(len(x)))
    i = np.minimum(len(x) - 2, u.astype(int))
    return y[i] + (y[i + 1] - y[i]) * sm(u - i)


def filt(x, lo=None, hi=None, n=3):
    if lo and hi:
        b = sg.butter(n, [lo, hi], fs=R, btype="bandpass", output="sos")
    elif lo:
        b = sg.butter(n, lo, fs=R, btype="highpass", output="sos")
    else:
        b = sg.butter(n, hi, fs=R, btype="lowpass", output="sos")
    return sg.sosfilt(b, x, axis=0).astype(np.float32)


def noise(t, lo, hi, n=3):
    return unit(filt(gen.standard_normal(len(t), dtype=np.float32), lo, hi, n))


def lfo(t, rate):
    return np.interp(
        t, np.arange(int(t[-1] * rate) + 2) / rate, gen.standard_normal(int(t[-1] * rate) + 2)
    )


def phase(f, init=0):
    return init + tau / R * np.cumsum(f)


def bus():
    return np.zeros((N, 2), np.float32)


dry, room, large = bus(), bus(), bus()


def put(start, y, amp=1, pan=0, wet=0.2, far=0.15):
    if y.ndim == 1:
        if isinstance(pan, np.ndarray):
            pan = np.clip(pan, -1, 1)
        y = np.stack((y * np.sqrt(1 - pan), y * np.sqrt(1 + pan)), 1)
    else:
        y = y * np.array([np.sqrt(1 - pan), np.sqrt(1 + pan)])
    y = (y * amp).astype(np.float32)
    k = round(R * start)
    if k < 0:
        y = y[-k:]
        k = 0
    if k >= N:
        return
    y = y[: N - k]
    dry[k : k + len(y)] += y
    if wet:
        room[k : k + len(y)] += y * wet
    if far:
        large[k : k + len(y)] += y * far


def ir(length, delay, lo, hi, spread):
    t = timeline(length)
    y = np.zeros(len(t))
    for k, (lo, hi, L, att) in enumerate(
        [(lo, 260, length, 0.37), (260, 2000, length * 0.87, 0.72), (2000, hi, length * 0.45, 0.59)]
    ):
        n = noise(t, lo, hi, 2)
        y += n * np.exp(-t * 6.91 / L) * step(t, delay, delay + 0.051 * spread) * att
    for j in range(26):
        k = round(R * uni(delay, delay + 0.25 * spread))
        y[k] += uni(-8, 8) * np.exp(-3.5 * k / R / length)
    return (y / np.linalg.norm(y)).astype(np.float32)


def render(name):
    global dry
    for send, L, d, lo, hi, s, a in [
        (room, 3.8, 0.028, 110, 12000, 1.0, 0.51),
        (large, 13.1, 0.119, 79, 7400, 2.1, 0.41),
    ]:
        for i in range(2):
            h = ir(L, d + uni(0, 0.009), lo, hi, s)
            y = sg.oaconvolve(send[:, i] * 0.78 + send[:, 1 - i] * 0.28, h)[:N]
            dry[:, i] += a * y
    print(name, round(float(rms(dry)), 4), np.max(abs(dry)), flush=True)
    sf.write(name + ".wav", dry, R, subtype="FLOAT")


@lru_cache(maxsize=90)
def read(name):
    x, r = sf.read("vs/" + name, always_2d=True, dtype="float32")
    if x.shape[1] > 2:
        x = x[:, :2]
    if x.shape[1] == 1:
        x = np.repeat(x, 2, axis=1)
    return x, r


def stretch(x, r, length, pitch, drift=None, offset=0):
    t = timeline(length)
    u = t * pitch
    if drift is not None:
        u = np.cumsum(pitch * 2 ** (np.asarray(drift) / 1200)) / R
    u = (u + offset) * r
    # multi-grain overlap when the requested bow exceeds one take
    end = len(x) - 3
    e = min(end * 0.77, int(r * 5.5))
    if u[-1] > end * 0.9 and end > r:
        a = end * 0.88 - e
        w = min(int(0.34 * r), int(e * 0.15))
        uu = u.copy()
        m = uu > a + w
        uu[m] = a + w + np.mod(uu[m] - a - w, e - w)
        v = step(uu, a + e - w, a + e)
        i = np.arange(len(x))
        z = np.stack(
            [np.interp(uu, i, ch) * (1 - v) + np.interp(uu - e + w, i, ch) * v for ch in x.T], 1
        )
    else:
        i = np.arange(len(x))
        z = np.stack([np.interp(u, i, ch, right=0) for ch in x.T], 1)
    return z.astype(np.float32)


lib = {}
for name in sorted(os.listdir("vs")):
    tags = {
        "MOHorn": "hn",
        "Tuba3": "tu",
        "tenortbn": "tb",
        "VlnEns_sus": "vn",
        "VlnEns_Trem": "tr",
        "susvib": "vc",
        "BKCtb": "bs",
    }
    key = next((v for k, v in tags.items() if name.startswith(k)), None)
    if not key:
        continue
    m = re.search("_([A-G]#?)([0-5])_v([1-4])", name)
    if not m:
        continue
    p = (
        int(m[2]) * 12
        + 24
        + ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"].index(m[1])
    )
    lib.setdefault(key, []).append((name, p, int(m[3])))


def play(
    inst,
    start,
    L,
    n,
    amp,
    a=0.65,
    r=0.95,
    pan=0,
    v=2,
    wet=0.33,
    far=0.31,
    sw=0.14,
    bend=0,
    offset=0,
    bright=1,
):
    # each line played by a slightly different section
    sel = min(lib[inst], key=lambda x: abs(x[1] - n) + 0.51 * abs(x[2] - v) + 0.08 * (x[1] < n))
    x, rate = read(sel[0])
    t = timeline(L)
    drift = lfo(t, 1.25) * 1.7 + uni(-3, 3) + bend * step(t, L * 0.25, L)
    y = stretch(x, rate, L, 2 ** ((n - sel[1]) / 12), drift, offset)
    y = filt(
        y,
        max(21, hz(n) * 0.63),
        min(
            17000,
            bright
            * {"vc": 4000, "vn": 7200, "tr": 6950, "bs": 1800, "hn": 3100, "tb": 3650, "tu": 2400}[
                inst
            ],
        ),
        2,
    )
    y = unit(y) * env(t, L, a, r)[:, None] * (1.0 + sw * np.sin(2 * pi * t / L - 2.12))[:, None]
    put(start, y, amp, pan, wet, far)


def obj(
    name, start, L, amp, speed=1, pan=0, wet=0.32, far=0.55, rev=False, lo=27, hi=7600, a=0.02, r=1.2
):
    name = next(q for q in os.listdir("vs") if q.startswith(name))
    x, rate = read(name)
    t = timeline(L)
    j = t * rate * speed
    y = np.stack([np.interp(j, np.arange(len(ch)), ch, right=0) for ch in x.T], 1)
    if rev:
        y = y[::-1]
    put(start, unit(filt(y, lo, hi)) * env(t, L, a, r)[:, None], amp, pan, wet, far)


def bell(start, n, L, amp, pan=0, hard=1, far=0.8):
    t = timeline(L)
    s = 0
    for k, (mult, v) in enumerate(
        zip(
            [0.5, 1, 1.0014, 1.498, 2.005, 2.72, 3.003, 4.05, 5.37, 6.85, 8.92, 11.9],
            [0.12, 1, 0.53, 0.16, 0.37, 0.12, 0.15, 0.18, 0.09, 0.07, 0.05, 0.027],
        )
    ):
        a = uni(0.002, 0.041) / hard
        f = hz(n) * mult
        fall = 1 / (1 + 0.23 * mult)
        s += (
            np.sin(tau * f * t + uni(-pi, pi) + 0.31 * np.exp(-16 * t))
            * v
            * (1 if k < 4 else hard)
            * step(t, 0, a)
            * np.exp(-t * 3.5 / (L * fall))
        )
    put(start, s * env(t, L, 0.002, L * 0.22), amp, pan, 0.38, far)


def voice(start, L, n, amp, a=1.4, r=1.5, pan=0, bright=0.5, glide=0, far=0.56):
    # multiple asynchronously swelling vocal tracts with moving formants
    t = timeline(L)
    f = hz(n)
    for j in range(4):
        y = np.zeros_like(t)
        vib = uni(0.011, 0.026)
        p = phase(
            f
            * 2
            ** (
                (
                    lfo(t, 2.98) * 5
                    + uni(-9, 9)
                    + np.sin(t * uni(28, 35)) * vib * 420
                    + glide * step(t, L * 0.34, L)
                )
                / 1200
            ),
            uni(0, tau),
        )
        openv = step(t, 0, L * 0.7) * bright
        shift = uni(0.91, 1.15)
        for k in range(1, min(52, int(5370 / f))):
            w = k * f / shift

            def g(h, b):
                return math.exp(-(((w - h) / b) ** 2))

            o = g(362, 96) + 0.43 * g(731, 135) + 0.076 * g(2300, 218) + 0.052 * g(3250, 440)
            ah = g(680, 154) + 0.82 * g(1100, 193) + 0.24 * g(2550, 360) + 0.071 * g(3700, 590)
            gain = (0.272 + k * 0.009) / (k**1.3)
            if ah + o + gain < 0.003:
                continue
            h = ((1 - openv) * o + openv * ah + gain) / (k**0.69)
            y += np.sin(k * p + uni(0, pi)) * h
        y = unit(y) + noise(t, 820, 6200) * 0.017
        put(
            start + uni(-0.081, 0.1),
            y * env(t, L, a, r) * (1 + 0.065 * lfo(t, 1.21)),
            amp * 0.49,
            np.clip(pan + uni(-0.39, 0.39), -0.9, 0.9),
            0.3,
            far,
        )


def earspace(mono, pan, elevation=0.0):
    # Spherical head. Leave reverberation on the stereo stage.
    p = np.clip(pan, -0.99, 0.99)
    theta = np.arcsin(0.947 * p)
    dt = 0.0875 / 343.0 * R * (theta + np.sin(theta))
    k = np.arange(len(mono))
    # low and high bands with a common phase delay
    low = sg.lfilter([0.25, 0.5, 0.25], [1], mono)
    low = sg.lfilter([0.34], [1, -0.66], low)
    middle = mono - low
    out = []
    for side in [-1.0, 1.0]:
        loc = p * side
        shadow = np.maximum(-loc, 0.0)
        g0 = np.sqrt(1 + loc * 0.45)
        g1 = np.sqrt(1 + loc * 0.92)
        shaped = low * g0 + middle * g1
        if elevation:
            # short pinna reflection, changing the notch with elevation
            delay = int(round(R * (0.000071 + 0.000019 * elevation)))
            shaped = shaped + 0.127 * elevation * np.pad(middle[:-delay], (delay, 0))
        x = np.interp(k - np.maximum(-dt * side, 0), k, shaped, left=0)
        out.append(x)
    return np.stack(out, 1).astype("f")


def near(start, mono, amp, pan, wet=0.2, far=0.15, elevation=0.0, echo=0.0):
    y = earspace(mono, pan, elevation)
    put(start, y, amp, 0, 0, 0)
    k = int(round(R * start))
    # reverb sends follow the location but do not receive a second head transfer
    z = np.stack([mono * np.sqrt(1 - pan), mono * np.sqrt(1 + pan)], 1)
    z = z[: N - k] * amp
    room[k : k + len(z)] += z * wet
    large[k : k + len(z)] += z * far
    if echo:
        x = filt(mono, 111, 3350)
        for secs, side, g in (
            (0.136, -0.62, 0.167),
            (0.304, 0.58, 0.104),
            (0.417, -0.37, 0.092),
            (0.842, 0.33, 0.070),
        ):
            put(start + secs, x, amp * g * echo, side, 0.34, 0.5)
