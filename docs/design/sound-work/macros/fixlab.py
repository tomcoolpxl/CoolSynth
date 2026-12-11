"""Shared tools for the dead-knob repairs: read a bank folder's sounds, render a sound's text, measure a macro.

A macro is measured with the note starting at 0.6 s, after the stored macro value has settled, so knobs that set
envelope times (read once per note) show what they do; the bank review started its note at 0 and missed those.
"""
import os, sys, re, json, subprocess, tempfile, hashlib
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REVIEW = HERE  # the copies of bank-review's measure.py and render_all.py live here
sys.path.insert(0, HERE)
from audio import read_wav, integrated_loudness
from measure import momentary_max, note_shape, held_stats, pitch_track, detrended_std, width_corr

RENDER = os.path.join(HERE, "CoolSynthRender.exe")
ENV = dict(os.environ, COOLSYNTH_SAMPLE_MEMORY_MB="2048")
WORK = os.path.join(HERE, "work")
os.makedirs(WORK, exist_ok=True)
T0 = 0.6

def blocks(bankdir):
    """(room, name) -> {"file", "text"} for every sound in a bank folder."""
    out = {}
    for f in sorted(os.listdir(bankdir)):
        if not f.endswith(".csbank"):
            continue
        txt = open(os.path.join(bankdir, f), encoding="utf-8").read()
        for blk in re.split(r"\n(?=\[)", txt):
            m = re.match(r"\[(.*)\]", blk)
            if not m:
                continue
            room = re.search(r"^room = (.*)$", blk, re.M).group(1).strip()
            out[(room, m.group(1))] = {"file": f, "text": blk.rstrip() + "\n"}
    return out

def test_note(kind, name):
    if name == "808 Kit":
        return 38
    return {"Bass": 36, "Drums & Hits": 48, "Texture & FX": 48, "Arp & Sequence": 48}.get(kind, 60)

def kind_of(text):
    return re.search(r"^kind = (.*)$", text, re.M).group(1).strip()

def name_of(text):
    return re.match(r"\[(.*)\]", text).group(1)

def render(text, notes, secs, out, cc=None, raw=False):
    """Render a sound's text; cached by content so before and after renders of unchanged text are reused."""
    key = hashlib.sha1((text + notes + str(secs) + str(cc) + str(raw)).encode()).hexdigest()[:16]
    bank = os.path.join(WORK, key + ".csbank")
    if not os.path.exists(out):
        open(bank, "w", encoding="utf-8").write(text)
        cmd = [RENDER, "--bank", bank, "--preset", name_of(text), "--notes", notes, "--seconds", str(secs), "--out", out]
        if cc:
            cmd += ["--cc", cc]
        if raw:
            cmd += ["--raw"]
        # a sampled instrument's loading now and then stalls a render or plays it silent: try again, up to three times
        for attempt in range(3):
            try:
                r = subprocess.run(cmd, capture_output=True, text=True, cwd=HERE, creationflags=0x08000000, timeout=240, env=ENV)
            except subprocess.TimeoutExpired:
                continue
            errs = [l for l in (r.stderr or "").splitlines() if l.strip() and not l.startswith(("blocks:", "slow block"))
                    and " -> " not in l]
            if not r.returncode and not errs and os.path.exists(out):
                break
        else:
            raise RuntimeError("render failed %s after 3 tries" % name_of(text))
        if r.returncode or errs or not os.path.exists(out):
            raise RuntimeError("render failed %s: %s" % (name_of(text), errs[:3]))
    return out

def notes_arg(notes):
    return ",".join("%d:%.3f:%.3f:%d" % (n[0], n[1], n[2], n[3] if len(n) > 3 else 100) for n in notes)

def with_macro(text, mac, value):
    return text + "macros = macro%d=%g\n" % (mac, value)

def metrics(path, tn, kind, short=None):
    sr, x = read_wav(path)
    shape = note_shape(x, sr, T0, T0 + 4.0, T0 + 6.9)
    if short is None:
        short = shape.get("decay20_s") is not None and shape["decay20_s"] < 0.4
    # a short sound (a hit, a blip) is measured over its own life, not over a held window it has already left
    held = held_stats(x, sr, T0, T0 + 0.6, floor=40) if short else held_stats(x, sr, T0 + 0.3, T0 + 3.95)
    r = {"shape": shape, "held": held, "short": short,
         "mmax": momentary_max(x[int(T0 * sr):int((T0 + 4.2) * sr)], sr)}
    # A steadier attack: from the note's start until the 200 ms level first comes within 3 dB of where it holds
    # (the median of the last 1.5 s held); level swings from phasers and unison do not fool it as a peak does.
    m = 0.5 * (x[:, 0] + x[:, 1]); w = int(0.2 * sr)
    c = np.concatenate([[0], np.cumsum(m.astype(np.float64) ** 2)])
    lv = 10 * np.log10(np.maximum((c[w:] - c[:-w]) / w, 1e-20))
    i0, i1 = int(T0 * sr), int((T0 + 4.0) * sr) - w
    hold = np.median(lv[int((T0 + 2.5) * sr):i1])
    reach = np.nonzero(lv[i0:i1] >= hold - 3)[0]
    r["attack2_ms"] = None if hold < -90 or not len(reach) else 1000 * (reach[0] + w / 2) / sr
    r["vib"] = None
    if kind not in ("Arp & Sequence", "Drums & Hits"):
        c = pitch_track(x, sr, tn, T0 + 0.3, T0 + 3.9)
        r["vib"] = None if c is None else detrended_std(c, 2)
    return r

def held_note_render(text, tag, value=None, mac=None, cc=None):
    kind = kind_of(text); tn = test_note(kind, name_of(text))
    t = text if mac is None else with_macro(text, mac, value)
    key = hashlib.sha1(t.encode()).hexdigest()[:12]
    out = os.path.join(WORK, "held-%s-%s%s.wav" % (tag, key, "-cc" + hashlib.sha1(cc.encode()).hexdigest()[:6] if cc else ""))
    render(t, notes_arg([(tn, T0, 4.0, 100)]), T0 + 7.0, out, cc=cc)
    return out, tn, kind

def compare(rest, one):
    def ratio(a, b):
        return None if a is None or b is None or b <= 0.0005 else a / b
    rh, oh = rest["held"] or {}, one["held"] or {}
    rs, os_ = rest["shape"], one["shape"]
    d = {"dlvl": one["mmax"] - rest["mmax"],
         "dcen": (np.log2(oh["cen_hz"] / rh["cen_hz"]) if oh.get("cen_hz") and rh.get("cen_hz") else None),
         "dwid": (oh["width_db"] - rh["width_db"]) if "width_db" in oh and "width_db" in rh else None,
         "att": ratio(one.get("attack2_ms"), rest.get("attack2_ms")) if (rest.get("attack2_ms") or 0) > 30 else ratio(os_.get("attack_ms"), rs.get("attack_ms")),
         "dec": ratio(os_.get("decay20_s"), rs.get("decay20_s")),
         "rel": ratio(os_.get("release40_s"), rs.get("release40_s")),
         "dwob": (oh.get("wobble_oct") or 0) - (rh.get("wobble_oct") or 0),
         "dlwob": (oh.get("lvl_wobble_db") or 0) - (rh.get("lvl_wobble_db") or 0),
         "dvib": None if one["vib"] is None or rest["vib"] is None or np.isnan(one["vib"]) or np.isnan(rest["vib"]) else one["vib"] - rest["vib"],
         "rel_missing": (os_.get("release40_s") is None) != (rs.get("release40_s") is None),
         "att_ms": (rest.get("attack2_ms"), one.get("attack2_ms")), "dec_s": (rs.get("decay20_s"), os_.get("decay20_s")),
         "rel_s": (rs.get("release40_s"), os_.get("release40_s"))}
    timey = any(v is not None and (v > 1.3 or v < 0.77) for v in (d["att"], d["dec"], d["rel"])) or d["rel_missing"]
    tone = (abs(d["dlvl"]) >= 1.0 or (d["dcen"] is not None and abs(d["dcen"]) >= 0.1) or (d["dwid"] is not None and abs(d["dwid"]) >= 2)
            or abs(d["dwob"]) >= 0.03 or abs(d["dlwob"]) >= 0.6 or (d["dvib"] is not None and abs(d["dvib"]) >= 3))
    d["verdict"] = "tone" if tone else ("times only" if timey else "almost nothing")
    return d

def macro_effect(text, mac, tag, cc=None):
    rp, tn, kind = held_note_render(text, tag, cc=cc)
    op, _, _ = held_note_render(text, tag, 1, mac, cc=cc)
    r = metrics(rp, tn, kind)
    return compare(r, metrics(op, tn, kind, r["short"]))

def fmt(d):
    def n(v, f="%.2f"):
        return "-" if v is None else f % v
    return "%-14s lvl %+.1f dB, bright %s oct, width %s dB, attack x%s, decay x%s, release x%s, wobble %+.3f oct, level wobble %+.1f dB, vibrato %s c" % (
        d["verdict"], d["dlvl"], n(d["dcen"], "%+.2f"), n(d["dwid"], "%+.1f"), n(d["att"]), n(d["dec"]), n(d["rel"]),
        d["dwob"], d["dlwob"], n(d["dvib"], "%+.1f"))

def macro_names(text):
    m = re.search(r"^macros = names=(.*)$", text, re.M)
    return m.group(1).split(",") if m else []

def macros_used(text):
    return sorted({int(k) for k in re.findall(r"\b(?:src|via)=macro(\d)\b", text)})
