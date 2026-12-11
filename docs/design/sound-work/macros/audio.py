"""Shared helpers for the sound study: WAV reading, frames, spectra, loudness."""
import wave
import numpy as np
from scipy import signal

NOTE = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def read_wav(path):
    with wave.open(path, "rb") as w:
        sr = w.getframerate()
        ch = w.getnchannels()
        width = w.getsampwidth()
        raw = w.readframes(w.getnframes())
    if width == 2:
        x = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    elif width == 4:
        x = np.frombuffer(raw, dtype="<i4").astype(np.float64) / 2147483648.0
    elif width == 3:
        b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3)
        v = (b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16))
        v = np.where(v >= 1 << 23, v - (1 << 24), v)
        x = v / float(1 << 23)
    else:
        raise ValueError("width %d" % width)
    x = x.reshape(-1, ch)
    if ch == 1:
        x = np.repeat(x, 2, axis=1)
    return sr, x


def trim_tail(x, sr, min_len, floor_db=-60.0, pad_s=0.05):
    """Cut a render made longer than asked: keep at least min_len samples, and beyond that up to 50 ms past the last
    sample above floor_db, so a tail that is still sounding is kept until it has decayed."""
    loud = np.nonzero(np.abs(x).max(1) > 10 ** (floor_db / 20))[0]
    end = max(min_len, (loud[-1] + int(pad_s * sr)) if len(loud) else 0)
    return x[:min(len(x), end)]


def fade_end(x, sr, ms=40.0):
    """A raised-cosine fade over the last ms milliseconds, ending on exact zero, so a player never stops on a step."""
    n = min(len(x), int(round(sr * ms / 1000)))
    g = 0.5 * (1.0 + np.cos(np.pi * np.arange(1, n + 1) / n))
    y = x.copy()
    y[-n:] *= g[:, None]
    y[-1] = 0.0
    return y


def write_wav(path, sr, x):
    y = np.clip(x, -1.0, 1.0)
    y = (y * 32767.0).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(y.shape[1])
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes(y.tobytes())


def midi_name(m):
    m = int(round(m))
    return NOTE[m % 12] + str(m // 12 - 1)


def hz_to_midi(f):
    return 69.0 + 12.0 * np.log2(np.maximum(f, 1e-9) / 440.0)


def stft(mono, sr, n=4096, hop=480):
    f, t, z = signal.stft(mono, sr, nperseg=n, noverlap=n - hop, boundary=None, padded=False)
    return f, t, np.abs(z)


def frame_features(x, sr, hop=480, n=4096):
    """Per-frame RMS dB (mid), centroid Hz, side/mid ratio dB, L/R correlation."""
    mid = 0.5 * (x[:, 0] + x[:, 1])
    side = 0.5 * (x[:, 0] - x[:, 1])
    f, t, S = stft(mid, sr, n, hop)
    _, _, Ss = stft(side, sr, n, hop)
    p = S ** 2
    ps = Ss ** 2
    energy = p.sum(axis=0) + 1e-20
    centroid = (p * f[:, None]).sum(axis=0) / energy
    rms_db = 10 * np.log10(energy / (n * n / 4) + 1e-20)
    width_db = 10 * np.log10((ps.sum(axis=0) + 1e-20) / energy)
    # spectral flatness 100 Hz..12 kHz: share of noise
    band = (f > 100) & (f < 12000)
    g = np.exp(np.mean(np.log(p[band] + 1e-20), axis=0))
    flat = g / (np.mean(p[band], axis=0) + 1e-20)
    t = t + n / 2 / sr - n / 2 / sr  # stft times are frame centres already
    return t, rms_db, centroid, width_db, flat, f, S


def k_weight(sr):
    # BS.1770 pre-filter and RLB filter, coefficients designed for sr by the standard's analogue prototypes
    f0 = 1681.974450955533; G = 3.999843853973347; Q = 0.7071752369554196
    K = np.tan(np.pi * f0 / sr); Vh = 10 ** (G / 20); Vb = Vh ** 0.4996667741545416
    a0 = 1 + K / Q + K * K
    b1 = [(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0]
    a1 = [1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0]
    f0 = 38.13547087602444; Q = 0.5003270373238773
    K = np.tan(np.pi * f0 / sr)
    b2 = [1, -2, 1]
    a2 = [1, 2 * (K * K - 1) / (1 + K / Q + K * K), (1 - K / Q + K * K) / (1 + K / Q + K * K)]
    return (b1, a1), (b2, a2)


def integrated_loudness(x, sr):
    (b1, a1), (b2, a2) = k_weight(sr)
    y = signal.lfilter(b2, a2, signal.lfilter(b1, a1, x, axis=0), axis=0)
    blk = int(0.4 * sr); hop = int(0.1 * sr)
    zs = []
    for s in range(0, len(y) - blk + 1, hop):
        seg = y[s:s + blk]
        zs.append(np.mean(seg ** 2, axis=0).sum())
    zs = np.array(zs)
    if len(zs) == 0:
        return -70.0
    l = -0.691 + 10 * np.log10(zs + 1e-20)
    zs = zs[l > -70]
    if len(zs) == 0:
        return -70.0
    rel = -0.691 + 10 * np.log10(np.mean(zs)) - 10
    l = -0.691 + 10 * np.log10(zs + 1e-20)
    zs = zs[l > rel]
    return -0.691 + 10 * np.log10(np.mean(zs))
