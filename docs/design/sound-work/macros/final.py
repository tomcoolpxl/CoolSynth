"""The final pass over patches.py: every edit applies exactly once, the at-rest proof (raw floats, the kind's phrase and a
held note with a soft re-hit), each knob measured as it is and repaired, and the crackle detector on the sweep and the
still note. Strictly one render at a time. Writes final.json and prints the figures.
usage: python -E -P final.py [names...]"""
import os, sys, json
sys.stdout.reconfigure(encoding="utf-8")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import evalfix as E
import knobmeasure as K
import detect as D
from patches import PATCHES

VARIANTS = {"sat": lambda t: t.replace("chance=0.35", "chance=1")}


def check(path):
    sr, x, bits = D.read_any(path)
    ev = D.detect(x, sr, bits)
    return len(D.faults(ev, sr)), D.summary(ev, sr)


def main():
    only = sys.argv[1:]
    B0 = L.blocks(E.ORIG)
    p = os.path.join(HERE, "final.json")
    allres = json.load(open(p, encoding="utf-8")) if os.path.exists(p) else {}
    for key, pat in PATCHES.items():
        if only and key[1] not in only:
            continue
        old = B0[key]["text"]
        assert B0[key]["file"] == pat["file"], (key, B0[key]["file"])
        new = E.patched_text(old, pat["edits"])
        d, t = E.at_rest(old, new)
        out = {"file": pat["file"], "rest_diff": d, "rest_total": t, "names_old": L.macro_names(old), "names_new": L.macro_names(new), "macros": {}}
        print("== %s (%s): at rest %d of %d samples differ" % (key[1], pat["file"], d, t), flush=True)
        for mac, (kinds, opts) in pat["macros"].items():
            o = dict(opts)
            if isinstance(o.get("variant"), str):
                o["variant"] = VARIANTS[o["variant"]]
            r = {"before": K.measure(old, mac, kinds, o), "after": K.measure(new, mac, kinds, o)}
            K.show("%s [as it is]" % key[1], mac, out["names_old"][mac - 1], r["before"])
            K.show("%s [repaired]" % key[1], mac, out["names_new"][mac - 1], r["after"])
            sw, still = E.sweep(new, mac, opts.get("cc"))
            (nf, s1), (nf0, s0) = check(sw), check(still)
            r["sweep"] = {"sweep": s1, "still": s0, "sweep_faults": nf, "still_faults": nf0}
            print("   clicks: sweep %d faults (%s) | still %d faults (%s)" % (nf, s1, nf0, s0), flush=True)
            out["macros"][str(mac)] = r
        allres["%s|%s" % key] = out
        json.dump(allres, open(p, "w", encoding="utf-8"), indent=1, default=lambda v: float(v))


if __name__ == "__main__":
    main()
