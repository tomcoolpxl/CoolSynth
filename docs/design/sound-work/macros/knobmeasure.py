"""What each knob's name promises, measured at rest and with the knob at 1 (note at 0.6 s, fixlab's way).

measure kinds:
  cmp       fixlab.compare only (level, brightness, times, wobble, vibrato by the old tracker)
  vib       vibrato depth (cents rms above 1.5 Hz) and rate, by the analytic-signal tracker of meas.py
  move      brightness swing over a 20 s note (evalfix.specific 'move')
  rate      the strongest modulation rate of brightness and level over a 10 s note
  echowob   pitch movement in the echoes of a short note
  blip      evalfix.specific 'blipwarble'
  hf        energy above 3 kHz against the whole, and crest factor, over the held note
  release   release time (s) after the note ends, to 40 dB down, by fixlab's note_shape
Options: variant = a function text -> text used for measuring only (both rest and one), notes/secs.
"""
import os, sys, json
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import evalfix as E
import meas as M

T0 = L.T0


def measure(text, mac, kinds, opts=None):
    opts = opts or {}
    var = opts.get("variant")
    mt = var(text) if var else text
    kind = L.kind_of(text); tn = L.test_note(kind, L.name_of(text))
    tn = opts.get("note", tn)
    res = {}
    if "cmp" in kinds:
        d = L.macro_effect(mt, mac, "km")
        res["cmp"] = L.fmt(d); res["dlvl"] = d["dlvl"]; res["dcen"] = d["dcen"]
        res["times"] = {"att": d["att"], "dec": d["dec"], "rel": d["rel"], "att_ms": d["att_ms"], "dec_s": d["dec_s"], "rel_s": d["rel_s"]}
    for k in kinds:
        if k == "cmp":
            continue
        r = {}
        for lab, m in (("rest", None), ("one", mac)):
            if k == "vib":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)])
                r[lab] = M.vibrato(x, sr, tn, T0 + 0.5, T0 + 3.9)
            elif k == "rate":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 10.0, 100)])
                r[lab] = M.mod_rate(x, sr, T0 + 1.0, T0 + 9.8)
            elif k == "move":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 20.0, 100)])
                h = L.held_stats(x, sr, T0 + 1.0, T0 + 19.5)
                r[lab] = None if not h else {"swing_oct": round(h["swing_oct"], 3), "wobble_oct": round(h["wobble_oct"], 3),
                                             "lvl_wobble_db": round(h["lvl_wobble_db"], 2)}
                r[lab + "_mmax"] = L.momentary_max(x, sr)
            elif k == "echowob":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 0.25, 100)], secs=T0 + 5.0)
                r[lab] = M.vibrato(x, sr, tn, T0 + 0.35, T0 + 3.0)
            elif k == "hf":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)])
                r[lab] = {"above3k_db": round(M.band_db(x, sr, T0 + 0.3, T0 + 3.9, 3000), 2),
                          "above1k_db": round(M.band_db(x, sr, T0 + 0.3, T0 + 3.9, 1000), 2),
                          "crest_db": round(M.crest_db(x, sr, T0 + 0.3, T0 + 3.9), 2)}
            elif k == "release":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)], secs=T0 + 9.0)
                sh = L.note_shape(x, sr, T0, T0 + 4.0, T0 + 8.9)
                r[lab] = {"release40_s": sh.get("release40_s"), "attack_ms": sh.get("attack_ms")}
        for lab, m in (("rest", None), ("one", mac)):
            if k == "release2":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)], secs=T0 + 4.0 + opts.get("tail", 8.0))
                r[lab] = {"release_s": M.release_time(x, sr, T0 + 4.0), "attack_s": M.attack_time(x, sr, T0, T0 + 4.0)}
            elif k == "attack2":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 6.0, 100)], secs=T0 + 8.0)
                r[lab] = {"attack_s": M.attack_time(x, sr, T0, T0 + 6.0)}
            elif k == "drift":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 20.0, 100)])
                r[lab] = M.slow_pitch(x, sr, tn, T0 + 2.0, T0 + 19.5, *opts.get("band", (200.0, 2500.0)))
            elif k == "vibband":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)])
                lo, hi = opts.get("band", (200.0, 2500.0))
                f0 = 440 * 2 ** ((tn - 69) / 12)
                c = M.inst_cents(x, sr, f0, T0 + opts.get("from", 0.5), T0 + 3.9, lo, hi)
                from scipy import signal as S
                hp = S.sosfiltfilt(S.butter(2, 1.5, "high", fs=100, output="sos"), c - np.median(c))
                r[lab] = {"cents_rms": float(np.std(hp))}
            elif k == "openmove":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 20.0, 100)])
                r[lab] = M.open_move(x, sr, T0 + 1.0, T0 + 19.5)
            elif k == "inharm":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)])
                r[lab] = {"offgrid_db": M.inharm(x, sr, tn, T0 + 0.02, T0 + 1.0), "late_offgrid_db": M.inharm(x, sr, tn, T0 + 1.0, T0 + 3.0)}
            elif k == "short":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)])
                r[lab] = {"cen_hz": M.centroid(x, sr, T0, T0 + opts.get("win", 0.5), floor=40),
                          "above3k_db": round(M.band_db(x, sr, T0, T0 + opts.get("win", 0.5), 3000), 2)}
            elif k == "cuts":
                notes = opts.get("notes") or [(tn, T0, 20.0, 100)]
                sr, x = M.var_render(mt, m, notes=notes)
                sr, ref = M.var_render(opts["nocut"](mt), m, notes=notes)
                r[lab] = M.cuts(x, ref, sr, T0 + 0.5, T0 + 19.5)
            elif k == "zcvib":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)])
                r[lab] = M.zc_vibrato(x, sr, opts["f0"], T0 + 0.25, T0 + opts.get("until", 1.6))
            elif k == "fired":
                notes = [(tn, T0, 20.0, 100)]
                sr, x = M.var_render(mt, m, notes=notes)
                sr, al = M.var_render(opts["all"](mt), m, notes=notes)
                sr, no = M.var_render(opts["none"](mt), m, notes=notes)
                f = M.fired(x, al, no, sr, [1.0 * k2 for k2 in range(1, 20)])
                r[lab] = {"fired": sum(f), "of": len(f)}
            elif k == "offpeak":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 4.0, 100)])
                r[lab] = {"off_peak_db": round(M.off_peak(x, sr, T0 + 0.8, T0 + 3.9), 2)}
            elif k == "rate2":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 10.0, 100)])
                r[lab] = M.mod_rate(x, sr, T0 + 1.0, T0 + 9.8)
            elif k == "echo":
                sr, x = M.var_render(mt, m, notes=[(tn, T0, 12.0, 100)])
                r[lab] = M.slow_pitch(x, sr, tn, T0 + 1.0, T0 + 11.5)
        if k == "onset":
            sr, xr = M.var_render(mt, None, notes=[(tn, T0, 1.0, 100)], secs=T0 + 2.0)
            sr, xo = M.var_render(mt, mac, notes=[(tn, T0, 1.0, 100)], secs=T0 + 2.0)
            r = M.onset_pitch(xr, xo, sr, T0, *opts.get("frange", (30.0, 600.0)))
        if k == "layer":
            # the layer the knob raises, as the difference it makes, against the whole (one render minus the rest render)
            sr, xr = M.var_render(mt, None, notes=[(tn, T0, 4.0, 100)])
            sr, xo = M.var_render(mt, mac, notes=[(tn, T0, 4.0, 100)])
            i0, i1 = int((T0 + 0.5) * sr), int((T0 + 3.9) * sr)
            d = xo[i0:i1] - xr[i0:i1]
            g = opts.get("gain", 1.0)  # the layer at rest is the difference divided by (gain - 1)
            lay = d / (g - 1.0)
            e = lambda v: 10 * np.log10((v ** 2).sum() + 1e-20)
            r = {"layer_rest_vs_whole_db": round(e(lay) - e(xr[i0:i1]), 2), "layer_one_vs_whole_db": round(e(lay * g) - e(xo[i0:i1]), 2)}
        if k == "blip":
            r = E.specific("blipwarble", mt, mac, {})
        res[k] = r
    return res


def show(name, mac, knob, res):
    print("== %s M%d %s" % (name, mac, knob), flush=True)
    for k, v in res.items():
        if k in ("dlvl", "dcen", "times"):
            continue
        print("   %-8s %s" % (k, v if isinstance(v, str) else json.dumps(v, default=lambda o: round(float(o), 3))), flush=True)
