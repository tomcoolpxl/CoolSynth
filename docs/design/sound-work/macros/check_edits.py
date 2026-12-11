"""Every patch's edits apply exactly once to its sound's block in orig/, the file matches, and the names lines read."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import evalfix as E
from patches import PATCHES
B0 = L.blocks(E.ORIG)
for key, pat in PATCHES.items():
    old = B0[key]["text"]
    new = E.patched_text(old, pat["edits"])
    print(key, B0[key]["file"] == pat["file"], L.macro_names(old), "->", L.macro_names(new))
    # each old line also once in the whole file? (the builder edits whole files)
    txt = open(os.path.join(E.ORIG, pat["file"]), encoding="utf-8").read()
    for o, n in pat["edits"]:
        c = sum(1 for ln in txt.splitlines() if ln == o)
        if c != 1:
            print("   in the whole file %d times: %r" % (c, o))
