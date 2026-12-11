"""Survey of the zones that end loud: every zone of every style (the library is only read), the peak of its last
10 ms (both channels, the file's own numbers, no manifest gain), split one-shot (no loop) and looped. For each
one-shot that ends above -60 dBFS: its length, its peak, its decay rate over its last 0.5 s (a line fitted to the
50 ms RMS in dB), and how far back from the end its 50 ms RMS stays within 20 / 30 dB of its end level.
usage: python -E -P zone_survey.py > zone_survey.txt"""
import os
import subprocess
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import LIB, all_styles, manifest  # noqa: E402


def decode_f(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "f32le", "-acodec", "pcm_f32le", "-"],
                         capture_output=True, check=True).stdout
    return np.frombuffer(raw, dtype="<f4").astype(np.float64)


def db(v):
    return 20 * np.log10(max(v, 1e-12))


def main():
    one, looped, loud_one, loud_looped = 0, 0, [], []
    for style in all_styles():
        for z in manifest(style):
            x = decode_f(os.path.join(LIB, style, z.file)).reshape(-1, z.channels)
            n10 = int(round(0.010 * z.rate))
            end = db(np.max(np.abs(x[-n10:])))
            if z.loop_end > 0:
                looped += 1
                if end > -60:
                    loud_looped.append((end, style, z.file))
                continue
            one += 1
            if end <= -60:
                continue
            frames = len(x)
            peak = db(np.max(np.abs(x)))
            m = np.max(np.abs(x), axis=1)
            w = int(0.050 * z.rate)
            k = frames // w
            rms = np.sqrt(np.mean((x[:k * w] ** 2).reshape(k, -1), axis=1))
            rdb = 20 * np.log10(np.maximum(rms, 1e-12))
            t = (np.arange(k) + 0.5) * w / z.rate
            last = t >= t[-1] - 0.5
            slope = np.polyfit(t[last], rdb[last], 1)[0] if last.sum() >= 3 else float("nan")
            ref = rdb[-1]
            back20 = (frames / z.rate) - t[np.where(rdb > ref + 20)[0][-1]] if np.any(rdb > ref + 20) else frames / z.rate
            back30 = (frames / z.rate) - t[np.where(rdb > ref + 30)[0][-1]] if np.any(rdb > ref + 30) else frames / z.rate
            loud_one.append(dict(end=end, style=style, file=z.file, root=z.root, vel="%d-%d" % (z.lovel, z.hivel),
                                 secs=frames / z.rate, peak=peak, slope=slope, back20=back20, back30=back30))
    print("one-shot zones: %d, their last 10 ms over -60 dBFS: %d" % (one, len(loud_one)))
    print("# end dBFS | style file root vel | length s | peak dBFS | decay over the last 0.5 s dB/s | s back to 20 dB above the end | to 30 dB above")
    for r in sorted(loud_one, key=lambda r: -r["end"]):
        print("  %6.1f  %-36s %s root %3d vel %-7s  %6.2f s  peak %6.1f  decay %+6.1f dB/s  +20 dB at %5.2f s  +30 dB at %5.2f s before the end" % (
            r["end"], r["style"], r["file"], r["root"], r["vel"], r["secs"], r["peak"], r["slope"], r["back20"], r["back30"]))
    by = {}
    for r in loud_one:
        by[r["style"]] = by.get(r["style"], 0) + 1
    print("by style: " + ", ".join("%s %d" % kv for kv in sorted(by.items(), key=lambda kv: -kv[1])))
    print("looped zones (to their end only with Loop off): %d, over -60 dBFS: %d" % (looped, len(loud_looped)))
    for e, s, f in sorted(loud_looped, reverse=True):
        print("  %6.1f dBFS  %s %s" % (e, s, f))


main()
