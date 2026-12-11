"""Exploration 6: three ways to pick the shift, compared on the whole recording's correlation and mono loss.
  R1  the whole recording's best lag within 3 ms
  R2  among the whole recording's peaks within 0.02 of the best, the smallest shift
  R3  among those, the one nearest the attack's timing (envelope rise, 200 ms window)
A rule's shift is applied only when it raises the correlation by at least 0.1 (shown as * when it would).
usage: python -E -P compare_rules.py STYLE-SUBSTRING..."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int, corr, mono_loss, shifted  # noqa: E402
from explore_bands import curves  # noqa: E402
from explore_onset2 import rise  # noqa: E402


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
            pk = [i for i in range(len(whole)) if (i == 0 or whole[i] >= whole[i - 1]) and (i == len(whole) - 1 or whole[i] >= whole[i + 1])]
            best = max(pk, key=lambda i: whole[i])
            tied = [i for i in pk if whole[i] >= whole[best] - 0.02]
            a = rise(l, r, z.rate, m, 0.200)[0]
            r1 = int(lags[best])
            r2 = int(lags[min(tied, key=lambda i: abs(lags[i]))])
            r3 = int(lags[min(tied, key=lambda i: abs(lags[i] - a))])
            c0, m0 = corr(l, r), mono_loss(l, r)
            out = []
            for d in (r1, r2, r3):
                y = shifted(x, d) / fs
                c, ml = corr(y[:, 0], y[:, 1]), mono_loss(y[:, 0], y[:, 1])
                out.append("%+4d %+.2f %4.1f%s" % (d, c, ml, "*" if c >= c0 + 0.1 else " "))
            print("  %s root %3d vel %3d-%3d  as-is %+.2f %4.1f  attack %+4d | R1 %s | R2 %s | R3 %s" % (
                z.file, z.root, z.lovel, z.hivel, c0, m0, a, *out))


if __name__ == "__main__":
    main()
