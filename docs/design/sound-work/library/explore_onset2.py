"""Exploration 5: variants of the attack-timing cue, over the five instruments.
  rise60     envelope rise, full band, 1 ms smoothing, 60 ms window (explore_onset.py)
  hf100      the same on the band above 1 kHz (4th-order Butterworth high-pass, zero phase), 100 ms window
  rise200    full band, 200 ms window
Then the whole recording's correlation peaks (local maxima at 80 % of the best or more).
usage: python -E -P explore_onset2.py STYLE-SUBSTRING..."""
import os
import sys

import numpy as np
from scipy import ndimage, signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int  # noqa: E402
from explore_bands import curves  # noqa: E402
from explore_onset import first_over  # noqa: E402


def rise(l, r, rate, maxlag, window, smooth=0.001):
    el = ndimage.uniform_filter1d(np.abs(l), max(1, int(smooth * rate)))
    er = ndimage.uniform_filter1d(np.abs(r), max(1, int(smooth * rate)))
    a = min(first_over(l, 0.03, rate), first_over(r, 0.03, rate))
    s = slice(max(0, a - int(0.005 * rate)), a + int(window * rate))
    dl = np.maximum(np.diff(el[s]), 0)
    dr = np.maximum(np.diff(er[s]), 0)
    vals = []
    for d in range(-maxlag, maxlag + 1):
        vals.append(np.dot(dl[:len(dl) - d], dr[d:]) if d >= 0 else np.dot(dl[-d:], dr[:len(dr) + d]))
    vals = np.array(vals)
    k = int(np.argmax(vals))
    # how clear the peak is: its height over the mean of the curve
    return k - maxlag, vals[k] / max(np.mean(vals), 1e-30)


def main():
    for style in all_styles():
        if not any(s in style for s in sys.argv[1:]):
            continue
        print("==", style)
        for z in manifest(style):
            if z.channels != 2:
                continue
            x, fs, bits = decode_int(os.path.join(LIB, style, z.file))
            l, r = x[:, 0] / fs, x[:, 1] / fs
            m = int(round(0.003 * z.rate))
            lags, whole, cons, keep = curves(l, r, z.rate, m)
            pk = [i for i in range(1, len(whole) - 1) if whole[i] >= whole[i - 1] and whole[i] >= whole[i + 1] and whole[i] >= 0.8 * whole.max()]
            peaks = " ".join("%+d:%.3f" % (lags[i], whole[i]) for i in sorted(pk, key=lambda i: -whole[i])[:5])
            sos = signal.butter(4, 1000, "high", fs=z.rate, output="sos")
            hl, hr = signal.sosfiltfilt(sos, l), signal.sosfiltfilt(sos, r)
            a = rise(l, r, z.rate, m, 0.060)
            b = rise(hl, hr, z.rate, m, 0.100)
            c = rise(l, r, z.rate, m, 0.200)
            print("  %s root %3d vel %3d-%3d  rise60 %+4d (%.1f)  hf100 %+4d (%.1f)  rise200 %+4d (%.1f)  whole %s" % (
                z.file, z.root, z.lovel, z.hivel, *a, *b, *c, peaks))


if __name__ == "__main__":
    main()
