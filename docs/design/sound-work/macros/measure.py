"""Measure every render of the bank review; writes measures.json.

Brightness is the spectral centroid of the mid signal (frames of 2048 at 48 kHz, hop 10 ms), taken in octaves.
Level of the chord render is the loudest 400 ms of BS.1770 momentary loudness (K-weighted), as the bank's normalizer
measures (tools/NormalizePresets.cpp, D153); the phrase's level is integrated loudness (BS.1770 gating).
usage: python -E -P measure.py
"""
import os, sys, json, re
import numpy as np
from scipy import signal
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from audio import read_wav, k_weight, integrated_loudness  # the study's helpers (BS.1770, WAV reading)

OUT = os.path.join(HERE, "renders")
HOP = 480
N = 2048

def db(x):
    return 10 * np.log10(np.maximum(x, 1e-20))

def momentary_max(x, sr):
    (b1, a1), (b2, a2) = k_weight(sr)
    y = signal.lfilter(b2, a2, signal.lfilter(b1, a1, x, axis=0), axis=0)
    p = (y ** 2).sum(axis=1)
    w = int(0.4 * sr)
    c = np.concatenate([[0], np.cumsum(p)])
    ms = (c[w:] - c[:-w]) / w
    return float(-0.691 + db(ms.max())) if len(ms) else -70.0

def frames(x, sr):
    mid = 0.5 * (x[:, 0] + x[:, 1]); side = 0.5 * (x[:, 0] - x[:, 1])
    f, t, Z = signal.stft(mid, sr, nperseg=N, noverlap=N - HOP, boundary=None, padded=False)
    _, _, Zs = signal.stft(side, sr, nperseg=N, noverlap=N - HOP, boundary=None, padded=False)
    P = np.abs(Z) ** 2; Ps = np.abs(Zs) ** 2
    e = P.sum(0) + 1e-20
    cen = (P * f[:, None]).sum(0) / e
    lvl = db(e / (N * N / 4))
    wid = db((Ps.sum(0) + 1e-20) / e)
    return t, f, P, cen, lvl, wid

def env_rms(m, sr, win=0.005):
    w = int(win * sr)
    c = np.concatenate([[0], np.cumsum(m ** 2)])
    r = np.sqrt(np.maximum((c[w:] - c[:-w]) / w, 0))
    return db(r ** 2)  # dB per sample start, window 5 ms

def note_shape(x, sr, t0, t_off, t_end):
    """Attack, start delay, decay while held, release tail of one note between t0 and t_end."""
    m = 0.5 * (x[:, 0] + x[:, 1])
    seg = m[int(t0 * sr):int(t_end * sr)]
    if len(seg) < sr * 0.05:
        return {}
    e = env_rms(seg, sr)
    held = e[:max(1, int((t_off - t0) * sr) - int(0.005 * sr))]
    pk = held.max()
    if pk < -90:
        return {"silent": True}
    ipk = int(np.argmax(held))
    start = np.argmax(held > pk - 40) / sr
    att = np.argmax(held > pk - 3) / sr
    after = held[ipk:]
    dec = (np.argmax(after < pk - 20) / sr) if (after < pk - 20).any() else None
    sus = float(held[-int(0.1 * sr):].mean() - pk) if len(held) > 0.2 * sr else None
    rel_part = e[int((t_off - t0) * sr):]
    ref = held[-int(0.05 * sr):].mean() if len(held) > 0.1 * sr else pk
    rel = (np.argmax(rel_part < ref - 40) / sr) if (rel_part < ref - 40).any() else None
    return {"peak_db": float(pk), "start_ms": 1000 * start, "attack_ms": 1000 * att, "decay20_s": dec,
            "sustain_db": sus, "release40_s": rel, "end_db": float(e[-int(0.05 * sr):].mean())}

def onset_click(x, sr, t0=0.0):
    """High band (above 4 kHz) in the first 5 ms against its median over 50 to 300 ms: a burst on the onset."""
    m = 0.5 * (x[:, 0] + x[:, 1])
    b, a = signal.butter(4, 4000, "high", fs=sr)
    h = signal.lfilter(b, a, m)
    i0 = int(t0 * sr)
    first = (h[i0:i0 + int(0.005 * sr)] ** 2).mean()
    later = np.median([(h[i0 + k:i0 + k + int(0.005 * sr)] ** 2).mean() for k in range(int(0.05 * sr), int(0.3 * sr), int(0.005 * sr))])
    return float(db(first) - db(later))

def pitch_track(x, sr, note, a, b):
    """Cents of the strongest of the first four harmonics near where they should be, per frame; None if unclear."""
    m = 0.5 * (x[:, 0] + x[:, 1])
    f0 = 440 * 2 ** ((note - 69) / 12)
    seg = m[int(a * sr):int(b * sr)]
    n = 8192; hop = 480
    if len(seg) < n + hop:
        return None
    win = np.hanning(n)
    fr = np.fft.rfftfreq(n, 1 / sr)
    spec0 = np.abs(np.fft.rfft(seg[:n] * win))
    best, bh = 0, 1
    for h in range(1, 5):
        k = int(round(h * f0 * n / sr))
        if k + 3 >= len(spec0):
            break
        v = spec0[k - 3:k + 4].max()
        if v > best:
            best, bh = v, h
    cents = []
    for s in range(0, len(seg) - n, hop):
        sp = np.abs(np.fft.rfft(seg[s:s + n] * win))
        k = int(round(bh * f0 * n / sr))
        lo, hi = max(1, k - 6), min(len(sp) - 2, k + 6)
        j = lo + int(np.argmax(sp[lo:hi + 1]))
        y0, y1, y2 = np.log(sp[j - 1] + 1e-12), np.log(sp[j] + 1e-12), np.log(sp[j + 1] + 1e-12)
        d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-12)
        fq = (j + d) * sr / n / bh
        cents.append(1200 * np.log2(fq / f0))
    c = np.array(cents)
    if len(c) < 10:
        return None
    return c

def detrended_std(v, order=2):
    t = np.arange(len(v))
    if len(v) < order + 3:
        return 0.0
    p = np.polyfit(t, v, order)
    return float(np.std(v - np.polyval(p, t)))

def held_stats(x, sr, a, b, floor=35):
    t, f, P, cen, lvl, wid = frames(x, sr)
    sel = (t >= a) & (t <= b)
    if not sel.any():
        return None
    lv = lvl[sel]; mx = lv.max()
    ok = lv > mx - floor
    if ok.sum() < 5:
        return None
    oc = np.log2(np.maximum(cen[sel][ok], 20))
    return {"cen_hz": float(2 ** np.median(oc)), "swing_oct": float(np.percentile(oc, 95) - np.percentile(oc, 5)),
            "wobble_oct": detrended_std(oc), "lvl_wobble_db": detrended_std(lv[ok]),
            "width_db": float(np.median(wid[sel][ok])), "level_db": float(np.median(lv[ok])),
            "cen_curve": [float(v) for v in oc[::10]]}

def width_corr(x):
    l, r = x[:, 0], x[:, 1]
    if np.std(l) < 1e-9 or np.std(r) < 1e-9:
        return 1.0
    return float(np.corrcoef(l, r)[0, 1])

def measure_sound(args):
    slug, s = args
    d = os.path.join(OUT, slug)
    res = {"slug": slug}
    try:
        sr, ph = read_wav(os.path.join(d, "phrase.wav"))
        res["phrase_lufs"] = float(integrated_loudness(ph, sr))
        res["phrase_peak_db"] = float(20 * np.log10(np.abs(ph).max() + 1e-12))
        mid = 0.5 * (ph[:, 0] + ph[:, 1]); side = 0.5 * (ph[:, 0] - ph[:, 1])
        res["phrase_width_db"] = float(db((side ** 2).sum()) - db((mid ** 2).sum()))
        res["phrase_corr"] = width_corr(ph)
        rms = np.sqrt((ph ** 2).mean()) + 1e-12
        res["dc_rel_db"] = float(20 * np.log10(np.abs(ph.mean(0)).max() / rms + 1e-12))
        res["phrase_rms_db"] = float(20 * np.log10(rms))
        res["phrase_tail_db"] = float(20 * np.log10(np.sqrt((ph[-int(0.3 * sr):] ** 2).mean()) + 1e-12))
        sr, ch = read_wav(os.path.join(d, "chord.wav"))
        res["chord_mmax_lufs"] = momentary_max(ch, sr)
        res["chord_peak_db"] = float(20 * np.log10(np.abs(ch).max() + 1e-12))
        sr, rest = read_wav(os.path.join(d, "rest.wav"))
        res["rest"] = note_shape(rest, sr, 0.0, 4.0, 6.5)
        res["rest_held"] = held_stats(rest, sr, 0.3, 3.95)
        res["rest_click_db"] = onset_click(rest, sr)
        res["rest_corr"] = width_corr(rest[: int(4 * sr)])
        tn = s["test_note"]
        if s["kind"] not in ("Arp & Sequence", "Drums & Hits"):
            c = pitch_track(rest, sr, tn, 0.3, 3.9)
            res["rest_vib_cents"] = None if c is None else detrended_std(c, 2)
        sr, vel = read_wav(os.path.join(d, "vel.wav"))
        vv = {}
        for v, t0 in ((30, 0.0), (80, 3.5), (127, 7.0)):
            sh = note_shape(vel, sr, t0, t0 + 2.0, t0 + 3.5)
            hs = held_stats(vel, sr, t0 + 0.02, t0 + 0.35, floor=40)
            seg = vel[int(t0 * sr):int((t0 + 2.0) * sr)]
            sh["mmax"] = momentary_max(seg, sr) if len(seg) > 0.5 * sr else None
            sh["cen_hz"] = None if hs is None else hs["cen_hz"]
            hs2 = held_stats(vel, sr, t0 + 0.4, t0 + 1.95, floor=40)
            sh["cen_late_hz"] = None if hs2 is None else hs2["cen_hz"]
            vv[str(v)] = sh
        res["vel"] = vv
        macros = {}
        for m in s["macros_used"]:
            mm = {}
            sr, one = read_wav(os.path.join(d, "m%d-one.wav" % m))
            mm["one"] = note_shape(one, sr, 0.0, 4.0, 6.5)
            mm["one_held"] = held_stats(one, sr, 0.3, 3.95)
            mm["one_mmax"] = momentary_max(one[: int(4.2 * sr)], sr)
            mm["one_corr"] = width_corr(one[: int(4 * sr)])
            sr, sw = read_wav(os.path.join(d, "m%d-sweep.wav" % m))
            # the sweep's last second (macro near 1) against its first (macro 0), and the held movement in between
            a = held_stats(sw, sr, 0.1, 0.6); b = held_stats(sw, sr, 5.0, 5.5)
            mm["sweep_start"] = a; mm["sweep_end"] = b
            mm["sweep_held"] = held_stats(sw, sr, 0.3, 5.9)
            if s["kind"] not in ("Arp & Sequence", "Drums & Hits"):
                c0 = pitch_track(sw, sr, tn, 0.2, 1.4); c1 = pitch_track(sw, sr, tn, 4.3, 5.6)
                mm["vib_start"] = None if c0 is None else detrended_std(c0, 1)
                mm["vib_end"] = None if c1 is None else detrended_std(c1, 1)
            macros[str(m)] = mm
        res["macros"] = macros
        res["rest_mmax"] = momentary_max(rest[: int(4.2 * sr)], sr)
    except Exception as ex:
        res["error"] = repr(ex)
    return res

def main():
    bank = json.load(open(os.path.join(HERE, "bank.json"), encoding="utf-8"))
    sys.path.insert(0, HERE)
    from render_all import slug as slugf, test_note
    args = []
    for s in bank:
        s = dict(s); s["test_note"] = test_note(s)
        args.append((slugf(s), s))
    out = {}
    with ProcessPoolExecutor(max_workers=8) as ex:
        for r in ex.map(measure_sound, args):
            out[r["slug"]] = r
            if "error" in r:
                print("!!", r["slug"], r["error"])
    json.dump(out, open(os.path.join(HERE, "measures.json"), "w"), indent=1)
    print(len(out), "measured")

if __name__ == "__main__":
    main()
