"""Second repair candidates."""
def sat_variant(t):
    return t.replace("chance=0.35", "chance=1")

SI = "Basement", "Siren"
SN = "mod = src=macro2 dst=p1.drive amount=0.35"
SD = "Observatory", "Shimmer Drone"
SDL = "mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4"
GS = "Observatory", "Granular Sky"
SG = "Night Bus", "Square Grit"
SGL = "mod = src=macro2 dst=p1.drive amount=0.3"
SP = "Observatory", "Satellite Ping"
FM = "Night Bus", "Fizz Melody"
FMB = "b.g1 = Sample sample=violins style=sustain loop=on level=0.9"
BD = "Night Bus", "Buzz Drop"
BDE = "env2 = attack=1 decay=260 sustain=0.2 release=150"
PS = "Engine Room", "Pure Sub"
PSE = "env1 = attack=2 decay=80 sustain=1 release=60 velocity=0.3"

CANDS = [
    ("si-snarl05-vca05", *SI, 2, [(SN, "fx = src=macro2 dst=i1.amount amount=0.5\nmod = src=macro2 dst=vca amount=-0.5")], ["cmp", "hf"], {}),
    ("si-snarl08-vca065", *SI, 2, [(SN, "fx = src=macro2 dst=i1.amount amount=0.8\nmod = src=macro2 dst=vca amount=-0.65")], ["cmp", "hf"], {}),
    ("sd-pitch0015", *SD, 4, [(SDL, SDL + "\nmod = src=lfo1 dst=pitch amount=0.0015 via=macro4")], ["cmp", "drift", "move"], {}),
    ("sd-pitch002", *SD, 4, [(SDL, SDL + "\nmod = src=lfo1 dst=pitch amount=0.002 via=macro4")], ["cmp", "drift", "move"], {}),
    ("gs-shimmer05", *GS, 1, [("fx = src=macro3 dst=i1.size amount=0.05", "fx = src=macro3 dst=i1.size amount=0.05\nfx = src=macro1 dst=i1.shimmer amount=0.5")],
     ["cmp", "hf"], {}),
    ("gs-g2level", *GS, 1, [("mod = src=macro1 dst=p1.cutoff amount=0.12", "mod = src=macro1 dst=p1.cutoff amount=0.12\nmod = src=macro1 dst=g2.level amount=0.4")],
     ["cmp", "hf"], {}),
    ("sg-ladder05", *SG, 2, [(SGL, "mod = src=macro2 dst=p2.drive amount=0.5")], ["cmp", "hf", "inharm"], {}),
    ("sg-ladder1", *SG, 2, [(SGL, "mod = src=macro2 dst=p2.drive amount=1")], ["cmp", "hf", "inharm"], {}),
    ("sp-warble03", *SP, 4, [("mod = src=lfo1 dst=pitch amount=0.012 via=macro4", "mod = src=lfo1 dst=pitch amount=0.03 via=macro4"),
                             ("mod = src=macro4 dst=lfo1.rate amount=0.4", "mod = src=macro4 dst=lfo1.rate amount=0.6")],
     ["cmp", "blip"], {"variant": sat_variant}),
    ("sp-warble025", *SP, 4, [("mod = src=lfo1 dst=pitch amount=0.012 via=macro4", "mod = src=lfo1 dst=pitch amount=0.025 via=macro4"),
                              ("mod = src=macro4 dst=lfo1.rate amount=0.4", "mod = src=macro4 dst=lfo1.rate amount=0.5")],
     ["cmp", "blip"], {"variant": sat_variant}),
    ("fm-g2copy", *FM, 4, [(FMB, FMB + "\nb.g2 = Sample sample=violins style=sustain loop=on level=0"),
                           ("b.mod = src=macro4 dst=g1.level amount=0.5", "b.mod = src=macro4 dst=g1.level amount=0.5\nb.mod = src=macro4 dst=g2.level amount=1")],
     ["cmp", "hf"], {}),
    ("bd-scoop12", *BD, 3, [(BDE, BDE + "\nenv3 = attack=0.5 decay=120 sustain=0 release=50"),
                            ("mod = src=macro4 dst=p2.res amount=0.3", "mod = src=macro4 dst=p2.res amount=0.3\nmod = src=env3 dst=pitch amount=-0.25 via=macro3")],
     ["cmp", "blip"], {}),
    ("ps-punch12", *PS, 2, [(PSE, PSE + "\nenv3 = attack=0.5 decay=60 sustain=0 release=60 decayCurve=-0.7"),
                            ("mod = src=macro1 dst=g1.shape amount=0.3", "mod = src=macro1 dst=g1.shape amount=0.3\nmod = src=env3 dst=pitch amount=0.25 via=macro2")],
     ["cmp", "blip"], {}),
]
