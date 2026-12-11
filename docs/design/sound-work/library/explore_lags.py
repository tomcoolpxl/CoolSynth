"""Exploration: for each stereo recording of the given styles, the lag each candidate finder gives and the whole
recording's correlation and mono loss after that shift.
  plain-whole   argmax of the whole recording's cross-correlation within 3 ms
  plain-attack  the same over 40 ms from 2 ms before the onset
  phat-attack   GCC-PHAT (whitened cross-spectrum) over that attack window
  phat-whole    GCC-PHAT over the whole recording
usage: python -I explore_lags.py STYLE-SUBSTRING..."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int, corr, mono_loss, shifted  # noqa: E402


def xc(l, r, maxlag, phat=False):
    n = len(l)
    nfft = 1 << int(np.ceil(np.log2(2 * n)))
    F = np.fft.rfft(r, nfft) * np.conj(np.fft.rfft(l, nfft))
    if phat:
        F = F / np.maximum(np.abs(F), 1e-12 * np.abs(F).max())
    cc = np.fft.irfft(F, nfft)
    lags = np.arange(-maxlag, maxlag + 1)
    return lags, np.concatenate([cc[-maxlag:], cc[:maxlag + 1]])


def onset(l, r, rate):
    env = np.abs(l) + np.abs(r)
    i = int(np.argmax(env > 0.03 * env.max()))
    return max(0, i - int(0.002 * rate))


def main():
    subs = sys.argv[1:]
    for style in all_styles():
        if subs and not any(s in style for s in subs):
            continue
        print("==", style)
        for z in manifest(style):
            if z.channels != 2:
                continue
            x, fs, bits = decode_int(os.path.join(LIB, style, z.file))
            l, r = x[:, 0] / fs, x[:, 1] / fs
            rate = z.rate
            maxlag = int(round(0.003 * rate))
            a = onset(l, r, rate)
            w = slice(a, a + int(0.040 * rate))
            f0 = 440 * 2 ** ((z.root + z.cents / 100 - 69) / 12)
            period = rate / f0
            res = {}
            for name, (ll, rr, ph) in {"plain-whole": (l, r, False), "plain-attack": (l[w], r[w], False),
                                       "phat-attack": (l[w], r[w], True), "phat-whole": (l, r, True)}.items():
                lags, v = xc(ll, rr, maxlag, ph)
                d = int(lags[int(np.argmax(v))])
                y = shifted(x, d) / fs
                res[name] = (d, corr(y[:, 0], y[:, 1]), mono_loss(y[:, 0], y[:, 1]))
            print("  %s root %3d vel %3d-%3d period %6.1f  as-is corr %+.2f loss %4.1f | %s" % (
                z.file, z.root, z.lovel, z.hivel, period, corr(l, r), mono_loss(l, r),
                "  ".join("%s %+4d %+.2f %4.1f" % (k, *v) for k, v in res.items())))


main()
