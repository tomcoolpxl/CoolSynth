"""Every macro of every drafted sound, measured again with the note starting after the macro has settled.
usage: python -E -P remeasure.py [bankdir] > remeasure.txt   (writes remeasure.json beside it)"""
import os, sys, json
from concurrent.futures import ThreadPoolExecutor
sys.stdout.reconfigure(encoding="utf-8")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L

bankdir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "orig")
tagname = os.path.basename(os.path.normpath(bankdir))
rev = os.path.join(HERE, "..", "bank-review")
verd = json.load(open(os.path.join(rev, "verdicts.json"), encoding="utf-8"))
bank = json.load(open(os.path.join(rev, "bank.json"), encoding="utf-8"))
sys.path.insert(0, rev)
from render_all import slug
drafted = [(s["room"], s["name"]) for s in bank if verd[slug(s)]["tag"] == "drafted"]
B = L.blocks(bankdir)

with ThreadPoolExecutor(8) as ex:
    list(ex.map(lambda k: L.held_note_render(B[k]["text"], tagname), drafted))
tasks = [(k, m) for k in drafted for m in L.macros_used(B[k]["text"])]
with ThreadPoolExecutor(8) as ex:
    list(ex.map(lambda km: L.held_note_render(B[km[0]]["text"], tagname, 1, km[1]), tasks))
res = {}
for k in drafted:
    t = B[k]["text"]; names = L.macro_names(t)
    print("== %s (%s)" % (k[1], k[0]))
    r = {}
    for m in L.macros_used(t):
        d = L.macro_effect(t, m, tagname)
        nm = names[m - 1] if m - 1 < len(names) else "macro%d" % m
        r[str(m)] = dict(d, name=nm)
        print("   M%d %-10s %s" % (m, nm, L.fmt(d)))
    for i, nm in enumerate(names):
        if nm not in ("-",) and (i + 1) not in L.macros_used(t):
            print("   M%d %-10s named but routes nothing" % (i + 1, nm))
    res["%s|%s" % k] = r
json.dump(res, open(os.path.join(HERE, "remeasure-%s.json" % tagname), "w", encoding="utf-8"), indent=1, default=str)
