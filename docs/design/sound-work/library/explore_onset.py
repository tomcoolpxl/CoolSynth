"""Exploration 4: the attack's timing between the channels, which a held tone's period cannot imitate.
  threshold onset  each channel's first frame at 10 % of its own peak (rectified, 0.25 ms moving max); right minus left
  envelope rise    cross-correlation within 3 ms of the two channels' envelope rises (1 ms smoothed |x|, its positive
                   difference) over 60 ms from 5 ms before the onset
usage: python -E -P explore_onset.py STYLE-SUBSTRING..."""
import os
import sys

import numpy as np
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int  # noqa: E402
from explore_bands import curves  # noqa: E402


def env(x, rate):
    return ndimage.uniform_filter1d(np.abs(x), max(1, int(0.001 * rate)))


def first_over(x, frac, rate):
    e = ndimage.maximum_filter1d(np.abs(x), max(1, int(0.00025 * rate)))
    return int(np.argmax(e >= frac * e.max()))


def rise_lag(l, r, rate, maxlag):
    el, er = env(l, rate), env(r, rate)
    a = min(first_over(l, 0.03, rate), first_over(r, 0.03, rate))
    s = slice(max(0, a - int(0.005 * rate)), a + int(0.060 * rate))
    dl = np.maximum(np.diff(el[s]), 0)
    dr = np.maximum(np.diff(er[s]), 0)
    best, arg = -1, 0
    for d in range(-maxlag, maxlag + 1):
        if d >= 0:
            v = np.dot(dl[:len(dl) - d], dr[d:])
        else:
            v = np.dot(dl[-d:], dr[:len(dr) + d])
        if v > best:
            best, arg = v, d
    return arg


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
            peaks = " ".join("%+d:%.3f" % (lags[i], whole[i]) for i in sorted(pk, key=lambda i: -whole[i])[:4])
            th = first_over(r, 0.1, z.rate) - first_over(l, 0.1, z.rate)
            rl = rise_lag(l, r, z.rate, m)
            print("  %s root %3d vel %3d-%3d  threshold onset %+5d  envelope rise %+4d  whole peaks %s" % (
                z.file, z.root, z.lovel, z.hivel, th, rl, peaks))


if __name__ == "__main__":
    main()
