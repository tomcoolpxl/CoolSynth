"""Measure every knob of the task as it is in orig/ (the repository's bank, copied at the start).
usage: python -E -P survey.py [name ...] > survey.txt"""
import os, sys, json
sys.stdout.reconfigure(encoding="utf-8")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fixlab as L
import knobmeasure as K

B = L.blocks(os.path.join(HERE, "orig"))


def sat_variant(t):  # measuring only: every eighth fires, so the first blip is at the note's start
    return t.replace("chance=0.35", "chance=1")


ITEMS = [
    # the eight left unrepaired, and Pure Sub's second knob
    ("Workshop", "Basic Wavetable", 2, ["cmp", "hf"], {}),
    ("Observatory", "Granular Sky", 1, ["cmp", "hf"], {}),
    ("Clock Tower", "Random Walk", 1, ["cmp", "hf"], {}),
    ("Night Bus", "Square Grit", 2, ["cmp", "hf"], {}),
    ("Observatory", "Shimmer Drone", 4, ["cmp", "move"], {}),
    ("Night Bus", "Fizz Melody", 4, ["cmp", "hf"], {}),
    ("Night Bus", "Cut-Up Chords", 2, ["cmp", "move"], {}),
    # the weak ones
    ("Arcade", "Boss Bass", 3, ["cmp", "release"], {}),
    ("Arcade", "SCC Lead", 1, ["cmp", "hf"], {}),
    ("Outrun", "Gated Pad", 4, ["cmp", "move"], {}),
    ("Observatory", "Satellite Ping", 4, ["cmp", "blip"], {"variant": sat_variant}),
    ("Observatory", "Live Shimmer", 4, ["cmp", "move"], {}),
    ("Greenhouse", "Glass Bell", 2, ["cmp", "hf"], {}),
    ("Greenhouse", "Crystal Pluck", 1, ["cmp", "hf"], {}),
    ("Basement", "Siren", 2, ["cmp", "hf"], {}),
    ("Basement", "Siren", 3, ["cmp", "release"], {}),
    ("Studio 1982", "Prophet Brass", 3, ["cmp", "release"], {}),
    ("Studio 1982", "OB Strings", 3, ["cmp", "release"], {}),
    ("Studio 1982", "Moog Bass", 4, ["cmp", "move", "rate"], {}),
    ("Main Stage", "Pluck Drop", 1, ["cmp", "hf"], {}),
    ("Main Stage", "Pluck Drop", 2, ["cmp", "hf"], {}),
    ("Engine Room", "808 Boom", 4, ["cmp", "vib"], {}),
    ("Engine Room", "Wobble", 4, ["cmp", "rate"], {}),
    ("Engine Room", "Fat Analog", 4, ["cmp", "vib"], {}),
    ("Clock Tower", "Ratchet Run", 1, ["cmp", "hf"], {}),
    ("Clock Tower", "Chord Trigger", 2, ["cmp", "hf"], {}),
    ("Night Bus", "Tine Clav", 4, ["cmp", "echowob"], {}),
    # checks of the vibrato tracker on knobs known to work
    ("Engine Room", "Pure Sub", 4, ["vib"], {}),
    ("Arcade", "SCC Lead", 4, ["vib"], {}),
]


def main():
    only = sys.argv[1:]
    out = {}
    for room, name, mac, kinds, opts in ITEMS:
        if only and name not in only:
            continue
        t = B[(room, name)]["text"]
        knob = L.macro_names(t)[mac - 1]
        r = K.measure(t, mac, kinds, opts)
        K.show(name, mac, knob, r)
        out["%s|M%d" % (name, mac)] = r
    p = os.path.join(HERE, "survey.json")
    old = json.load(open(p, encoding="utf-8")) if os.path.exists(p) else {}
    old.update(out)
    json.dump(old, open(p, "w", encoding="utf-8"), indent=1, default=str)


if __name__ == "__main__":
    main()
