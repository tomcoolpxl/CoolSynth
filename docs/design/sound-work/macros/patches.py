"""Macro repairs of 2026-12-06 (build/sound-work/macros), as line edits on the factory bank's text as it is in
resources/presets/ (copied to orig/ at the start). Same form as build/bank-fixes/patches.py:

(room, name): {"file": the bank file the sound lives in,
               "edits": [(old line, new line)]   -- the line is replaced; "old\\nadded" keeps old and adds lines after it,
               "macros": {n: (measures, options)}}  -- what each repaired knob is measured by (knobmeasure.py)

Every old line occurs exactly once in its sound's block. A name change is an edit of the "macros = names=" line.
"""

PATCHES = {
    # ---- the eight left unrepaired by docs/research/factory-bank-fixes.md, and Pure Sub's unnamed knob ----

    ("Workshop", "Basic Wavetable"): {
        "file": "00-workshop.csbank",
        # Grit: the ladder's own drive taken to its full 24 dB, its loudness taken back by the amplifier, so the knob
        # saturates instead of only getting louder. (A Drive insert is never sample-exact at rest: see the report.)
        "edits": [("mod = src=macro2 dst=p1.drive amount=0.35",
                   "mod = src=macro2 dst=p1.drive amount=1\nmod = src=macro2 dst=vca amount=-0.6")],
        "macros": {2: (["cmp", "hf", "inharm"], {})}},

    ("Observatory", "Granular Sky"): {
        "file": "05-observatory.csbank",
        # Air: the plate's shimmer, octaves above the glass cloud, which has nothing above its filter of its own
        "edits": [("fx = src=macro3 dst=i1.size amount=0.05",
                   "fx = src=macro3 dst=i1.size amount=0.05\nfx = src=macro1 dst=i1.shimmer amount=0.5")],
        "macros": {1: (["cmp", "hf"], {})}},

    ("Clock Tower", "Random Walk"): {
        "file": "11-clock-tower.csbank",
        # Bright: the melody's triangle turns toward a saw (the filter alone had nothing to open)
        "edits": [("mod = src=macro1 dst=p1.cutoff amount=0.1",
                   "mod = src=macro1 dst=p1.cutoff amount=0.1\nmod = src=macro1 dst=g1.shape amount=0.15")],
        "macros": {1: (["cmp", "short"], {})}},

    ("Night Bus", "Square Grit"): {
        "file": "14-night-bus.csbank",
        # Grit: a crusher after the 950 Hz ladder, silent at rest (mix 0); the drive before the ladder is already
        # clipped hard and nothing it adds gets through the filter
        "edits": [("p2 = Ladder cutoff=950 res=0.2 key=0.3 bass=0.7",
                   "p2 = Ladder cutoff=950 res=0.2 key=0.3 bass=0.7\np3 = Crusher bits=16 rate=48000 mix=0"),
                  ("mod = src=macro2 dst=p1.drive amount=0.3",
                   "mod = src=macro2 dst=p3.mix amount=1\nmod = src=macro2 dst=p3.rate amount=-0.45\nmod = src=macro2 dst=p3.bits amount=-0.4")],
        "macros": {2: (["cmp", "hf"], {})}},

    ("Observatory", "Shimmer Drone"): {
        "file": "05-observatory.csbank",
        # Waver: the drone's level wavers slowly with the filter (a pitch waver makes the shimmer plate build up 5 dB)
        "edits": [("mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4",
                   "mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4\nmod = src=lfo1 dst=vca amount=-0.5 curve=unipolar via=macro4")],
        "macros": {4: (["cmp", "move"], {})}},

    ("Night Bus", "Buzz Drop"): {
        "file": "14-night-bus.csbank",
        # Glide -> Scoop: glide time is not a destination; the knob now bends each new note up into its pitch from as
        # much as an octave below, over about 100 ms
        "edits": [("env2 = attack=1 decay=260 sustain=0.2 release=150",
                   "env2 = attack=1 decay=260 sustain=0.2 release=150\nenv3 = attack=0.5 decay=120 sustain=0 release=50"),
                  ("mod = src=macro4 dst=p2.res amount=0.3",
                   "mod = src=macro4 dst=p2.res amount=0.3\nmod = src=env3 dst=pitch amount=-0.25 via=macro3"),
                  ("macros = names=Bright,Rip,Glide,Growl", "macros = names=Bright,Rip,Scoop,Growl")],
        "macros": {3: (["cmp", "onset"], {"note": 60})}},

    ("Night Bus", "Fizz Melody"): {
        "file": "14-night-bus.csbank",
        # Strings: two silent copies of the violins on layer B's free generators come up with the knob, +10.5 dB on
        # the strings (the layer's -17 dB mix level is not a destination, and a generator's level stops at 1)
        "edits": [("b.g1 = Sample sample=violins style=sustain loop=on level=0.9",
                   "b.g1 = Sample sample=violins style=sustain loop=on level=0.9\n"
                   "b.g2 = Sample sample=violins style=sustain loop=on level=0\n"
                   "b.g3 = Sample sample=violins style=sustain loop=on level=0"),
                  ("b.mod = src=macro4 dst=g1.level amount=0.5",
                   "b.mod = src=macro4 dst=g1.level amount=0.5\nb.mod = src=macro4 dst=g2.level amount=1\nb.mod = src=macro4 dst=g3.level amount=1")],
        "macros": {4: (["cmp", "hf"], {})}},

    ("Engine Room", "Pure Sub"): {
        "file": "10-engine-room.csbank",
        # "-" -> Punch: a pitch drop from up to an octave above at each note's start, as a kick's Punch
        "edits": [("env1 = attack=2 decay=80 sustain=1 release=60 velocity=0.3",
                   "env1 = attack=2 decay=80 sustain=1 release=60 velocity=0.3\nenv3 = attack=0.5 decay=100 sustain=0 release=60 decayCurve=-0.7"),
                  ("mod = src=macro1 dst=g1.shape amount=0.3",
                   "mod = src=macro1 dst=g1.shape amount=0.3\nmod = src=env3 dst=pitch amount=0.25 via=macro2"),
                  ("# Macros (drafted 2026-11-15 for the user's review, D177): Edge, (none), Release, Vibrato",
                   "# Macros (drafted 2026-11-15 for the user's review, D177): Edge, Punch, Release, Vibrato"),
                  ("macros = names=Edge,-,Release,Vibrato", "macros = names=Edge,Punch,Release,Vibrato")],
        "macros": {2: (["cmp", "onset"], {"note": 48})}},

    # ---- the weak ones ----

    ("Arcade", "SCC Lead"): {
        "file": "03-arcade.csbank",
        # Smooth: a flat EQ the knob tilts down (the crusher's extra bits change nothing on a two-level pulse; that
        # route stays, as it still softens Grit's crushing)
        "edits": [("i1 = Delay time=120 feedback=0 mix=0.18", "i1 = Delay time=120 feedback=0 mix=0.18\ni2 = EQ low=0 tilt=0 high=0"),
                  ("mod = src=macro1 dst=p1.bits amount=0.4",
                   "mod = src=macro1 dst=p1.bits amount=0.4\nfx = src=macro1 dst=i2.high amount=-0.4\nfx = src=macro1 dst=i2.tilt amount=-0.3")],
        "macros": {1: (["cmp", "hf"], {})}},

    ("Outrun", "Gated Pad"): {
        "file": "04-outrun.csbank",
        "edits": [("mod = src=glfo2 dst=p1.cutoff amount=0.12 via=macro4", "mod = src=glfo2 dst=p1.cutoff amount=0.25 via=macro4")],
        "macros": {4: (["cmp", "openmove"], {})}},

    ("Observatory", "Satellite Ping"): {
        "file": "05-observatory.csbank",
        "edits": [("mod = src=lfo1 dst=pitch amount=0.012 via=macro4", "mod = src=lfo1 dst=pitch amount=0.03 via=macro4"),
                  ("mod = src=macro4 dst=lfo1.rate amount=0.4", "mod = src=macro4 dst=lfo1.rate amount=0.6")],
        "macros": {4: (["cmp", "blip"], {"variant": "sat"})}},

    ("Observatory", "Live Shimmer"): {
        "file": "05-observatory.csbank",
        "edits": [("mod = src=lfo1 dst=p1.cutoff amount=0.08 via=macro4", "mod = src=lfo1 dst=p1.cutoff amount=0.25 via=macro4")],
        "macros": {4: (["cmp", "move"], {})}},

    ("Greenhouse", "Glass Bell"): {
        "file": "06-greenhouse.csbank",
        # Metal: the modulator's ratio moves from 3.5 to 3.75, off the half-harmonic grid, so the partials turn inharmonic
        "edits": [("mod = src=macro2 dst=g2.feedback amount=0.25",
                   "mod = src=macro2 dst=g2.feedback amount=0.25\nmod = src=macro2 dst=g1.ratio amount=0.0166")],
        "macros": {2: (["cmp", "inharm"], {})}},

    ("Basement", "Siren"): {
        "file": "07-basement.csbank",
        # Snarl: a silent saw in generator 3 shakes the singing ladder's cutoff at audio rate (the ladder's drive has no
        # input to drive: the filter sings from its own noise floor)
        "edits": [("g1 = Off", "g1 = Off\ng3 = VA shape=saw level=0"),
                  ("mod = src=macro2 dst=p1.drive amount=0.35", "mod = src=macro2 dst=p1.fm amount=0.5"),
                  ("mod = src=macro3 dst=env1.time amount=0.3", "mod = src=macro3 dst=env1.time amount=0.6")],
        "macros": {2: (["cmp", "hf", "offpeak"], {}), 3: (["cmp", "release2"], {"tail": 20.0})}},

    ("Studio 1982", "Prophet Brass"): {
        "file": "08-studio-1982.csbank",
        # Swell: a third envelope (0.7 s rise) takes over the amplifier as the knob goes up; the release stays brassy
        "edits": [("env2 = attack=70 decay=650 sustain=0.4 release=300",
                   "env2 = attack=70 decay=650 sustain=0.4 release=300\nenv3 = attack=700 decay=1 sustain=1 release=5000"),
                  ("mod = src=macro3 dst=env2.time amount=0.3",
                   "mod = src=macro3 dst=env2.time amount=0.3\nmod = src=macro3 dst=vca amount=-1\nmod = src=env3 dst=vca amount=1 via=macro3")],
        "macros": {3: (["cmp", "attack2", "release2"], {})}},

    ("Studio 1982", "OB Strings"): {
        "file": "08-studio-1982.csbank",
        "edits": [("mod = src=macro3 dst=env1.time amount=0.25", "mod = src=macro3 dst=env1.time amount=0.5"),
                  ("mod = src=macro3 dst=env2.time amount=0.25", "mod = src=macro3 dst=env2.time amount=0.5")],
        "macros": {3: (["cmp", "attack2", "release2"], {})}},

    ("Studio 1982", "Moog Bass"): {
        "file": "08-studio-1982.csbank",
        "edits": [("mod = src=lfo1 dst=p1.cutoff amount=0.06 via=macro4", "mod = src=lfo1 dst=p1.cutoff amount=0.2 via=macro4")],
        "macros": {4: (["cmp", "move", "rate2"], {})}},

    ("Clock Tower", "Chord Trigger"): {
        "file": "11-clock-tower.csbank",
        "edits": [("mod = src=macro2 dst=p1.res amount=0.15", "mod = src=macro2 dst=p1.res amount=0.35")],
        "macros": {2: (["cmp", "short"], {})}},
}
