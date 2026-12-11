"""Try candidate repairs: each candidate is the sound's line edits, measured before and after by its measures.
usage: python -E -P trial.py module [candidate-substring ...] [--rest]
The module (e.g. cands1.py) holds CANDS = [(label, room, name, mac, edits, kinds, opts), ...]; edits as patches.py
(old line -> new line; "old\\nadded" adds a line after old). --rest also runs the at-rest proof (evalfix.at_rest)."""
import os, sys, json, importlib
sys.stdout.reconfigure(encoding="utf-8")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import evalfix as E
import knobmeasure as K

B = L.blocks(os.path.join(HERE, "orig"))


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    rest = "--rest" in sys.argv
    mod = importlib.import_module(args[0])
    only = args[1:]
    seen = set()
    for label, room, name, mac, edits, kinds, opts in mod.CANDS:
        if only and not any(o in label for o in only):
            continue
        old = B[(room, name)]["text"]
        new = E.patched_text(old, edits)
        if (room, name, mac, tuple(kinds)) not in seen:
            seen.add((room, name, mac, tuple(kinds)))
            K.show("%s [as it is]" % name, mac, L.macro_names(old)[mac - 1], K.measure(old, mac, kinds, opts))
        K.show("%s [%s]" % (name, label), mac, L.macro_names(new)[mac - 1], K.measure(new, mac, kinds, opts))
        if rest:
            d, t = E.at_rest(old, new)
            print("   at rest: %d of %d samples differ" % (d, t), flush=True)


if __name__ == "__main__":
    main()
