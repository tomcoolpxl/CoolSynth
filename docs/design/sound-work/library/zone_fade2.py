"""The one-shot end fade with the tail guard, measured (the library is only read; nothing is written there).

The rule (to be ported):
  Which zones: a zone with no loop (loop end 0 in the manifest, or a loop the reader drops) whose last 10 ms peak
  above -60 dBFS as played: the largest |sample| of either channel over its last round(0.010 * rate) frames, over the
  format's full scale, times the zone's level (style gain x trim x the row's gain dB: PackedRecording.level).
  Where it starts: P(i) = the mean square of both channels over the 50 ms from frame i (W = round(0.050 * rate)
  frames); E = P(frames - W), the last 50 ms. The fade's length N is the least of round(0.5 * rate), floor(frames / 4)
  and frames - (j + W), where j is the last frame with P(j) > E * 10^(GUARD/10) (none: no limit); when N comes out
  under round(0.010 * rate) the zone is left to the engine's own 10 ms fade.
  The fade: frame k of the last N (k = 0 .. N-1) times 10^(-3 (k + 1) / N), both channels, rounded to the nearest
  integer (halves away from zero): straight in dB, 60 dB over the fade.

usage: python -E -P zone_fade2.py GUARD_DB > zone_fade_guard.txt"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest, decode_int  # noqa: E402
from zone_fade import style_gain_db, db, apply  # noqa: E402

GUARD = float(sys.argv[1]) if len(sys.argv) > 1 else 12.0
FADE_S = 0.5


def main():
    rows, one_shots = [], 0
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
            if end + level <= -60:
                continue
            frames = len(x)
            W = int(round(0.050 * z.rate))
            p = np.sum((x.astype(np.float64) / fs) ** 2, axis=1) / x.shape[1]
            c = np.concatenate([[0.0], np.cumsum(p)])
            P = (c[W:] - c[:-W]) / W          # P[i]: frames i .. i + W - 1
            E = P[frames - W]
            over = np.where(P > E * 10 ** (GUARD / 10))[0]
            limit = frames - (int(over[-1]) + W) if len(over) else frames
            n = min(int(round(FADE_S * z.rate)), frames // 4, limit)
            top = 10 * np.log10(max(P.max(), 1e-30))
            if n < n10:
                rows.append(dict(style=style, file=z.file, root=z.root, secs=frames / z.rate, end=end, level=level, n=n,
                                 skipped=True, file_loud=end > -60))
                continue
            y = apply(x, n)
            after = db(np.max(np.abs(y[-n10:])) / fs)
            start = frames - n
            depth = top - 10 * np.log10(max(P[min(start, frames - W)], 1e-30))
            rows.append(dict(style=style, file=z.file, root=z.root, vel="%d-%d" % (z.lovel, z.hivel), secs=frames / z.rate,
                             end=end, level=level, n=n, after=after, start=start / z.rate, frac=start / frames, depth=depth,
                             why="0.5 s" if n == int(round(FADE_S * z.rate)) else ("quarter" if n == frames // 4 else "guard"),
                             skipped=False, file_loud=end > -60))
    faded = [r for r in rows if not r["skipped"]]
    skipped = [r for r in rows if r["skipped"]]
    print("# One-shot zones %d; as played above -60 dBFS at the end: %d; faded %d, left to the engine's 10 ms (the guard leaves under 10 ms) %d. Guard %.0f dB." % (
        one_shots, len(rows), len(faded), len(skipped), GUARD))
    print("# Per zone: end as played before -> after dBFS [file numbers] | fade start s, fraction of the zone, length s, what set it | the recording there, dB under its loudest 50 ms")
    for r in sorted(faded, key=lambda r: -(r["end"] + r["level"])):
        print("  %-38s %s root %3d vel %-7s %6.2f s  played %6.1f -> %6.1f dBFS  [file %6.1f -> %6.1f]%s  fade from %6.2f s (%.3f, %.3f s, %s)  %5.1f dB under its loudest" % (
            r["style"], r["file"], r["root"], r["vel"], r["secs"], r["end"] + r["level"], max(r["after"] + r["level"], -150), r["end"], max(r["after"], -150),
            " (file test too)" if r["file_loud"] else "                ", r["start"], r["frac"], r["n"] / (r["n"] / (r["secs"] - r["start"])), r["why"], r["depth"]))
    print("\n# Left to the engine (the recording already falls more than %.0f dB in its last 10 ms + 50 ms):" % GUARD)
    for r in skipped:
        print("  %-38s %s root %3d %6.2f s  played end %6.1f dBFS [file %6.1f]%s" % (r["style"], r["file"], r["root"], r["secs"], r["end"] + r["level"], r["end"],
                                                                         " (file test too)" if r["file_loud"] else ""))
    print("\n# Worst cases over the faded: end after at most %.1f dBFS as played; earliest start %.2f s (%s %s); earliest fraction %.3f (%s %s);"
          " least depth %.1f dB (%s %s); set by 0.5 s %d, by a quarter %d, by the guard %d" % (
              max(r["after"] + r["level"] for r in faded),
              min(r["start"] for r in faded), *[(m["style"], m["file"]) for m in [min(faded, key=lambda r: r["start"])]][0],
              min(r["frac"] for r in faded), *[(m["style"], m["file"]) for m in [min(faded, key=lambda r: r["frac"])]][0],
              min(r["depth"] for r in faded), *[(m["style"], m["file"]) for m in [min(faded, key=lambda r: r["depth"])]][0],
              sum(1 for r in faded if r["why"] == "0.5 s"), sum(1 for r in faded if r["why"] == "quarter"), sum(1 for r in faded if r["why"] == "guard")))
    f90 = [r for r in faded if r["file_loud"]]
    print("# Of the brief's 90 (file numbers): faded %d, left to the engine %d; their earliest fraction %.3f, least depth %.1f dB" % (
        len(f90), sum(1 for r in skipped if r["file_loud"]), min(r["frac"] for r in f90), min(r["depth"] for r in f90)))
    by = {}
    for r in faded:
        by[r["style"]] = by.get(r["style"], 0) + 1
    print("# Faded, by style: " + ", ".join("%s %d" % kv for kv in sorted(by.items(), key=lambda kv: -kv[1])))


main()
