"""Run the crackle detector (build/crackle/detect.py) on every repaired macro's sweep, the same note with the knob still,
and the ten page renders. A fault in a sweep that the still note does not have is the knob's.
usage: python -E -P crackcheck.py"""
import os, sys, glob, json
sys.stdout.reconfigure(encoding="utf-8")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
from patches import PATCHES
from evalfix import patched_text, sweep, ORIG
import detect as D


def check(path):
    sr, x, bits = D.read_any(path)
    ev = D.detect(x, sr, bits)
    return len(D.faults(ev, sr)), D.summary(ev, sr)


def main():
    B0 = L.blocks(ORIG)
    out = {"sweeps": {}, "ten": {}}
    for key, p in PATCHES.items():
        new = patched_text(B0[key]["text"], p["edits"])
        for mac, (measure, opts) in p["macros"].items():
            sw, still = sweep(new, mac, opts.get("cc"))
            (nf, s1), (nf0, s0) = check(sw), check(still)
            out["sweeps"]["%s M%d" % (key[1], mac)] = {"sweep": s1, "still": s0, "sweep_faults": nf, "still_faults": nf0}
            print("%-22s M%d sweep: %s | still: %s" % (key[1], mac, s1, s0), flush=True)
    for w in sorted(glob.glob(os.path.join(L.WORK, "ten-*.wav"))):
        nf, s = check(w)
        out["ten"][os.path.basename(w)] = {"summary": s, "faults": nf}
        print("%-40s %s" % (os.path.basename(w), s), flush=True)
    json.dump(out, open(os.path.join(HERE, "crackcheck.json"), "w", encoding="utf-8"), indent=1)


if __name__ == "__main__":
    main()
