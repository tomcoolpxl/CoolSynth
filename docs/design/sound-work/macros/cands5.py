"""Third repair candidates."""
SI = "Basement", "Siren"
SN = "mod = src=macro2 dst=p1.drive amount=0.35"
SD = "Observatory", "Shimmer Drone"
SDL = "mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4"
SG = "Night Bus", "Square Grit"
SGL = "mod = src=macro2 dst=p1.drive amount=0.3"
SGP = "p2 = Ladder cutoff=950 res=0.2 key=0.3 bass=0.7"
FM = "Night Bus", "Fizz Melody"
FMB = "b.g1 = Sample sample=violins style=sustain loop=on level=0.9"
BD = "Night Bus", "Buzz Drop"
BDE = "env2 = attack=1 decay=260 sustain=0.2 release=150"
PS = "Engine Room", "Pure Sub"
PSE = "env1 = attack=2 decay=80 sustain=1 release=60 velocity=0.3"

CANDS = [
    ("asis", "Engine Room", "808 Boom", 4, [], ["zcvib"], {"note": 48, "f0": 32.703, "until": 1.4}),
    ("si-snarl015", *SI, 2, [(SN, "fx = src=macro2 dst=i1.amount amount=0.15")], ["cmp", "hf"], {}),
    ("si-snarl025", *SI, 2, [(SN, "fx = src=macro2 dst=i1.amount amount=0.25")], ["cmp", "hf"], {}),
    ("sd-vca03", *SD, 4, [(SDL, SDL + "\nmod = src=lfo1 dst=vca amount=-0.3 curve=unipolar via=macro4")], ["cmp", "move"], {}),
    ("sd-cut03", *SD, 4, [(SDL, "mod = src=lfo1 dst=p1.cutoff amount=0.3 via=macro4")], ["cmp", "move"], {}),
    ("sg-crush", *SG, 2, [(SGP, SGP + "\np3 = Crusher bits=16 rate=48000 mix=0"),
                          (SGL, "mod = src=macro2 dst=p3.mix amount=1\nmod = src=macro2 dst=p3.rate amount=-0.45\nmod = src=macro2 dst=p3.bits amount=-0.4")],
     ["cmp", "hf", "inharm"], {}),
    ("sg-char", *SG, 2, [(SGL, "fx = src=macro2 dst=i1.character amount=0.8")], ["cmp", "hf", "inharm"], {}),
    ("sg-res", *SG, 2, [(SGL, "mod = src=macro2 dst=p2.res amount=0.5\nmod = src=macro2 dst=p1.tone amount=0.4")], ["cmp", "hf", "inharm"], {}),
    ("fm-g2copy", *FM, 4, [(FMB, FMB + "\nb.g2 = Sample sample=violins style=sustain loop=on level=0"),
                           ("b.mod = src=macro4 dst=g1.level amount=0.5", "b.mod = src=macro4 dst=g1.level amount=0.5\nb.mod = src=macro4 dst=g2.level amount=1")],
     ["layer"], {"gain": 2.0 / 0.9}),
    ("bd-scoop12", *BD, 3, [(BDE, BDE + "\nenv3 = attack=0.5 decay=120 sustain=0 release=50"),
                            ("mod = src=macro4 dst=p2.res amount=0.3", "mod = src=macro4 dst=p2.res amount=0.3\nmod = src=env3 dst=pitch amount=-0.25 via=macro3")],
     ["onset"], {"note": 60}),
    ("ps-punch12", *PS, 2, [(PSE, PSE + "\nenv3 = attack=0.5 decay=60 sustain=0 release=60 decayCurve=-0.7"),
                            ("mod = src=macro1 dst=g1.shape amount=0.3", "mod = src=macro1 dst=g1.shape amount=0.3\nmod = src=env3 dst=pitch amount=0.25 via=macro2")],
     ["onset", "cmp"], {"note": 48}),
]
