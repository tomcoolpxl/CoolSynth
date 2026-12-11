"""A click and crackle detector for our own renders (16- or 24-bit WAV, or the renderer's --raw float).

What it flags, per file:
  step    a sample the signal's own recent past cannot predict: the residual of a 16th-order linear predictor (fitted per
          256-sample hop on a Hann-windowed 1024-sample frame) stands many times over the residual's level both just
          before and just after it, and over an absolute floor. Sub-kinds: "jump" (a value step: the sample-to-sample
          difference itself stands out) or "corner" (a slope change: the signal turns too sharply).
  clip    a run of 3 or more samples at full scale.
  dropout a run of exact zeros (both channels, 0.3 ms or more) with sound on both sides.
  burst   energy above 15 kHz standing 20 dB over its own surroundings for under 2 ms.
Events within 2 ms merge. A step at a sound's start from silence is reported as kind "onset" (a sharp start, which a
drum may want; a sustained sound should not have one).

usage: python detect.py file [file...]       prints one line per file, events listed with --verbose
       python detect.py --list listfile       one path per line
"""
import sys, os, wave, json
import numpy as np
from scipy import signal, ndimage

ORDER = 16
HOP = 256
FRAME = 1024
K_STEP = 12.0           # residual over its surroundings' level (rms), times
FLOOR_STEP = 1.0e-4     # -80 dBFS: a residual spike smaller than this is not heard
CLIP = 0.999
CLIP_RUN = 3
ZERO_RUN_S = 0.0003
BURST_HZ = 15000.0
BURST_DB = 20.0
BURST_FLOOR_DB = -90.0
BURST_FAULT_DB = -70.0   # a burst counts as a fault from this level (above 15 kHz, 0.5 ms, dBFS)
BURST_MAX_S = 0.002
BURST_OVER_MAX_DB = 10.0
K_MAX = 3.0             # and over the largest residual of its surroundings (1 to 65 ms either side: a low saw repeats its edge every 30 to 60 ms), times
SIDE_MAX_S = 0.065
DROPOUT_MAX_S = 0.1
PROM_HZ = 3000.0
CLICK_PROM_DB = 20.0    # a step is a click when its high band stands this far over the sound's own,
CLICK_TAIL_DB = 15.0    # has fallen this far 2 to 8 ms later (an impulse, not a bright attack),
CLICK_HF_DB = -90.0     # and is at least this loud (1 ms above 3 kHz, dBFS)
PROM_FLOOR_DB = -110.0  # the surroundings of a click are taken as at least this loud (silence would make any start infinite)
MERGE_S = 0.002


def read_any(path, sr_raw=48000):
    if path.endswith(".raw"):
        return sr_raw, np.fromfile(path, dtype="<f4").reshape(-1, 2).astype(np.float64), 32
    with wave.open(path, "rb") as w:
        sr, ch, width = w.getframerate(), w.getnchannels(), w.getsampwidth()
        raw = w.readframes(w.getnframes())
    if width == 2:
        x = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    elif width == 3:
        b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3)
        v = (b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16))
        v = np.where(v >= 1 << 23, v - (1 << 24), v)
        x = v / float(1 << 23)
    elif width == 4:
        x = np.frombuffer(raw, dtype="<i4").astype(np.float64) / 2147483648.0
    else:
        raise ValueError("sample width %d" % width)
    x = x.reshape(-1, ch)
    if ch == 1:
        x = np.repeat(x, 2, axis=1)
    return sr, x, 8 * width


def lpc(frame, order):
    r = np.correlate(frame, frame, "full")[len(frame) - 1:len(frame) + order]
    if r[0] <= 1e-20:
        return None
    r = r.copy()
    r[0] *= 1.0 + 1e-9
    r[0] += 1e-14
    a = np.zeros(order + 1)
    a[0] = 1.0
    err = r[0]
    for i in range(1, order + 1):
        acc = r[i] + np.dot(a[1:i], r[i - 1:0:-1])
        k = -acc / err
        a[1:i + 1] = a[1:i + 1] + k * a[i - 1::-1][:i]
        err *= 1.0 - k * k
        if err <= 0:
            break
    return a


def residual(s):
    """Prediction error of a 16th-order linear predictor whose coefficients are fitted (autocorrelation method,
    Levinson-Durbin) on a Hann-windowed 1024-sample frame centred on each 256-sample hop. Vectorised over the hops."""
    n = len(s)
    hops = (n + HOP - 1) // HOP
    pad = np.concatenate([np.zeros(FRAME), s, np.zeros(FRAME + HOP)])
    starts = np.arange(hops) * HOP + HOP // 2 + FRAME - FRAME // 2
    F = np.lib.stride_tricks.sliding_window_view(pad, FRAME)[starts] * np.hanning(FRAME)
    r = np.stack([np.einsum("ij,ij->i", F[:, :FRAME - k], F[:, k:]) for k in range(ORDER + 1)], axis=1)
    silent = r[:, 0] <= 1e-20
    r[:, 0] = r[:, 0] * (1.0 + 1e-9) + 1e-14
    a = np.zeros((hops, ORDER + 1))
    a[:, 0] = 1.0
    err = r[:, 0].copy()
    for i in range(1, ORDER + 1):
        acc = r[:, i] + np.einsum("ij,ij->i", a[:, 1:i], r[:, i - 1:0:-1]) if i > 1 else r[:, i].copy()
        k = -acc / err
        a[:, 1:i + 1] = a[:, 1:i + 1] + k[:, None] * a[:, i - 1::-1][:, :i]
        err = np.maximum(err * (1.0 - k * k), 1e-30)
    a[silent] = 0.0
    a[silent, 0] = 1.0
    lagged = np.lib.stride_tricks.sliding_window_view(np.concatenate([np.zeros(ORDER), s]), ORDER + 1)[:, ::-1]
    hop_of = np.minimum(np.arange(n) // HOP, hops - 1)
    e = np.empty(n)
    for h0 in range(0, n, 65536):
        h1 = min(n, h0 + 65536)
        e[h0:h1] = np.einsum("ij,ij->i", lagged[h0:h1], a[hop_of[h0:h1]])
    return e


def runs(mask):
    """Start and end (exclusive) of each run of True."""
    d = np.diff(np.concatenate([[0], mask.astype(np.int8), [0]]))
    return list(zip(np.flatnonzero(d == 1), np.flatnonzero(d == -1)))


def side_level(e2, idx, sr):
    """Residual rms just before (from -20 ms to -1 ms) and just after (+1 ms to +20 ms) each index, by cumulative sums."""
    cs = np.concatenate([[0.0], np.cumsum(e2)])
    near, far = int(0.001 * sr), int(0.020 * sr)
    n = len(e2)
    def rms(a, b):
        a, b = max(0, a), min(n, b)
        return np.sqrt((cs[b] - cs[a]) / max(1, b - a)) if b > a else 0.0
    return [(rms(i - far, i - near), rms(i + near, i + far)) for i in idx]


def detect(x, sr, bits=16):
    events = []
    level = np.abs(x).max(axis=1)
    # step: per channel residual spikes
    cand = []
    lenient = []
    for ch in range(x.shape[1]):
        s = x[:, ch]
        e = residual(s)
        ae = np.abs(e)
        # a cheap first pass: over the floor and over K times a running rms of the residual (31 ms)
        rms = np.sqrt(np.maximum(ndimage.uniform_filter1d(e * e, int(0.031 * sr)), 0.0) + 1e-30)
        idx = np.flatnonzero((ae > FLOOR_STEP) & (ae > K_STEP * rms * 0.5))
        if len(idx) == 0:
            continue
        lv = side_level(e * e, idx, sr)
        near, far = int(0.001 * sr), int(SIDE_MAX_S * sr)
        for i, (before, after) in zip(idx, lv):
            ref = max(before, after)
            if ae[i] > K_STEP * ref:
                lenient.append(int(i))
                # A waveform with hard edges of its own (a pulse, a sync, a resonant filter's reset) repeats them every
                # period: its neighbours' largest residual is as big. A click stands over its neighbours' largest.
                side = np.concatenate([ae[max(0, i - far):max(0, i - near)], ae[i + near:i + far]])
                peak_side = side.max() if len(side) else 0.0
                if ae[i] > K_MAX * peak_side:
                    cand.append((int(i), ch, ae[i], ae[i] / (ref + 1e-30), before, after, ae[i] / (peak_side + 1e-30)))
    # merge across channels and nearby samples
    cand.sort()
    merged = []
    for c in cand:
        if merged and c[0] - merged[-1]["end"] <= MERGE_S * sr:
            m = merged[-1]
            m["end"] = c[0]
            if c[2] > m["size"]:
                m.update(at=c[0], size=c[2], ratio=c[3], before=c[4], after=c[5], over_max=c[6])
        else:
            merged.append(dict(kind="step", at=c[0], end=c[0], size=c[2], ratio=c[3], before=c[4], after=c[5], over_max=c[6]))
    # how far the event's own high band (above 3 kHz, 1 ms) stands over the sound's high band around it (median of the
    # 1 ms frames from 5 to 50 ms either side): a click in a dark sound stands far over it, a bright attack does not
    if merged:
        hb = signal.sosfilt(signal.butter(8, PROM_HZ, "hp", fs=sr, output="sos"), x.mean(axis=1))
        fr = max(1, int(0.001 * sr))
        nf = len(hb) // fr
        hdb = 10 * np.log10((hb[:nf * fr].reshape(nf, fr) ** 2).mean(axis=1) + 1e-30) if nf else np.zeros(1)
        for m in merged:
            k = min(max(0, nf - 1), m["at"] // fr)
            own = hdb[max(0, k - 1):k + 2].max()
            side = np.concatenate([hdb[max(0, k - 50):max(0, k - 5)], hdb[k + 5:k + 50]])
            m["prom"] = float(own - max(PROM_FLOOR_DB, np.median(side) if len(side) else own))
            m["hf"] = float(own)
            # an impulse's high band is gone 2 to 8 ms later; a mallet's or a pick's bright attack is still there
            tail = hdb[k + 2:k + 9]
            m["tail"] = float(own - max(PROM_FLOOR_DB, np.median(tail) if len(tail) else own))
            m["click"] = bool(m["prom"] >= CLICK_PROM_DB and m["tail"] >= CLICK_TAIL_DB and own >= CLICK_HF_DB)
    for m in merged:
        i = m["at"]
        pre = x[max(0, i - int(0.005 * sr)):max(0, i - 2)]
        pre_rms = np.sqrt((pre ** 2).mean()) if len(pre) else 0.0
        if pre_rms < 1e-4:
            m["kind"] = "onset"
        else:
            d = np.abs(np.diff(x[max(0, i - 8):i + 9], axis=0)).max(axis=1)
            mid = d[7:9].max() if len(d) > 9 else d.max()
            rest = np.concatenate([d[:5], d[-5:]]).max() if len(d) > 12 else 0.0
            m["sub"] = "jump" if mid > 3 * rest else "corner"
        events.append(m)
    # clip: runs at full scale
    for a, b in runs(level >= CLIP):
        if b - a >= CLIP_RUN:
            events.append(dict(kind="clip", at=int(a), end=int(b), size=float(b - a), ratio=0.0))
    # dropout: exact zeros on both channels, cut abruptly out of sound and sound again within DROPOUT_MAX_S (a note
    # that decays to zero and a later note are not a dropout)
    zero = (x[:, 0] == 0.0) & (x[:, 1] == 0.0)
    w = int(0.0007 * sr)
    for a, b in runs(zero):
        if b - a < ZERO_RUN_S * sr or b - a > DROPOUT_MAX_S * sr or a == 0 or b >= len(x):
            continue
        before = np.sqrt((x[max(0, a - w):a] ** 2).mean())
        after = np.sqrt((x[b:b + 4 * w] ** 2).mean())
        if before > 3e-3 and after > 1e-3:
            events.append(dict(kind="dropout", at=int(a), end=int(b), size=float(b - a), ratio=0.0))
    # burst: energy above 15 kHz standing over its surroundings' median by BURST_DB and over their loudest frame
    # (outside 3 ms around it) by BURST_OVER_MAX_DB, so a bright waveform's every period is not a burst
    if sr > 2 * BURST_HZ * 1.05:
        h = signal.sosfilt(signal.butter(8, BURST_HZ, "hp", fs=sr, output="sos"), x.mean(axis=1))
        fr = max(1, int(0.0005 * sr))
        n = len(h) // fr
        if n > 10:
            db = 10 * np.log10((h[:n * fr].reshape(n, fr) ** 2).mean(axis=1) + 1e-30)
            med = ndimage.median_filter(db, size=int(0.1 * sr / fr) | 1, mode="nearest")
            hot = (db > med + BURST_DB) & (db > BURST_FLOOR_DB)
            near, far = int(0.003 * sr / fr), int(0.05 * sr / fr)
            for a, b in runs(hot):
                if (b - a) * fr <= BURST_MAX_S * sr:
                    k = a + int(np.argmax(db[a:b]))
                    side = np.concatenate([db[max(0, k - far):max(0, k - near)], db[k + near:k + far]])
                    if len(side) and db[k] < side.max() + BURST_OVER_MAX_DB:
                        continue
                    events.append(dict(kind="burst", at=int(k * fr), end=int(b * fr), size=float(db[k]), ratio=float(db[k] - med[k])))
    events.sort(key=lambda e: e["at"])
    # block edges: do the lenient step candidates land on a render block's edge (32-sample voice sub-blocks, the host's
    # 256) more often than chance?
    detect.block_share = None
    if len(lenient) >= 8:
        li = np.array(sorted(set(lenient)))
        detect.block_share = {b: float(np.mean((li % b) < 3)) for b in (32, 256)}
    return events


def faults(events, sr=48000):
    """The events that count: a step that is a click (its high band stands out and dies at once), a clip, a dropout,
    and a burst of BURST_FAULT_DB or more with no step within 3 ms (a burst at a step is the same event seen above
    15 kHz; a quieter one is not heard at the page's level). A step that is not a click is a sharp attack or a hard edge
    the sound means to have."""
    steps = [e["at"] for e in events if e["kind"] in ("step", "onset")]
    out = []
    for e in events:
        if e["kind"] in ("step", "onset"):
            if e.get("click"):
                out.append(e)
        elif e["kind"] == "burst":
            if e["size"] >= BURST_FAULT_DB and not any(abs(e["at"] - s) <= 0.003 * sr for s in steps):
                out.append(e)
        else:
            out.append(e)
    return out


def worst(events):
    """The event that matters most: a click by its high band's prominence and level, a clip's length, a burst's excess."""
    def score(e):
        if e["kind"] in ("step", "onset"):
            return e.get("prom", 0) + 0.5 * (e.get("hf", -120) + 90)
        if e["kind"] == "clip":
            return 40 + e["size"]
        if e["kind"] == "dropout":
            return 60 + e["size"]
        return e["ratio"]
    return max(events, key=score) if events else None


def describe(e, sr):
    t = e["at"] / sr
    if e["kind"] in ("step", "onset"):
        k = e["kind"] + ("/" + e["sub"] if "sub" in e else "")
        return "%s at %.4f s (sample %d): residual %.1f dBFS, %.0fx its surroundings; above 3 kHz %.0f dBFS, %.0f dB over the sound's own, %.0f dB down 2-8 ms later" % (
            k, t, e["at"], 20 * np.log10(e["size"]), e["ratio"], e.get("hf", 0), e.get("prom", 0), e.get("tail", 0))
    if e["kind"] == "clip":
        return "clip at %.4f s: %d samples at full scale" % (t, e["size"])
    if e["kind"] == "dropout":
        return "dropout at %.4f s: %d zero samples" % (t, e["size"])
    return "burst at %.4f s: %.1f dB above 15 kHz, %.0f dB over its surroundings" % (t, e["size"], e["ratio"])


def summary(events, sr):
    f = faults(events, sr)
    sharp = sum(1 for e in events if e["kind"] in ("step", "onset") and not e.get("click"))
    if not f:
        return "clean" + (" (%d sharp attacks or edges, not clicks)" % sharp if sharp else "")
    kinds = {}
    for e in f:
        k = "click" if e["kind"] in ("step", "onset") else e["kind"]
        kinds[k] = kinds.get(k, 0) + 1
    w = worst(f)
    return "%d faults (%s); worst: %s" % (len(f), ", ".join("%s %d" % kv for kv in sorted(kinds.items())), describe(w, sr))


def main():
    args = sys.argv[1:]
    verbose = "--verbose" in args
    as_json = None
    if "--json" in args:
        as_json = args[args.index("--json") + 1]
        args = [a for a in args if a not in ("--json", as_json)]
    args = [a for a in args if a != "--verbose"]
    if args and args[0] == "--list":
        args = [l.strip() for l in open(args[1], encoding="utf-8") if l.strip()]
    out = {}
    for p in args:
        try:
            sr, x, bits = read_any(p)
        except Exception as ex:
            print("%s: unreadable (%s)" % (p, ex))
            continue
        ev = detect(x, sr, bits)
        print("%s: %s" % (os.path.basename(p), summary(ev, sr)), flush=True)
        if verbose:
            for e in ev:
                print("    " + describe(e, sr))
        out[p] = dict(sr=sr, frames=len(x), events=[{k: (float(v) if isinstance(v, (np.floating, float)) else v) for k, v in e.items()} for e in ev])
    if as_json:
        json.dump(out, open(as_json, "w"), indent=0)


if __name__ == "__main__":
    main()
