"""Exploration 7: the attack cue measured from the onset up to the attack's own peak.
  onset   first frame where either channel's 1 ms mean |x| reaches 3 % (-30 dB) of its own peak
  window  from 5 ms before the onset to 10 ms after the first frame where the two channels' summed 1 ms envelope
          reaches 90 % of its peak, at least 20 ms, at most 300 ms
  cue     the lag within 3 ms at which the two channels' envelope rises (positive first differences) correlate best
usage: python -E -P explore_onset3.py STYLE-SUBSTRING..."""
import os
import sys

import numpy as np
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int  # noqa: E402


def attack_cue(l, r, rate, maxlag):
    w = max(1, int(round(0.001 * rate)))
    el = ndimage.uniform_filter1d(np.abs(l), w)
    er = ndimage.uniform_filter1d(np.abs(r), w)
    a = min(int(np.argmax(el >= 0.03 * el.max())), int(np.argmax(er >= 0.03 * er.max())))
    s = el + er
    p = int(np.argmax(s >= 0.9 * s.max()))
    start = max(0, a - int(0.005 * rate))
    end = min(len(l), max(a + int(0.020 * rate), min(p + int(0.010 * rate), a + int(0.300 * rate))))
    dl = np.maximum(np.diff(el[start:end]), 0)
    dr = np.maximum(np.diff(er[start:end]), 0)
    vals = np.array([np.dot(dl[:len(dl) - d], dr[d:]) if d >= 0 else np.dot(dl[-d:], dr[:len(dr) + d])
                     for d in range(-maxlag, maxlag + 1)])
    k = int(np.argmax(vals))
    return k - maxlag, (end - start) / rate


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
            d, win = attack_cue(l, r, z.rate, m)
            print("  %s root %3d vel %3d-%3d  cue %+4d  window %.0f ms" % (z.file, z.root, z.lovel, z.hivel, d, 1000 * win))


if __name__ == "__main__":
    main()
