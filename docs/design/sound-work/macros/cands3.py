"""First repair candidates."""
def cut_all(t):
    return t.replace("chance=0.7", "chance=1")
def cut_none(t):
    return t.replace("chance=0.7", "chance=0").replace("fx = src=macro2 dst=i1.chance amount=0.3\n", "")

PB = "Studio 1982", "Prophet Brass"
PB_E2 = "env2 = attack=70 decay=650 sustain=0.4 release=300"
PB_M1 = "mod = src=macro3 dst=env1.time amount=0.3"
PB_M2 = "mod = src=macro3 dst=env2.time amount=0.3"
OB = "Studio 1982", "OB Strings"
OB_E2 = "env2 = attack=400 decay=1500 sustain=0.6 release=900"
OB_M1 = "mod = src=macro3 dst=env1.time amount=0.25"
OB_M2 = "mod = src=macro3 dst=env2.time amount=0.25"
SI = "Basement", "Siren"
SC = "Arcade", "SCC Lead"
SC_I1 = "i1 = Delay time=120 feedback=0 mix=0.18"
GP = "Outrun", "Gated Pad"
LS = "Observatory", "Live Shimmer"
MB = "Studio 1982", "Moog Bass"
SD = "Observatory", "Shimmer Drone"
GB = "Greenhouse", "Glass Bell"
RW = "Clock Tower", "Random Walk"
CT = "Clock Tower", "Chord Trigger"

CANDS = [
    ("asis", "Engine Room", "808 Boom", 4, [], ["zcvib"], {"note": 48, "f0": 32.703}),
    ("asis", "Night Bus", "Cut-Up Chords", 2, [], ["fired"], {"all": cut_all, "none": cut_none}),

    ("pb-time06", *PB, 3, [(PB_M1, "mod = src=macro3 dst=env1.time amount=0.6"), (PB_M2, "mod = src=macro3 dst=env2.time amount=0.6")],
     ["cmp", "attack2", "release2"], {}),
    ("pb-env3", *PB, 3, [(PB_E2, PB_E2 + "\nenv3 = attack=700 decay=1 sustain=1 release=5000"),
                         (PB_M2, PB_M2 + "\nmod = src=macro3 dst=vca amount=-1\nmod = src=env3 dst=vca amount=1 via=macro3")],
     ["cmp", "attack2", "release2"], {}),
    ("ob-time05", *OB, 3, [(OB_M1, "mod = src=macro3 dst=env1.time amount=0.5"), (OB_M2, "mod = src=macro3 dst=env2.time amount=0.5")],
     ["cmp", "attack2", "release2"], {}),
    ("ob-env3", *OB, 3, [(OB_E2, OB_E2 + "\nenv3 = attack=2500 decay=1 sustain=1 release=5000"),
                         (OB_M2, OB_M2 + "\nmod = src=macro3 dst=vca amount=-1\nmod = src=env3 dst=vca amount=1 via=macro3")],
     ["cmp", "attack2", "release2"], {}),
    ("si-fade06", *SI, 3, [("mod = src=macro3 dst=env1.time amount=0.3", "mod = src=macro3 dst=env1.time amount=0.6")],
     ["cmp", "release2"], {"tail": 20.0}),
    ("si-snarl05", *SI, 2, [("mod = src=macro2 dst=p1.drive amount=0.35", "fx = src=macro2 dst=i1.amount amount=0.5")],
     ["cmp", "hf"], {}),
    ("si-snarl08", *SI, 2, [("mod = src=macro2 dst=p1.drive amount=0.35", "fx = src=macro2 dst=i1.amount amount=0.8")],
     ["cmp", "hf"], {}),
    ("scc-eq", *SC, 1, [(SC_I1, SC_I1 + "\ni2 = EQ low=0 tilt=0 high=0"),
                        ("mod = src=macro1 dst=p1.bits amount=0.4", "fx = src=macro1 dst=i2.high amount=-0.4\nfx = src=macro1 dst=i2.tilt amount=-0.3")],
     ["cmp", "hf"], {}),
    ("gp-wah025", *GP, 4, [("mod = src=glfo2 dst=p1.cutoff amount=0.12 via=macro4", "mod = src=glfo2 dst=p1.cutoff amount=0.25 via=macro4")],
     ["cmp", "openmove"], {}),
    ("ls-cut025", *LS, 4, [("mod = src=lfo1 dst=p1.cutoff amount=0.08 via=macro4", "mod = src=lfo1 dst=p1.cutoff amount=0.25 via=macro4")],
     ["cmp", "move"], {}),
    ("ls-cut025-vca", *LS, 4, [("mod = src=lfo1 dst=p1.cutoff amount=0.08 via=macro4",
                                "mod = src=lfo1 dst=p1.cutoff amount=0.25 via=macro4\nmod = src=lfo1 dst=vca amount=-0.3 curve=unipolar via=macro4")],
     ["cmp", "move"], {}),
    ("mb-wob015", *MB, 4, [("mod = src=lfo1 dst=p1.cutoff amount=0.06 via=macro4", "mod = src=lfo1 dst=p1.cutoff amount=0.15 via=macro4")],
     ["cmp", "rate2", "move"], {}),
    ("mb-wob02", *MB, 4, [("mod = src=lfo1 dst=p1.cutoff amount=0.06 via=macro4", "mod = src=lfo1 dst=p1.cutoff amount=0.2 via=macro4")],
     ["cmp", "rate2", "move"], {}),
    ("sd-pitch003", *SD, 4, [("mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4",
                              "mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4\nmod = src=lfo1 dst=pitch amount=0.003 via=macro4")],
     ["cmp", "drift"], {}),
    ("sd-pitch005", *SD, 4, [("mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4",
                              "mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4\nmod = src=lfo1 dst=pitch amount=0.005 via=macro4")],
     ["cmp", "drift"], {}),
    ("gb-ratio0166", *GB, 2, [("mod = src=macro2 dst=g2.feedback amount=0.25",
                               "mod = src=macro2 dst=g2.feedback amount=0.25\nmod = src=macro2 dst=g1.ratio amount=0.0166")],
     ["cmp", "inharm"], {}),
    ("gb-ratio025", *GB, 2, [("mod = src=macro2 dst=g2.feedback amount=0.25",
                              "mod = src=macro2 dst=g2.feedback amount=0.25\nmod = src=macro2 dst=g1.ratio amount=0.025")],
     ["cmp", "inharm"], {}),
    ("rw-shape015", *RW, 1, [("mod = src=macro1 dst=p1.cutoff amount=0.1", "mod = src=macro1 dst=p1.cutoff amount=0.1\nmod = src=macro1 dst=g1.shape amount=0.15")],
     ["cmp", "short"], {}),
    ("rw-shape025", *RW, 1, [("mod = src=macro1 dst=p1.cutoff amount=0.1", "mod = src=macro1 dst=p1.cutoff amount=0.1\nmod = src=macro1 dst=g1.shape amount=0.25")],
     ["cmp", "short"], {}),
    ("ct-res035", *CT, 2, [("mod = src=macro2 dst=p1.res amount=0.15", "mod = src=macro2 dst=p1.res amount=0.35")],
     ["cmp", "short"], {}),
]
