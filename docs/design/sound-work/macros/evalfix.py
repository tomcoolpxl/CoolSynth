"""Apply patches.py to a copy of the bank, prove each patched sound unchanged at rest, measure each repaired macro
before and after, sweep it and look for clicks. Writes bank/ (the patched copy), evalfix.json and prints a report.
usage: python -E -P evalfix.py [names...]"""
import os, sys, re, json, hashlib
import numpy as np
from scipy import signal
sys.stdout.reconfigure(encoding="utf-8")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
from patches import PATCHES
sys.path.insert(0, L.REVIEW)
from render_all import PHRASES
from audio import read_wav

ORIG, BANK = os.path.join(HERE, "orig"), os.path.join(HERE, "bank")
W = L.WORK

def patched_text(text, edits):
    for old, new in edits:
        n = len(re.findall(r"^%s$" % re.escape(old), text, re.M))
        if n != 1:
            raise ValueError("%r found %d times" % (old, n))
        text = re.sub(r"^%s$" % re.escape(old), new.replace("\\", "\\\\"), text, flags=re.M)
    return text

def write_bank(new_blocks):
    """bank/ = orig/ with each patched sound's block replaced."""
    for f in sorted(os.listdir(ORIG)):
        nl = "\r\n" if b"\r\n" in open(os.path.join(ORIG, f), "rb").read() else "\n"  # keep each file's own line ends
        txt = open(os.path.join(ORIG, f), encoding="utf-8").read()
        for (room, name), (old, new) in new_blocks.items():
            if old in txt:
                txt = txt.replace(old.rstrip("\n"), new.rstrip("\n"), 1)
        open(os.path.join(BANK, f), "w", encoding="utf-8", newline=nl).write(txt)

def rawfile(text, notes, secs, tag, cc=None):
    key = hashlib.sha1((text + notes + str(cc)).encode()).hexdigest()[:14]
    out = os.path.join(W, "raw-%s-%s.f32" % (tag, key))
    L.render(text, notes, secs, out, cc=cc, raw=True)
    return np.fromfile(out, dtype="<f4")

def at_rest(old, new):
    """Raw floats of the kind's phrase and of a held test note (with release), before and after: how many differ."""
    kind = L.kind_of(old); tn = L.test_note(kind, L.name_of(old))
    notes, secs = PHRASES[kind]
    diffs, total = 0, 0
    for nts, s in ((L.notes_arg(notes), secs), (L.notes_arg([(tn, 0.2, 3.0, 100), (tn, 4.0, 0.3, 40)]), 7.0)):
        a = rawfile(old, nts, s, "a"); b = rawfile(new, nts, s, "b")
        total += len(a)
        diffs += int(np.count_nonzero(a != b)) if len(a) == len(b) else max(len(a), len(b))
    return diffs, total

def render_var(text, mac=None, value=1, long=False, cc=None, hits=False):
    t = text if mac is None else L.with_macro(text, mac, value)
    kind = L.kind_of(text); tn = L.test_note(kind, L.name_of(text))
    key = hashlib.sha1((t + str(long) + str(cc) + str(hits)).encode()).hexdigest()[:14]
    out = os.path.join(W, "var-%s.wav" % key)
    if hits:
        L.render(t, L.notes_arg([(tn, L.T0 + 0.5 * i, 0.2, 100) for i in range(10)]), L.T0 + 6.0, out, cc=cc)
    elif long:
        L.render(t, L.notes_arg([(tn, L.T0, 20.0, 100)]), L.T0 + 23.0, out, cc=cc)
    else:
        L.render(t, L.notes_arg([(tn, L.T0, 4.0, 100)]), L.T0 + 7.0, out, cc=cc)
    return out

def frames_lr(x, sr):
    n = 2048; hop = 480
    def e(ch):
        f, t, Z = signal.stft(ch, sr, nperseg=n, noverlap=n - hop, boundary=None, padded=False)
        return t, (np.abs(Z) ** 2).sum(0) + 1e-20
    t, el = e(x[:, 0]); _, er = e(x[:, 1])
    return t, 10 * np.log10(el / er), 10 * np.log10(el + er)

def specific(measure, text, mac, opts):
    """The number for what the macro's name says, at rest and with the macro at 1."""
    long = opts.get("long", False); cc = opts.get("cc")
    kind = L.kind_of(text); tn = L.test_note(kind, L.name_of(text))
    res = {}
    if measure == "blipwarble":
        # a blip lasts ~0.15 s: track its strongest partial in 5 ms steps, knob at rest and at 1, and give how far
        # the macro's pitch moves away from the rest blip's own rise (rms and largest, cents)
        curves = []
        for m in (None, mac):
            sr, x = read_wav(render_var(text, m, cc=cc))
            mono = x.mean(axis=1)
            f, t, Z = signal.stft(mono[int(L.T0 * sr):int((L.T0 + 0.16) * sr)], sr, nperseg=1024, noverlap=1024 - 240)
            mag = np.abs(Z); lo = np.searchsorted(f, 100)
            pk = []
            for j in range(mag.shape[1]):
                i = lo + int(np.argmax(mag[lo:, j]))
                if 0 < i < len(f) - 1:  # parabolic peak
                    a, b, c = np.log(mag[i - 1:i + 2, j] + 1e-12)
                    d = 0.5 * (a - c) / (a - 2 * b + c) if (a - 2 * b + c) else 0
                    pk.append(f[i] + d * (f[1] - f[0]))
                else:
                    pk.append(f[i])
            curves.append(np.array(pk))
        n = min(len(curves[0]), len(curves[1]))
        dc = 1200 * np.log2(curves[1][:n] / curves[0][:n])
        return {"rest": 0.0, "one_rms_cents": float(np.sqrt(np.mean(dc ** 2))), "one_max_cents": float(np.abs(dc).max())}
    for lab, m in (("rest", None), ("one", mac)):
        if measure == "vary":
            sr, x = read_wav(render_var(text, m, hits=True, cc=cc))
            cens = []
            for i in range(10):
                h = L.held_stats(x, sr, L.T0 + 0.5 * i, L.T0 + 0.5 * i + 0.25, floor=40)
                if h:
                    cens.append(np.log2(h["cen_hz"]))
            res[lab] = float(np.std(cens)) if cens else None
            continue
        p = render_var(text, m, long=long, cc=cc)
        sr, x = read_wav(p)
        a, b = (L.T0 + 1.0, L.T0 + 19.5) if long else (L.T0 + 0.3, L.T0 + 3.95)
        if measure == "move":
            h = L.held_stats(x, sr, a, b)
            res[lab] = None if not h else {"swing_oct": h["swing_oct"], "wobble_oct": h["wobble_oct"], "lvl_wobble_db": h["lvl_wobble_db"]}
        elif measure == "pan":
            t, bal, lv = frames_lr(x, sr)
            sel = (t >= a) & (t <= b) & (lv > lv.max() - 30)
            res[lab] = float(np.percentile(bal[sel], 95) - np.percentile(bal[sel], 5))
        elif measure == "tail":
            h = L.held_stats(x, sr, L.T0 + 4.05, L.T0 + 6.5, floor=45)
            res[lab] = None if not h else h["cen_hz"]
        elif measure == "drift":
            c = L.pitch_track(x, sr, tn, a, b)
            res[lab] = None if c is None else float(np.std(c))
    return res

def hf_flags(x, sr, cut=5000, fr=64, excess=20.0):
    m = x.mean(axis=1)
    sos = signal.butter(8, cut, "hp", fs=sr, output="sos")
    h = signal.sosfilt(sos, m)
    n = len(h) // fr
    e = 10 * np.log10((h[:n * fr].reshape(n, fr) ** 2).mean(1) + 1e-20)
    tot = 10 * np.log10((m[:n * fr].reshape(n, fr) ** 2).mean(1) + 1e-20)
    k = 31
    pad = np.pad(e, k, mode="edge")
    med = np.array([np.median(pad[i:i + 2 * k + 1]) for i in range(n)])
    ex = e - med
    hits = np.nonzero((ex > excess) & (tot > -70))[0]
    return [round(i * fr / sr, 4) for i in hits]

def clicks(path):
    sr, x = read_wav(path)
    flags = hf_flags(x, sr)
    d = np.abs(np.diff(x, axis=0)).max(axis=1)
    steps = int(np.count_nonzero(d > 0.5))
    full = np.abs(x).max(axis=1) >= 0.999
    runs = int(np.count_nonzero(full[1:] & full[:-1]))
    return {"hf": flags[:10], "hf_count": len(flags), "steps": steps, "fullscale": runs, "peak_db": float(20 * np.log10(np.abs(x).max() + 1e-12))}

def sweep(text, mac, cc=None):
    kind = L.kind_of(text); tn = L.test_note(kind, L.name_of(text))
    sw = re.sub(r"\b(src|via)=macro%d\b" % mac, r"\1=expression", text)
    ramp = "0:11:0," + ",".join("%.2f:11:%d" % (0.5 + 0.05 * i, round(127 * i / 100)) for i in range(101))
    if cc:
        ramp = cc + "," + ramp
    key = hashlib.sha1((sw + ramp).encode()).hexdigest()[:14]
    out = os.path.join(W, "sweep-%s.wav" % key)
    L.render(sw, L.notes_arg([(tn, 0, 6.0, 100)]), 7.5, out, cc=ramp)
    # the same note with the knob still: what the detector finds there is the sound's own
    still = os.path.join(W, "still-%s.wav" % key)
    L.render(sw, L.notes_arg([(tn, 0, 6.0, 100)]), 7.5, still, cc=cc)
    return out, still

def run(key):
    p = PATCHES[key]
    B0 = L.blocks(ORIG)
    old = B0[key]["text"]
    new = patched_text(old, p["edits"])
    names = L.macro_names(old)
    out = {"name": key[1], "room": key[0], "file": B0[key]["file"], "edits": p["edits"], "macros": {}}
    out["rest_diff"], out["rest_total"] = at_rest(old, new)
    for mac, (measure, opts) in p["macros"].items():
        cc = opts.get("cc")
        r = {"name": names[mac - 1] if mac - 1 < len(names) else "macro%d" % mac, "measure": measure}
        r["before"] = L.macro_effect(old, mac, "orig", cc=cc)
        r["after"] = L.macro_effect(new, mac, "new", cc=cc)
        r["spec_before"] = specific(measure, old, mac, opts)
        r["spec_after"] = specific(measure, new, mac, opts)
        if opts.get("long"):
            r["long_lvl_after"] = L.momentary_max(read_wav(render_var(new, mac, long=True, cc=cc))[1], 48000) - L.momentary_max(read_wav(render_var(new, long=True, cc=cc))[1], 48000)
            r["long_lvl_before"] = L.momentary_max(read_wav(render_var(old, mac, long=True, cc=cc))[1], 48000) - L.momentary_max(read_wav(render_var(old, long=True, cc=cc))[1], 48000)
        sw, still = sweep(new, mac, cc)
        r["clicks_sweep"] = clicks(sw); r["clicks_still"] = clicks(still)
        out["macros"][str(mac)] = r
    return key, new, out

def main():
    only = sys.argv[1:]
    keys = [k for k in PATCHES if not only or k[1] in only]
    results = [run(k) for k in keys]  # renders strictly one at a time
    allres = {}
    p = os.path.join(HERE, "evalfix.json")
    if os.path.exists(p):
        allres = json.load(open(p, encoding="utf-8"))
    newblocks = {}
    B0 = L.blocks(ORIG)
    for key, new, out in results:
        allres["%s|%s" % key] = out
    for k, v in allres.items():
        room, name = k.split("|")
        if (room, name) in PATCHES:
            newblocks[(room, name)] = (B0[(room, name)]["text"], patched_text(B0[(room, name)]["text"], PATCHES[(room, name)]["edits"]))
    json.dump(allres, open(p, "w", encoding="utf-8"), indent=1, default=str)
    for key, new, out in results:
        print("== %s (%s): at rest %d of %d samples differ" % (key[1], key[0], out["rest_diff"], out["rest_total"]))
        for mac, r in out["macros"].items():
            print("   M%s %s [%s]" % (mac, r["name"], r["measure"]))
            print("      before %s" % L.fmt(r["before"]))
            print("      after  %s" % L.fmt(r["after"]))
            print("      %s: before %s  after %s" % (r["measure"], r["spec_before"], r["spec_after"]))
            if "long_lvl_after" in r:
                print("      level over 20 s: before %+.1f dB, after %+.1f dB" % (r.get("long_lvl_before", float("nan")), r["long_lvl_after"]))
            cs, cst = r["clicks_sweep"], r["clicks_still"]
            print("      sweep: hf flags %d (still %d), steps %d (still %d), full-scale %d, peak %.1f dBFS %s" % (
                cs["hf_count"], cst["hf_count"], cs["steps"], cst["steps"], cs["fullscale"], cs["peak_db"], cs["hf"][:5]))

if __name__ == "__main__":
    main()
