"""Applies align_rule.py to styles of the installed library (read only) and measures every stereo recording before and
after: lag, correlation, mono loss, the frames the moved channel drops at its start, the last 10 ms, and for a looped
zone the loop seam per channel as the engine plays it (SampleGenerator.h renderZone: an equal-power crossfade over
the loop fade's frames before the loop end, from the material before the loop start).

usage: python -E -P measure_align.py five   > align_results.txt
       python -E -P measure_align.py others > align_others.txt
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, FIVE, all_styles, manifest, decode_int, corr, mono_loss, shifted  # noqa: E402
from align_rule import xcorr_curve, best_lag, style_reference, candidates, choose  # noqa: E402

GAIN_DB = 0.5


def db(v):
    return 20 * np.log10(max(abs(v), 1e-12))


def frac_shift_loss(x, fs, d, c, lags):
    """The mono loss after a fractional shift at the parabola through c's peak at d (FFT delay of the lagging
    channel, for comparison only)."""
    i = int(np.where(lags == d)[0][0])
    if 0 < i < len(c) - 1:
        a, b, e = c[i - 1], c[i], c[i + 1]
        den = a - 2 * b + e
        delta = 0.5 * (a - e) / den if den != 0 else 0.0
    else:
        delta = 0.0
    t = d + delta
    l, r = x[:, 0] / fs, x[:, 1] / fs
    n = len(l)
    nfft = 1 << int(np.ceil(np.log2(n + 512)))
    f = np.fft.rfftfreq(nfft)
    if t > 0:
        r = np.fft.irfft(np.fft.rfft(r, nfft) * np.exp(2j * np.pi * f * t), nfft)[:n]
    elif t < 0:
        l = np.fft.irfft(np.fft.rfft(l, nfft) * np.exp(2j * np.pi * f * -t), nfft)[:n]
    return t, mono_loss(l, r), corr(l, r)


def seam(ch, S, E, F):
    """One channel's loop seam as the engine plays it at the root (step 1): the jump from the last output before the
    wrap to the first after it, against the channel's typical frame-to-frame change there; the crossfade's two windows'
    correlation; the level through the crossfade against the windows' mean (dB)."""
    x = ch.astype(np.float64)
    L = E - S
    if F > 0:
        th = (F - 1) / F * np.pi / 2
        before = x[E - 1] * np.cos(th) + x[E - 1 - L] * np.sin(th)
    else:
        before = x[E - 1]
    after = x[S]
    # the step the wrap adds beyond the recording's own step from S-1 to S (what plays without a loop)
    jump = abs((after - before) - (x[S] - x[S - 1]))
    around = np.diff(x[max(0, S - 512):S + 512])
    typical = np.sqrt(np.mean(around ** 2)) if len(around) else 1.0
    if F > 0:
        a, b = x[E - F:E], x[S - F:S]
        k = np.arange(F)
        g = (k / F) * np.pi / 2
        out = a * np.cos(g) + b * np.sin(g)
        wc = corr(a, b)
        lvl = 10 * np.log10(max(np.mean(out ** 2), 1e-30) / max(0.5 * (np.mean(a ** 2) + np.mean(b ** 2)), 1e-30))
    else:
        wc, lvl = float("nan"), 0.0
    return jump / max(typical, 1e-12), wc, lvl


def run(styles, label):
    allrows = []
    print("# %s: per recording. lag d > 0: the right channel lags and moves earlier; d < 0: the left does." % label)
    print("# corr and mono loss (dB lost summed to mono) before -> after; 'moves' when the loss falls by %.1f dB or more." % GAIN_DB)
    print("# head: the peak of the frames the moved channel drops at its start (dBFS). tail: the moved channel's last 10 ms peak before -> after.")
    print("# seam (looped zones, per channel L/R, before -> after): the step the wrap adds beyond the recording's own step there, over the typical")
    print("#   frame-to-frame step around the loop start; the crossfade's two windows' correlation; the level through the crossfade against the windows' mean, dB.")
    print("# frac: the parabola's fractional peak and the mono loss a fractional shift there would give.")
    for style in styles:
        zones = [z for z in manifest(style) if z.channels == 2]
        if not zones:
            continue
        data = []
        for z in zones:
            x, fs, bits = decode_int(os.path.join(LIB, style, z.file))
            m = int(round(0.003 * z.rate))
            lags, c = xcorr_curve(x[:, 0] / fs, x[:, 1] / fs, m)
            data.append((z, x, fs, bits, lags, c))
        rate = zones[0].rate
        ref, one_place = style_reference([best_lag(d[4], d[5]) for d in data], rate)
        print("\n== %s  (%d stereo recordings; reference lag %+d%s)" % (style, len(data), ref,
                                                                      ", one place" if one_place else ", none: smallest shift"))
        for z, x, fs, bits, lags, c in data:
            l, r = x[:, 0] / fs, x[:, 1] / fs
            cands = candidates(lags, c)
            d = choose(cands, ref)
            y = shifted(x, d)
            yl, yr = y[:, 0] / fs, y[:, 1] / fs
            c0, m0 = corr(l, r), mono_loss(l, r)
            c1, m1 = corr(yl, yr), mono_loss(yl, yr)
            moves = d != 0 and m0 - m1 >= GAIN_DB
            if not moves:
                y, yl, yr, c1, m1 = x, l, r, c0, m0
            ch = 1 if d > 0 else 0
            head = db(np.max(np.abs(x[:abs(d), ch])) / fs) if moves else float("nan")
            n10 = int(round(0.010 * z.rate))
            tail0 = db(np.max(np.abs(x[-n10:, ch])) / fs)
            tail1 = db(np.max(np.abs(y[-n10:, ch])) / fs)
            t, mf, cf = frac_shift_loss(x, fs, d, c, lags) if moves else (0.0, m0, c0)
            row = dict(style=style, file=z.file, root=z.root, vel="%d-%d" % (z.lovel, z.hivel), d=d, ms=1000.0 * d / z.rate,
                       best=best_lag(lags, c), cands=cands, c0=c0, c1=c1, m0=m0, m1=m1, moves=moves, mf=mf, t=t,
                       looped=z.loop_end > 0, rate=z.rate)
            line = "  %s root %3d vel %-7s best %+4d cands [%s] -> %+4d (%+.2f ms)  corr %+.2f -> %+.2f  loss %4.1f -> %4.1f dB  %s" % (
                z.file, z.root, row["vel"], row["best"], " ".join("%+d" % v for v in cands), d, row["ms"], c0, c1, m0, m1,
                ("moves %s" % ("right" if d > 0 else "left")) if moves else "stays")
            if moves:
                line += "  head %.0f dBFS  frac %+.2f loss %.2f" % (head, t, mf)
                line += "  tail %.1f -> %.1f dBFS" % (tail0, tail1)
                if z.loop_end > 0:
                    if z.loop_end + abs(d) > z.frames:
                        line += "  LOOP END WITHIN THE ZERO FILL"
                    sb = [seam(x[:, k], z.loop_start, z.loop_end, z.loop_fade) for k in (0, 1)]
                    sa = [seam(y[:, k], z.loop_start, z.loop_end, z.loop_fade) for k in (0, 1)]
                    row["seam"] = (sb, sa)
                    line += "\n      seam L %.2f/%.3f/%+.2f -> %.2f/%.3f/%+.2f   R %.2f/%.3f/%+.2f -> %.2f/%.3f/%+.2f" % (
                        *sb[0], *sa[0], *sb[1], *sa[1])
            print(line)
            allrows.append(row)
    return allrows


def summary(rows, groups):
    print("\n# Summary per style: recordings, moved, lag range of the moved (ms), mono loss median and worst before -> after, correlation median before -> after")
    for name, styles in groups:
        for style in styles:
            rs = [r for r in rows if r["style"] == style]
            if not rs:
                continue
            mv = [r for r in rs if r["moves"]]
            m0 = np.array([r["m0"] for r in rs]); m1 = np.array([r["m1"] for r in rs])
            c0 = np.array([r["c0"] for r in rs]); c1 = np.array([r["c1"] for r in rs])
            w0 = max(rs, key=lambda r: r["m0"]); w1 = max(rs, key=lambda r: r["m1"])
            rng = ("%+.2f to %+.2f ms" % (min(r["ms"] for r in mv), max(r["ms"] for r in mv))) if mv else "-"
            print("%-14s %-36s n=%2d moved %2d (%s)  loss med %.1f -> %.1f, worst %.1f (root %d) -> %.1f (root %d)  corr med %+.2f -> %+.2f" % (
                name, style, len(rs), len(mv), rng, np.median(m0), np.median(m1), w0["m0"], w0["root"], w1["m1"], w1["root"],
                np.median(c0), np.median(c1)))


def main():
    if sys.argv[1] == "five":
        groups = list(FIVE.items())
        styles = [s for _, ss in groups for s in ss]
        rows = run(styles, "The five instruments")
        summary(rows, groups)
        fr = [r for r in rows if r["moves"]]
        sr = [r for r in fr if "seam" in r]
        if sr:
            ex0 = [s[0] for r in sr for s in r["seam"][0]]
            ex1 = [s[0] for r in sr for s in r["seam"][1]]
            dc = [abs(a[1] - b[1]) for r in sr for a, b in zip(*r["seam"]) if a[1] == a[1]]
            dl = [abs(a[2] - b[2]) for r in sr for a, b in zip(*r["seam"])]
            print("\n# Loop seams of the %d moved looped zones (both channels): added step at the wrap, worst %.4f before, %.4f after (of the typical frame step);"
                  " crossfade windows' correlation changes by at most %.3f, the level through the crossfade by at most %.2f dB" % (
                      len(sr), max(ex0), max(ex1), max(dc), max(dl)))
        if fr:
            gain = [r["m1"] - r["mf"] for r in fr]
            print("\n# Integer against fractional shift over the %d moved: the fractional one would lower the mono loss by a further median %.3f dB, at most %.3f dB" % (
                len(fr), np.median(gain), max(gain)))
    else:
        five = {s for ss in FIVE.values() for s in ss}
        styles = [s for s in all_styles() if s not in five]
        rows = run(styles, "Every other style")
        summary(rows, [(s.split("/")[1], [s]) for s in styles])


main()
