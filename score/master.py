from studio import *
from scipy.ndimage import maximum_filter1d, gaussian_filter1d


def fil(x, f, high=False, n=2):
    return sg.sosfiltfilt(
        sg.butter(n, f, fs=R, btype="highpass" if high else "lowpass", output="sos"), x, axis=0
    ).astype("f")


def automate(name, automation, amplitude, mb, air, side):
    print(name, flush=True)
    y = sf.read(name + ".wav", dtype="float32")[0]
    y = fil(y, 21, True, 2)
    mid = y.mean(1)
    diff = (y[:, 0] - y[:, 1]) * 0.5
    diff = fil(diff, 86, True) * side
    y = np.stack([mid + diff, mid - diff], 1)
    y += fil(y, mb[0]) * (mb[1] - 1)
    y += fil(y, air[0], True) * (air[1] - 1)
    y *= np.interp(np.arange(N) / R, *np.array(automation).T)[:, None] * amplitude
    return y


o = automate(
    "orchestra",
    [
        (0, 0.75),
        (6, 1.04),
        (12, 0.95),
        (24, 1.13),
        (29, 1.01),
        (33, 0.91),
        (38, 0.98),
        (44, 1),
        (46, 1.11),
        (55, 0.91),
        (61, 1.08),
        (63.38, 0.51),
        (63.9, 0.22),
        (64.16, 1),
        (74, 0.95),
        (77, 1.08),
        (80.77, 0.98),
        (81, 0.094),
        (82.1, 0.18),
        (83, 1),
        (90, 1.12),
    ],
    1.29,
    (202, 0.87),
    (1900, 1.31),
    0.81,
)
e = automate(
    "elements",
    [
        (0, 1.33),
        (5, 1.32),
        (11, 1.04),
        (33, 1.02),
        (45, 0.93),
        (49, 0.8),
        (55, 0.94),
        (63.4, 0.88),
        (63.91, 0.24),
        (64.14, 1),
        (70, 0.77),
        (80.88, 0.94),
        (81, 0.22),
        (82, 1.32),
        (88, 1.28),
        (90, 0.32),
    ],
    1.12,
    (130, 0.91),
    (2300, 1.47),
    1.01,
)
s = automate(
    "scale",
    [
        (0, 0.33),
        (2.6, 0.85),
        (4, 0.84),
        (10, 0.83),
        (11, 1.1),
        (15, 0.85),
        (28, 1.01),
        (36, 0.96),
        (39, 0.96),
        (45, 0.81),
        (46, 0.79),
        (54, 0.66),
        (55, 0.98),
        (62, 0.93),
        (63.14, 0.86),
        (63.61, 0.1),
        (63.93, 0.12),
        (64.09, 1.09),
        (69, 1),
        (76, 0.9),
        (77, 1.08),
        (80.71, 0.93),
        (81, 0.034),
        (82.55, 0.08),
        (83.52, 0.49),
        (87, 0.61),
        (89.86, 0.42),
        (90.08, 0.87),
        (96, 1),
    ],
    0.97,
    (99, 1.036),
    (1560, 1.16),
    0.96,
)
b = automate(
    "glass",
    [(0, 0.93), (33, 1), (56, 0.87), (70, 1.08), (80.86, 1.01), (81, 0.09), (83, 1.09), (95, 1)],
    1.53,
    (180, 1),
    (3800, 1.14),
    1,
)
x = o + e + s + b
del o, e, s, b
# Leave the upper bass present for small speakers
bass = fil(x, 97, False)
x += 0.075 * fil(np.tanh(4.1 * bass) - bass * 4.1, 128, True)
x += 0.18 * fil(x, 3620, True)
x *= 1.45
x *= env(timeline(dur), dur, 1.87, 2.98)[:, None]


# rms glue, linked stereo
def smooth(a, k):
    return sg.lfilter([1 - np.exp(-1 / k)], [1, -np.exp(-1 / k)], a)


power = np.sqrt(np.mean(x.reshape(-1, 480, 2) ** 2, (1, 2)))
det = maximum_filter1d(power, 19)
det = gaussian_filter1d(det, 8)
gain = 1 / np.maximum(1, (det / 0.21)) ** 0.34
x *= np.interp(np.arange(N) / 480, np.arange(len(gain)), gain)[:, None]
# transparent, linked peak limiter with 6 ms lookahead
v = np.max(np.abs(x).reshape(-1, 24, 2), axis=(1, 2))
g = np.minimum(1, 0.823 / np.maximum(1.0e-7, maximum_filter1d(v, 29)))
g = gaussian_filter1d(np.minimum(g, smooth(np.pad(g, (1600, 0), constant_values=1), 116)[1600:]), 3)
x *= np.interp(np.arange(N) / 24, np.arange(len(g)), g)[:, None]
print("peak", np.max(abs(x)), "rms", rms(x), "minimum gain", g.min(), flush=True)
sf.write("master.wav", x, R, subtype="PCM_24")
