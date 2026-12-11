"""Fizz Melody: the strings layer's loudness (part A silent) against the whole, at rest and with Strings at 1."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import evalfix as E
import meas as M
import cands6 as C
B = L.blocks(os.path.join(HERE, "orig"))
old = B[("Night Bus", "Fizz Melody")]["text"]
for lab, edits in (("as it is", []), ("one copy", C.G2), ("two copies", C.G23)):
    t = E.patched_text(old, edits)
    out = []
    for m in (None, 4):
        sr, w = M.var_render(t, m, notes=[(60, 0.6, 4.0, 100)])
        sr, s = M.var_render(C.a_muted(t), m, notes=[(60, 0.6, 4.0, 100)])
        out.append("%s: whole %.1f, strings %.1f LUFS (strings %.1f dB under)" % (
            "rest" if m is None else "at 1", L.momentary_max(w, sr), L.momentary_max(s, sr), L.momentary_max(w, sr) - L.momentary_max(s, sr)))
    print(lab, "|", "; ".join(out))
