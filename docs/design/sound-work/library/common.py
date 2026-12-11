"""Shared helpers: the installed library (read only), its manifests, and decoding a recording exactly.

The library is only read here: nothing is written under LIB.
"""
import os
import subprocess

import numpy as np

LIB = "C:/ProgramData/CoolSynth/Library"
HERE = os.path.dirname(os.path.abspath(__file__))

# The five instruments D426 lines up, every style each has in the library.
FIVE = {
    "Tuba": ["brass/tuba/sustain"],
    "Marimba": ["mallets-and-bells/marimba/mallets"],
    "Wine Glasses": ["mallets-and-bells/wine-glasses/fast", "mallets-and-bells/wine-glasses/slow"],
    "Recorders": ["winds/recorders/soprano", "winds/recorders/alto", "winds/recorders/tenor", "winds/recorders/bass"],
    "Balafon": ["mallets-and-bells/balafon/hard", "mallets-and-bells/balafon/soft"],
}


def all_styles():
    out = []
    for dirpath, dirs, files in os.walk(LIB):
        dirs.sort()
        if "manifest.txt" in files:
            out.append(os.path.relpath(dirpath, LIB).replace("\\", "/"))
    return out


class Zone:
    __slots__ = ("file", "root", "lokey", "hikey", "lovel", "hivel", "take", "frames", "rate", "channels",
                 "loop_start", "loop_end", "loop_fade", "cents", "gain_db")


def manifest(style):
    zones = []
    for line in open(os.path.join(LIB, style, "manifest.txt"), encoding="utf-8"):
        p = [c.strip() for c in line.split("|")]
        if line.startswith("#") or len(p) < 15 or not p[0].lower().endswith(".flac"):
            continue
        z = Zone()
        z.file = p[0]
        z.root, z.lokey, z.hikey, z.lovel, z.hivel, z.take, z.frames = (int(v) for v in p[1:8])
        z.rate = int(float(p[8]))
        z.channels = int(p[9])
        z.loop_start, z.loop_end, z.loop_fade = int(p[10]), int(p[11]), int(p[12])
        z.cents, z.gain_db = float(p[13]), float(p[14])
        zones.append(z)
    return zones


def probe(path):
    out = subprocess.run(["ffprobe", "-v", "error", "-show_entries",
                          "stream=sample_fmt,bits_per_raw_sample,sample_rate,channels", "-of", "default=nw=1", path],
                         capture_output=True, text=True).stdout
    return dict(l.split("=", 1) for l in out.split())


def decode_int(path):
    """The recording's integers, (frames, channels) int32, at their own depth (16 or 24 bit, right-justified),
    and the full-scale value: exact, so a shift of whole frames is lossless."""
    p = probe(path)
    ch = int(p["channels"])
    bits = int(p.get("bits_per_raw_sample") or 0) or (16 if p["sample_fmt"].startswith("s16") else 24)
    fmt = "s16le" if bits <= 16 else "s32le"
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", fmt, "-acodec", "pcm_" + fmt, "-"],
                         capture_output=True, check=True).stdout
    x = np.frombuffer(raw, dtype="<i2" if bits <= 16 else "<i4").astype(np.int32).reshape(-1, ch)
    if bits > 16:
        x = x >> (32 - bits)  # ffmpeg left-justifies 24-bit into s32
    return x, float(1 << (bits - 1)), bits


def corr(l, r):
    return float(np.dot(l, r) / np.sqrt(max(float(np.dot(l, l)) * float(np.dot(r, r)), 1e-30)))


def mono_loss(l, r):
    """dB lost summing to mono, as the faults paper measures it: the energy of (l + r) / 2 against the channels' mean
    energy; 0 for identical channels, about 3 for unrelated ones. Returned as a positive loss."""
    el, er = float(np.dot(l, l)), float(np.dot(r, r))
    m = 0.5 * (l + r)
    return -10 * np.log10(max(float(np.dot(m, m)), 1e-30) / max(0.5 * (el + er), 1e-30))


def shifted(x, d):
    """d > 0: the right channel lags (r[n + d] matches l[n]); it moves d frames earlier. d < 0: the left one does.
    The moved channel's last |d| frames are zeros; length, other channel, loops and zones unchanged."""
    y = x.copy()
    if d > 0:
        y[:, 1] = np.concatenate([x[d:, 1], np.zeros(d, x.dtype)])
    elif d < 0:
        y[:, 0] = np.concatenate([x[-d:, 0], np.zeros(-d, x.dtype)])
    return y
