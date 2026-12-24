"""KnockSense - feature extraction (Python reference).

Each event is a 1 s window of 200 accelerometer samples (x, y, z in m/s^2)
captured at 200 Hz, with 40 samples before the trigger.
The same 16 features are computed on the Arduino in knock_features.h.
"""
import numpy as np

FS = 200          # sampling rate (Hz)
PRE = 40          # samples kept before the trigger

FEATURE_NAMES = ['m_max', 'm_mean', 'm_std', 'x_std', 'x_max', 'y_std', 'y_max',
                 'z_std', 'z_max', 'n_impacts', 'active_span', 'active_time',
                 'zero_crossings', 'early_energy', 'tilt_change', 'mean_slope']


def load_windows(path, drop=()):
    """Read 'W,label,id,x0,y0,z0,...' lines written by 02_data_capture.ino."""
    windows, labels, ids = [], [], []
    for line in open(path).read().splitlines():
        if not line.startswith('W,'):
            continue
        p = line.strip().split(',')
        n = int(p[2])
        if n in drop:
            continue
        v = np.array(list(map(float, p[3:])), dtype=np.float32).reshape(-1, 3)
        windows.append(v); labels.append(p[1]); ids.append(n)
    return windows, labels, ids


def features(v):
    base = v[:30].mean(0)
    d = v - base                      # remove gravity / resting position
    m = np.abs(d).sum(1)              # L1 deviation magnitude (same as the trigger)
    f = [m.max(), m.mean(), m.std()]
    for a in range(3):
        f.append(d[:, a].std())
        f.append(np.abs(d[:, a]).max())
    # number of impacts: local peaks above 3 m/s^2 at least 60 ms apart
    thr, peaks, last = 3.0, 0, -100
    for i in range(1, len(m) - 1):
        if m[i] > thr and m[i] >= m[i - 1] and m[i] >= m[i + 1] and i - last > 12:
            peaks += 1; last = i
    f.append(peaks)
    above = np.where(m > 1.5)[0]
    f.append((above.max() - above.min()) / FS if len(above) else 0.0)   # active span (s)
    f.append(len(above) / FS)                                           # active time (s)
    # zero crossings of the most energetic axis (rough frequency estimate)
    a = int(np.argmax(d.std(0))); s = d[:, a] - d[:, a].mean()
    f.append(((s[:-1] * s[1:]) < 0).sum())
    # share of the energy in the 200 ms after the trigger
    e = m ** 2; f.append(e[PRE:PRE + 40].sum() / (e.sum() + 1e-6))
    # tilt change: final resting position vs initial (the door moved)
    f.append(np.abs(v[-30:].mean(0) - base).sum())
    # mean slope: sharp impacts change quickly
    f.append(np.abs(np.diff(d, axis=0)).sum(1).mean())
    return np.array(f, dtype=np.float32)
