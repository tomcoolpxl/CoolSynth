"""The one-shot end fade, measured (the library is only read; nothing is written there).

The rule (to be ported):
  A zone with no loop (loop end 0 in the manifest, or a loop the reader drops) gets an end fade when its last 10 ms
  peak above -60 dBFS as played: the largest |sample| of either channel over the last round(0.010 * rate) frames,
  over the format's full scale, times the zone's level (style gain x trim x the row's gain dB: PackedRecording.level).
  The fade covers the last N = min(round(0.5 * rate), floor(frames / 4)) frames: frame k of those N (k = 0 .. N-1,
  counted from the fade's first frame) is multiplied by 10^(-3 (k + 1) / N), the same factor on both channels, and
  rounded to the nearest integer (halves away from zero): a fall straight in dB, 60 dB over the fade (an exponential
  fade, as a sound decays), so the last frame is 60 dB down. Nothing else changes.

Also measured: the brief's test on the file's own numbers (no level), and other fade lengths.
usage: python -E -P zone_fade.py > zone_fade.txt"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int  # noqa: E402

FADE_S = 0.5
LENGTHS = [0.1, 0.25, 0.5, 1.0, 2.0]


def style_gain_db(style):
    g, trim = 1.0, 0.0
    for line in open(os.path.join(LIB, style, "manifest.txt"), encoding="utf-8"):
        p = [c.strip() for c in line.split("|")]
        if len(p) == 2 and p[0] == "gain":
            g *= float(p[1])
        elif len(p) == 2 and p[0] == "trim":
            trim += float(p[1])
    return 20 * np.log10(g) + trim


def db(v):
    return 20 * np.log10(max(v, 1e-12))


def fade_gain(n):
    k = np.arange(n)
    return 10.0 ** (-3.0 * (k + 1) / n)


def apply(x, n):
    y = x.astype(np.float64).copy()
    y[-n:] *= fade_gain(n)[:, None]
    return np.where(y >= 0, np.floor(y + 0.5), -np.floor(-y + 0.5)).astype(np.int64)


def rms50(x, rate):
    w = max(1, int(0.050 * rate))
    e = np.convolve(np.sum(x.astype(np.float64) ** 2, axis=1) / x.shape[1], np.ones(w) / w, mode="same")
    return 10 * np.log10(np.maximum(e, 1e-30))


def main():
    rows = []
    one_shots = 0
    for style in all_styles():
        sg = style_gain_db(style)
        for z in manifest(style):
            if z.loop_end > 0 and not (z.loop_end - z.loop_start < 64 or z.loop_fade > z.loop_start):
                continue
            one_shots += 1
            x, fs, bits = decode_int(os.path.join(LIB, style, z.file))
            n10 = int(round(0.010 * z.rate))
            end = db(np.max(np.abs(x[-n10:])) / fs)
            level = sg + z.gain_db
            if end <= -60 and end + level <= -60:
                continue
            frames = len(x)
            e = rms50(x, z.rate) - 20 * np.log10(fs)
            top = e.max()
            res = {}
            for s in LENGTHS:
                n = min(int(round(s * z.rate)), frames // 4)
                y = apply(x, n)
                after = db(np.max(np.abs(y[-n10:])) / fs)
                start = frames - n
                res[s] = (n, after, start / z.rate, start / frames, top - e[start], n / z.rate)
            rows.append(dict(style=style, file=z.file, root=z.root, vel="%d-%d" % (z.lovel, z.hivel), secs=frames / z.rate,
                             end=end, level=level, res=res, file_loud=end > -60, played_loud=end + level > -60))
    sel = [r for r in rows if r["played_loud"]]
    fsel = [r for r in rows if r["file_loud"]]
    print("# One-shot zones: %d. Last 10 ms above -60 dBFS on the file's own numbers: %d; as played (times the zone's level): %d;"
          " both: %d; file only: %d" % (one_shots, len(fsel), len(sel), sum(1 for r in rows if r["file_loud"] and r["played_loud"]),
                                        sum(1 for r in rows if r["file_loud"] and not r["played_loud"])))
    print("# The fade: exponential (straight in dB), 60 dB over %.2f s, at most a quarter of the zone, both channels." % FADE_S)
    print("# Per zone (the as-played test): end as played before -> after (dBFS) [file numbers before -> after] | the fade's start s, fraction of the zone, length"
          " | the recording there, dB under its loudest 50 ms (both channels' mean power)")
    for r in sorted(sel, key=lambda r: -(r["end"] + r["level"])):
        n, after, t, frac, below, secs = r["res"][FADE_S]
        print("  %-38s %s root %3d vel %-7s %6.2f s  played %6.1f -> %6.1f dBFS  [file %6.1f -> %6.1f]%s  fade from %6.2f s (%.3f of the zone, %.2f s)  %5.1f dB under its loudest 50 ms" % (
            r["style"], r["file"], r["root"], r["vel"], r["secs"], r["end"] + r["level"], after + r["level"], r["end"], after,
            "  (file test too)" if r["file_loud"] else "                ", t, frac, secs, below))
    for name, group in (("as-played test", sel), ("file-number test", fsel)):
        print("\n# Worst cases, %s (%d zones), per fade length: the loudest end after (as played), the earliest start (s, and fraction),"
              " the least depth under the loudest 50 ms where the fade begins, zones held to a quarter of their length" % (name, len(group)))
        for s in LENGTHS:
            after = max(r["res"][s][1] + r["level"] for r in group)
            early = min(group, key=lambda r: r["res"][s][2])
            early_frac = min(group, key=lambda r: r["res"][s][3])
            shallow = min(group, key=lambda r: r["res"][s][4])
            capped = sum(1 for r in group if r["res"][s][5] < s - 0.001)
            print("  %.2f s: end at most %.1f dBFS; begins earliest at %.2f s (%s %s), earliest at %.3f of a zone (%s %s); least depth %.1f dB (%s %s, at %.3f of it); %d capped" % (
                s, after, early["res"][s][2], early["style"], early["file"], early_frac["res"][s][3], early_frac["style"], early_frac["file"],
                shallow["res"][s][4], shallow["style"], shallow["file"], shallow["res"][s][3], capped))
    by = {}
    for r in sel:
        by[r["style"]] = by.get(r["style"], 0) + 1
    print("\n# As-played test, by style: " + ", ".join("%s %d" % kv for kv in sorted(by.items(), key=lambda kv: -kv[1])))
    by = {}
    for r in fsel:
        by[r["style"]] = by.get(r["style"], 0) + 1
    print("# File-number test, by style: " + ", ".join("%s %d" % kv for kv in sorted(by.items(), key=lambda kv: -kv[1])))


if __name__ == "__main__":
    main()
