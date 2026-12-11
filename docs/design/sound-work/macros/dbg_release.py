"""Debug: level every 10 ms after the note ends, rest against a macro at 1. usage: dbg_release.py room name mac [value]"""
import os, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import meas as M

room, name, mac = sys.argv[1], sys.argv[2], int(sys.argv[3])
val = float(sys.argv[4]) if len(sys.argv) > 4 else 1.0
B = L.blocks(os.path.join(HERE, "orig"))
t = B[(room, name)]["text"]
tn = L.test_note(L.kind_of(t), name)
for lab, m in (("rest", None), ("one", mac)):
    sr, x = M.var_render(t, m, val, notes=[(tn, 0.6, 2.0, 100)], secs=6.0)
    mono = x.mean(1)
    w = int(0.005 * sr)
    out = []
    for k in range(-5, 120, 5):
        i = int((2.6 + k / 100) * sr)
        out.append("%d:%.0f" % (k * 10, 20 * np.log10(np.sqrt((mono[i:i + w] ** 2).mean()) + 1e-9)))
    print(lab, " ".join(out))
