"""Prints a recording's 50 ms level (dB, file numbers) every 100 ms, to see where its loudness lies.
usage: python -E -P envelope_peek.py STYLE FILE [STYLE FILE ...]"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, decode_int  # noqa: E402

args = sys.argv[1:]
for style, f in zip(args[0::2], args[1::2]):
    x, fs, bits = decode_int(os.path.join(LIB, style, f))
    rate = 44100 if "48" not in style else 48000
    w = int(0.05 * 44100)
    p = np.sum((x / fs) ** 2, axis=1) / x.shape[1]
    out = []
    for s in range(0, len(x) - w, int(0.1 * 44100)):
        out.append("%.1f:%.0f" % (s / 44100, 10 * np.log10(max(np.mean(p[s:s + w]), 1e-30))))
    print(style, f, len(x) / 44100, "s:", " ".join(out))
