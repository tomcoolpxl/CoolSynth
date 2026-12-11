"""Fourth repair candidates."""
SI = "Basement", "Siren"
SN = "mod = src=macro2 dst=p1.drive amount=0.35"
SG1 = "g1 = Off"
SD = "Observatory", "Shimmer Drone"
SDL = "mod = src=lfo1 dst=p1.cutoff amount=0.1 via=macro4"
FM = "Night Bus", "Fizz Melody"
FMB = "b.g1 = Sample sample=violins style=sustain loop=on level=0.9"
PS = "Engine Room", "Pure Sub"
PSE = "env1 = attack=2 decay=80 sustain=1 release=60 velocity=0.3"

def a_muted(t):  # measuring only: part A silent, so part B (the strings) alone
    return t.replace("g1 = VA shape=saw level=0.6", "g1 = VA shape=saw level=0").replace("g2 = VA shape=pulse pw=0.4 fine=6 level=0.45", "g2 = VA shape=pulse pw=0.4 fine=6 level=0")

G2 = [(FMB, FMB + "\nb.g2 = Sample sample=violins style=sustain loop=on level=0"),
      ("b.mod = src=macro4 dst=g1.level amount=0.5", "b.mod = src=macro4 dst=g1.level amount=0.5\nb.mod = src=macro4 dst=g2.level amount=1")]
G23 = [(FMB, FMB + "\nb.g2 = Sample sample=violins style=sustain loop=on level=0\nb.g3 = Sample sample=violins style=sustain loop=on level=0"),
       ("b.mod = src=macro4 dst=g1.level amount=0.5",
        "b.mod = src=macro4 dst=g1.level amount=0.5\nb.mod = src=macro4 dst=g2.level amount=1\nb.mod = src=macro4 dst=g3.level amount=1")]

CANDS = [
    ("si-fm-saw03", *SI, 2, [(SG1, SG1 + "\ng3 = VA shape=saw level=0"), (SN, "mod = src=macro2 dst=p1.fm amount=0.3")], ["cmp", "hf", "offpeak"], {}),
    ("si-fm-saw05", *SI, 2, [(SG1, SG1 + "\ng3 = VA shape=saw level=0"), (SN, "mod = src=macro2 dst=p1.fm amount=0.5")], ["cmp", "hf", "offpeak"], {}),
    ("si-fm-noise03", *SI, 2, [(SG1, SG1 + "\ng3 = Noise level=0"), (SN, "mod = src=macro2 dst=p1.fm amount=0.3")], ["cmp", "hf", "offpeak"], {}),
    ("sd-cut03-vca03", *SD, 4, [(SDL, "mod = src=lfo1 dst=p1.cutoff amount=0.3 via=macro4\nmod = src=lfo1 dst=vca amount=-0.3 curve=unipolar via=macro4")], ["cmp", "move"], {}),
    ("sd-vca05", *SD, 4, [(SDL, SDL + "\nmod = src=lfo1 dst=vca amount=-0.5 curve=unipolar via=macro4")], ["cmp", "move"], {}),
    ("fm-asis-solo", *FM, 4, [], ["cmp"], {"variant": a_muted}),
    ("fm-g2copy-solo", *FM, 4, G2, ["cmp"], {"variant": a_muted}),
    ("fm-g23copy-solo", *FM, 4, G23, ["cmp"], {"variant": a_muted}),
    ("fm-g23copy", *FM, 4, G23, ["cmp", "hf"], {}),
    ("ps-punch12-100", *PS, 2, [(PSE, PSE + "\nenv3 = attack=0.5 decay=100 sustain=0 release=60 decayCurve=-0.7"),
                                ("mod = src=macro1 dst=g1.shape amount=0.3", "mod = src=macro1 dst=g1.shape amount=0.3\nmod = src=env3 dst=pitch amount=0.25 via=macro2")],
     ["onset", "cmp"], {"note": 48}),
    ("ps-punch24-60", *PS, 2, [(PSE, PSE + "\nenv3 = attack=0.5 decay=60 sustain=0 release=60 decayCurve=-0.7"),
                               ("mod = src=macro1 dst=g1.shape amount=0.3", "mod = src=macro1 dst=g1.shape amount=0.3\nmod = src=env3 dst=pitch amount=0.5 via=macro2")],
     ["onset", "cmp"], {"note": 48}),
]
