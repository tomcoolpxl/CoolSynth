"""Extra measures for the macro repairs (build/sound-work/macros), beside fixlab's and evalfix's.

All renders go through fixlab.render: one at a time, cached by content, COOLSYNTH_SAMPLE_MEMORY_MB=2048.
The note starts at T0 = 0.6 s, after a stored macro has settled (fixlab's way).
"""
import os, sys, hashlib
import numpy as np
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import evalfix as E
from audio import read_wav

T0 = L.T0


def var_render(text, mac=None, value=1.0, notes=None, secs=None, cc=None, tag="v"):
    """Render a sound's text (macro `mac` stored at `value`), with its own notes; returns (sr, x)."""
    t = text if mac is None else L.with_macro(text, mac, value)
    kind = L.kind_of(text); tn = L.test_note(kind, L.name_of(text))
    if notes is None:
        notes = [(tn, T0, 4.0, 100)]
    if secs is None:
        secs = max(n[1] + n[2] for n in notes) + 3.0
    na = L.notes_arg(notes)
    key = hashlib.sha1((t + na + str(secs) + str(cc)).encode()).hexdigest()[:14]
    out = os.path.join(L.WORK, "%s-%s.wav" % (tag, key))
    L.render(t, na, secs, out, cc=cc)
    return read_wav(out)


def inst_cents(x, sr, f0, a, b, lo=200.0, hi=2500.0):
    """Instantaneous pitch in cents against f0, from the strongest harmonic between lo and hi Hz (or the fundamental
    when none is there), by the analytic signal of a narrow band around it; 100 values a second."""
    m = 0.5 * (x[:, 0] + x[:, 1])
    seg = m[int(a * sr):int(b * sr)].astype(np.float64)
    if len(seg) < sr // 4:
        return None
    sp = np.abs(np.fft.rfft(seg * np.hanning(len(seg))))
    fr = np.fft.rfftfreq(len(seg), 1 / sr)
    best, bh = -1.0, 1
    for h in range(1, 64):
        fh = h * f0
        if fh > hi:
            break
        if fh < lo:
            continue
        k = np.argmin(np.abs(fr - fh))
        w = max(2, int(0.03 * fh / (fr[1] - fr[0])))
        v = sp[max(0, k - w):k + w + 1].max()
        if v > best:
            best, bh = v, h
    if best < 0:  # nothing between lo and hi: use the fundamental
        bh = 1
    fh = bh * f0
    bw = min(0.25 * fh, 0.45 * f0, 60.0)
    sos = signal.butter(4, [max(1.0, fh - bw), fh + bw], "bandpass", fs=sr, output="sos")
    y = signal.sosfiltfilt(sos, seg)
    ph = np.unwrap(np.angle(signal.hilbert(y)))
    inst = np.diff(ph) * sr / (2 * np.pi)
    # smooth to 25 Hz and take 100 values a second
    sos2 = signal.butter(2, 25, "low", fs=sr, output="sos")
    inst = signal.sosfiltfilt(sos2, inst)
    step = sr // 100
    v = inst[::step]
    trim = 10  # the band filter's edges
    v = v[trim:-trim] if len(v) > 2 * trim + 10 else v
    v = np.maximum(v, 1e-3)
    return 1200 * np.log2(v / fh)


def vibrato(x, sr, note, a, b):
    """Vibrato depth in cents (rms of the pitch curve with its slow trend under 1.5 Hz taken out) and its rate (Hz)."""
    f0 = 440 * 2 ** ((note - 69) / 12)
    c = inst_cents(x, sr, f0, a, b)
    if c is None or len(c) < 50:
        return None
    sos = signal.butter(2, 1.5, "high", fs=100, output="sos")
    hp = signal.sosfiltfilt(sos, c - np.median(c))
    f, p = signal.welch(hp, fs=100, nperseg=min(256, len(hp)))
    sel = (f >= 1.5) & (f <= 20)
    rate = float(f[sel][np.argmax(p[sel])]) if sel.any() else None
    return {"cents_rms": float(np.std(hp)), "rate_hz": rate}


def mod_rate(x, sr, a, b):
    """The strongest modulation rate (Hz) of the brightness and of the level between a and b, and how deep each is."""
    t, f, P, cen, lvl, wid = __import__("measure").frames(x, sr)
    sel = (t >= a) & (t <= b)
    out = {}
    for name, v in (("cen", np.log2(np.maximum(cen[sel], 20))), ("lvl", lvl[sel])):
        v = v - np.polyval(np.polyfit(np.arange(len(v)), v, 2), np.arange(len(v)))
        fr, p = signal.welch(v, fs=100, nperseg=min(512, len(v)))
        s = (fr >= 1.0) & (fr <= 30)
        out[name + "_hz"] = float(fr[s][np.argmax(p[s])])
        out[name + "_depth"] = float(np.std(v))
    return out


def band_db(x, sr, a, b, lo, hi=None):
    """Energy between lo and hi Hz against the whole, dB, over a..b."""
    m = 0.5 * (x[:, 0] + x[:, 1])
    seg = m[int(a * sr):int(b * sr)].astype(np.float64)
    sp = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
    fr = np.fft.rfftfreq(len(seg), 1 / sr)
    s = (fr >= lo) & (fr < (hi or sr))
    return float(10 * np.log10(sp[s].sum() / sp.sum() + 1e-20))


def crest_db(x, sr, a, b):
    m = 0.5 * (x[:, 0] + x[:, 1])
    seg = m[int(a * sr):int(b * sr)]
    return float(20 * np.log10(np.abs(seg).max() / (np.sqrt((seg ** 2).mean()) + 1e-12) + 1e-12))


def level_curve(x, sr, win=0.04, hop=0.005):
    m = 0.5 * (x[:, 0] + x[:, 1]).astype(np.float64)
    w, h = int(win * sr), int(hop * sr)
    c = np.concatenate([[0], np.cumsum(m ** 2)])
    idx = np.arange(0, len(m) - w, h)
    return (idx + w / 2) / sr, 10 * np.log10((c[idx + w] - c[idx]) / w + 1e-20)


def release_time(x, sr, t_off, drop=40.0):
    """Seconds from the note's end until the 40 ms level is `drop` dB under its level over the 0.2 s before the end."""
    t, lv = level_curve(x, sr)
    ref = 10 * np.log10(np.mean(10 ** (lv[(t > t_off - 0.2) & (t < t_off - 0.02)] / 10)))
    after = (t > t_off) & (lv < ref - drop)
    return None if not after.any() else float(t[after][0] - t_off)


def attack_time(x, sr, t_on, t_off, within=3.0):
    """Seconds from the note's start until the 40 ms level first comes within 3 dB of the loudest it gets while held."""
    t, lv = level_curve(x, sr)
    s = (t > t_on) & (t < t_off)
    pk = lv[s].max()
    return float(t[s][np.argmax(lv[s] >= pk - within)] - t_on)


def slow_pitch(x, sr, note, a, b, lo=200.0, hi=2500.0):
    """Pitch movement in cents without the high-pass: swing (95th-5th percentile) and rms after a straight line out."""
    f0 = 440 * 2 ** ((note - 69) / 12)
    c = inst_cents(x, sr, f0, a, b, lo, hi)
    if c is None or len(c) < 50:
        return None
    n = np.arange(len(c))
    d = c - np.polyval(np.polyfit(n, c, 1), n)
    return {"swing_c": float(np.percentile(d, 95) - np.percentile(d, 5)), "rms_c": float(np.std(d))}


def open_move(x, sr, a, b, within=6.0):
    """Brightness of the frames within `within` dB of the loudest (a gated sound's open frames): swing and its rate."""
    t, f, P, cen, lvl, wid = __import__("measure").frames(x, sr)
    sel = (t >= a) & (t <= b)
    lv, oc, tt = lvl[sel], np.log2(np.maximum(cen[sel], 20)), t[sel]
    # loudest nearby: a running max over 0.25 s, so a slow level change does not drop the frames
    k = 25
    pad = np.pad(lv, k, mode="edge")
    run = np.array([pad[i:i + 2 * k + 1].max() for i in range(len(lv))])
    ok = lv > run - within
    v = oc[ok]
    return {"swing_oct": float(np.percentile(v, 95) - np.percentile(v, 5)), "std_oct": float(np.std(v)), "frames": int(ok.sum())}


def inharm(x, sr, note, a, b, base_div=2):
    """Share of energy (dB) more than 2 % away from every multiple of f0/base_div, 150 Hz to 12 kHz: a measure of how
    metallic (inharmonic) a tone is."""
    f0 = 440 * 2 ** ((note - 69) / 12) / base_div
    m = 0.5 * (x[:, 0] + x[:, 1])
    seg = m[int(a * sr):int(b * sr)].astype(np.float64)
    sp = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
    fr = np.fft.rfftfreq(len(seg), 1 / sr)
    s = (fr > 150) & (fr < 12000)
    k = fr[s] / f0
    near = np.abs(k - np.round(k)) * f0 < np.maximum(0.02 * fr[s], 3.0)
    tot = sp[s].sum()
    return float(10 * np.log10(sp[s][~near].sum() / tot + 1e-20))


def cuts(x, ref, sr, a, b, thresh_db=-12.0, seg=0.05):
    """How many stutter cuts and how much of the time: 50 ms frames where the output differs from the uncut render
    `ref` by more than thresh_db of the uncut's level, grouped into runs."""
    n = int(seg * sr)
    i0, i1 = int(a * sr), int(b * sr)
    d = (x[i0:i1] - ref[i0:i1]).mean(1); r = ref[i0:i1].mean(1)
    k = len(d) // n
    ed = 10 * np.log10((d[:k * n].reshape(k, n) ** 2).mean(1) + 1e-20)
    er = 10 * np.log10((r[:k * n].reshape(k, n) ** 2).mean(1) + 1e-20)
    on = ed > er + thresh_db
    runs = int(np.count_nonzero(on[1:] & ~on[:-1]) + (1 if on[0] else 0))
    return {"cuts": runs, "share": float(on.mean())}


def zc_vibrato(x, sr, f0, a, b):
    """Vibrato of a low sine by its zero crossings: the signal low-passed at 2 f0, each upward crossing's period in
    cents, put on a 100 Hz grid, the trend under 1.5 Hz taken out; rms cents."""
    m = 0.5 * (x[:, 0] + x[:, 1]).astype(np.float64)
    y = signal.sosfiltfilt(signal.butter(4, 2.0 * f0, "low", fs=sr, output="sos"), m)
    y = y[int(a * sr):int(b * sr)]
    s = np.nonzero((y[:-1] < 0) & (y[1:] >= 0))[0]
    tz = s + (-y[s]) / (y[s + 1] - y[s])
    per = np.diff(tz) / sr
    tm = 0.5 * (tz[1:] + tz[:-1]) / sr
    per, tm = per[3:], tm[3:]  # the periods just after a drop or attack are not the held pitch
    c = 1200 * np.log2((1 / per) / f0)
    g = np.arange(tm[0], tm[-1], 0.01)
    cg = np.interp(g, tm, c)
    hp = signal.sosfiltfilt(signal.butter(2, 1.5, "high", fs=100, output="sos"), cg - np.median(cg))
    return {"cents_rms": float(np.std(hp[10:-10]))}


def fired(x, all_, none_, sr, starts, a=0.3, b=0.7):
    """For each interval start, whether the stutter fired: is the render nearer the all-fire or the no-fire render
    over start+a .. start+b?"""
    out = []
    for s in starts:
        i0, i1 = int((s + a) * sr), int((s + b) * sr)
        if i1 > len(x):
            break
        dA = ((x[i0:i1] - all_[i0:i1]) ** 2).sum(); dN = ((x[i0:i1] - none_[i0:i1]) ** 2).sum()
        out.append(bool(dA < dN))
    return out


def ac_pitch(x, sr, t0, dur=0.25, fmin=30.0, fmax=600.0, frame=0.03, hop=0.005):
    """Pitch (Hz) by normalised autocorrelation, 30 ms frames every 5 ms from t0: (times after t0, Hz)."""
    m = 0.5 * (x[:, 0] + x[:, 1]).astype(np.float64)
    n = int(frame * sr)
    lmin, lmax = int(sr / fmax), int(sr / fmin)
    ts, fs = [], []
    t = t0
    while t < t0 + dur:
        i = int(t * sr)
        seg = m[i:i + n + lmax]
        a = seg[:n]
        best, bl = -1.0, None
        e0 = (a ** 2).sum() + 1e-20
        r = np.array([np.dot(a, seg[l:l + n]) / np.sqrt(e0 * ((seg[l:l + n] ** 2).sum() + 1e-20)) for l in range(lmin, lmax)])
        # the first peak that comes within 90 % of the highest: the period, not a multiple of it
        k = int(np.argmax(r >= 0.9 * r.max()))
        while k + 1 < len(r) and r[k + 1] > r[k]:
            k += 1
        if 0 < k < len(r) - 1:
            y0, y1, y2 = r[k - 1], r[k], r[k + 1]
            d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-12)
        else:
            d = 0.0
        ts.append(t - t0 + frame / 2); fs.append(sr / (lmin + k + d))
        t += hop
    return np.array(ts), np.array(fs)


def onset_pitch(x_rest, x_one, sr, t0, fmin=30.0, fmax=600.0):
    """Cents of the macro-at-1 render against rest, after the note's start: at chosen times, the largest, and how long
    it stays more than 50 cents away."""
    t, fr = ac_pitch(x_rest, sr, t0, fmin=fmin, fmax=fmax)
    _, fo = ac_pitch(x_one, sr, t0, fmin=fmin, fmax=fmax)
    c = 1200 * np.log2(fo / fr)
    at = {("%d ms" % int(round(1000 * tt))): round(float(cc), 0) for tt, cc in zip(t, c) if int(round(1000 * tt)) in (20, 40, 60, 80, 100, 150, 200)}
    away = t[np.abs(c) > 50]
    return {"at": at, "max_c": float(np.abs(c).max()), "away_ms": float(1000 * away.max()) if len(away) else 0.0}


def off_peak(x, sr, a, b, n=4096, width=0.06):
    """Energy away from each frame's strongest peak (more than 6 % from it) against the frame's whole, dB, the
    median over frames: how much a single sung tone (a self-oscillating filter) gains sidebands or noise."""
    m = 0.5 * (x[:, 0] + x[:, 1])
    f, t, Z = signal.stft(m[int(a * sr):int(b * sr)], sr, nperseg=n, noverlap=n // 2)
    P = np.abs(Z) ** 2
    out = []
    for j in range(P.shape[1]):
        k = int(np.argmax(P[:, j]))
        near = np.abs(f - f[k]) <= max(width * f[k], 2 * (f[1] - f[0]))
        tot = P[:, j].sum()
        if tot > 0:
            out.append(10 * np.log10(P[~near, j].sum() / tot + 1e-20))
    return float(np.median(out))


def centroid(x, sr, a, b, floor=35):
    h = L.held_stats(x, sr, a, b, floor=floor)
    return None if not h else h["cen_hz"]
