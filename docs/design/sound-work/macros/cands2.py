"""The knobs as they are, by the sharper measures (no edits)."""
def tine_echo(t):  # measuring only: one clean repeat, no doubling, no reverb, the echo alone
    return (t.replace("f1 = Pitch pitch=0 spread=8 mix=0.35 window=40 character=0.2", "f1 = Pitch pitch=0 spread=8 mix=0 window=40 character=0.2")
             .replace("f2 = Delay time=352 feedback=0.35 mix=0.22", "f2 = Delay time=352 feedback=0 mix=1")
             .replace("f3 = Reverb size=0.3 damping=0.5 mix=0.12", "f3 = Reverb size=0.3 damping=0.5 mix=0"))
def fat_one(t):
    return t.replace("unison=3 detune=18", "unison=1 detune=18")
def cut_none(t):
    return t.replace("chance=0.7", "chance=0")
def sat_variant(t):
    return t.replace("chance=0.35", "chance=1")
CANDS = [
    ("asis", "Arcade", "Boss Bass", 3, [], ["release2"], {}),
    ("asis", "Basement", "Siren", 3, [], ["release2"], {"tail": 14.0}),
    ("asis", "Outrun", "Gated Pad", 4, [], ["openmove"], {}),
    ("asis", "Studio 1982", "Prophet Brass", 3, [], ["attack2", "release2"], {}),
    ("asis", "Studio 1982", "OB Strings", 3, [], ["attack2", "release2"], {}),
    ("asis", "Engine Room", "Wobble", 4, [], ["rate2"], {}),
    ("asis", "Engine Room", "Fat Analog", 4, [], ["vib"], {"variant": fat_one}),
    ("asis", "Engine Room", "808 Boom", 4, [], ["vibband"], {"band": (10.0, 120.0), "note": 48, "from": 0.3}),
    ("asis", "Night Bus", "Tine Clav", 4, [], ["echo"], {"variant": tine_echo}),
    ("asis", "Night Bus", "Cut-Up Chords", 2, [], ["cuts"], {"nocut": cut_none}),
    ("asis", "Greenhouse", "Crystal Pluck", 1, [], ["short"], {}),
    ("asis", "Main Stage", "Pluck Drop", 1, [], ["short"], {}),
    ("asis", "Main Stage", "Pluck Drop", 2, [], ["short"], {}),
    ("asis", "Clock Tower", "Ratchet Run", 1, [], ["short"], {}),
    ("asis", "Clock Tower", "Chord Trigger", 2, [], ["short"], {}),
    ("asis", "Clock Tower", "Random Walk", 1, [], ["short"], {}),
    ("asis", "Greenhouse", "Glass Bell", 2, [], ["inharm"], {}),
    ("asis", "Observatory", "Shimmer Drone", 4, [], ["drift"], {}),
    ("asis", "Observatory", "Live Shimmer", 4, [], ["rate2"], {}),
    ("asis", "Studio 1982", "Moog Bass", 4, [], ["rate2"], {}),
]
