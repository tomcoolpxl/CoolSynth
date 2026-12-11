"""Exploration 2: what the attack's high band says about the delay, against the whole recording's peaks.
For each stereo recording: the whole recording's cross-correlation peaks within 3 ms (local maxima at 80 % of the
best or more, normalised), the high band's (above F Hz, 4th-order Butterworth, zero phase) best lag over the attack
window (2 ms before the onset to 20 ms after), with its normalised peak, and GCC-PHAT of the pre-onset noise.
usage: python -E -P explore_hf.py STYLE-SUBSTRING..."""
import os
import sys

import numpy as np
from scipy import signal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int  # noqa: E402
from explore_lags import xc, onset  # noqa: E402

HP = 2000.0


def ncc(l, r, maxlag, phat=False):
    lags, v = xc(l, r, maxlag, phat)
    if not phat:
        v = v / np.sqrt(max(np.dot(l, l) * np.dot(r, r), 1e-30))
    return lags, v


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
            rate = z.rate
            m = int(round(0.003 * rate))
            lags, v = ncc(l, r, m)
            pk = [i for i in range(1, len(v) - 1) if v[i] >= v[i - 1] and v[i] >= v[i + 1] and v[i] >= 0.8 * v.max()]
            peaks = " ".join("%+d:%.2f" % (lags[i], v[i]) for i in sorted(pk, key=lambda i: -v[i])[:4])
            a = onset(l, r, rate)
            sos = signal.butter(4, HP, "high", fs=rate, output="sos")
            seg = slice(a, a + int(0.022 * rate))
            hl = signal.sosfiltfilt(sos, l)[seg]
            hr = signal.sosfiltfilt(sos, r)[seg]
            lg, hv = ncc(hl, hr, m)
            k = int(np.argmax(hv))
            hf = "%+d:%.2f" % (lg[k], hv[k])
            # the pre-onset noise
            pre = slice(0, max(0, a - int(0.001 * rate)))
            if pre.stop - pre.start > 256:
                lg2, pv = ncc(l[pre], r[pre], m, True)
                noise = "%+d (%.2f)" % (lg2[int(np.argmax(pv))], np.max(pv) / max(np.mean(np.abs(pv)), 1e-30))
                nc = "%.2f" % (np.dot(l[pre], r[pre]) / np.sqrt(max(np.dot(l[pre], l[pre]) * np.dot(r[pre], r[pre]), 1e-30)))
            else:
                noise, nc = "-", "-"
            print("  %s root %3d vel %3d-%3d onset %5d  whole peaks %-40s HF-attack %-10s pre-onset %5d frames: corr %s phat %s" % (
                z.file, z.root, z.lovel, z.hivel, a, peaks, hf, pre.stop, nc, noise))


if __name__ == "__main__":
    main()
