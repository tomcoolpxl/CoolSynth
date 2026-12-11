"""Exploration 3: band consensus. The whole recording's normalised cross-correlation computed per octave band
(63 Hz to 8 kHz, masks on the cross-spectrum), each band normalised by its own energy, averaged over the bands within
30 dB of the strongest: a held tone's partials each repeat at their own period, so only the true delay lines up in all.
Prints the band consensus's best lag, the whole-band peaks, and the whole-band correlation at the consensus lag.
usage: python -E -P explore_bands.py STYLE-SUBSTRING..."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int  # noqa: E402

CENTRES = [63, 125, 250, 500, 1000, 2000, 4000, 8000]


def curves(l, r, rate, maxlag):
    n = len(l)
    nfft = 1 << int(np.ceil(np.log2(2 * n)))
    Fl, Fr = np.fft.rfft(l, nfft), np.fft.rfft(r, nfft)
    X = Fr * np.conj(Fl)
    f = np.fft.rfftfreq(nfft, 1.0 / rate)
    lagsel = np.concatenate([np.arange(nfft - maxlag, nfft), np.arange(0, maxlag + 1)])
    whole = np.fft.irfft(X, nfft)[lagsel] / np.sqrt(np.sum(l * l) * np.sum(r * r))
    bands, energies = [], []
    for c in CENTRES:
        m = (f >= c / np.sqrt(2)) & (f < c * np.sqrt(2))
        el = np.sum(np.abs(Fl[m]) ** 2)
        er = np.sum(np.abs(Fr[m]) ** 2)
        cc = np.fft.irfft(np.where(m, X, 0), nfft)[lagsel]
        bands.append(cc / np.sqrt(max(el * er, 1e-300)) * nfft / 2)  # Parseval: one-sided bins
        energies.append(el + er)
    energies = np.array(energies)
    keep = energies >= energies.max() * 1e-3
    cons = np.mean(np.array(bands)[keep], axis=0)
    return np.arange(-maxlag, maxlag + 1), whole, cons, keep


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
            kb = int(np.argmax(cons))
            pk = [i for i in range(1, len(whole) - 1) if whole[i] >= whole[i - 1] and whole[i] >= whole[i + 1] and whole[i] >= 0.8 * whole.max()]
            peaks = " ".join("%+d:%.2f" % (lags[i], whole[i]) for i in sorted(pk, key=lambda i: -whole[i])[:4])
            print("  %s root %3d vel %3d-%3d bands %d  consensus %+4d (%.2f; whole there %.2f)  whole peaks %s" % (
                z.file, z.root, z.lovel, z.hivel, int(keep.sum()), lags[kb], cons[kb], whole[kb], peaks))


if __name__ == "__main__":
    main()
