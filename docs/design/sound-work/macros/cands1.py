"""Basic Wavetable Grit."""
W = ("Workshop", "Basic Wavetable")
P1 = "p1 = Ladder cutoff=20000 res=0 key=0 bass=0"
G = "mod = src=macro2 dst=p1.drive amount=0.35"
K = ["cmp", "hf", "inharm"]
CANDS = [
    ("ladder1-vca", *W, 2, [(G, "mod = src=macro2 dst=p1.drive amount=1\nmod = src=macro2 dst=vca amount=-0.6")], K, {}),
    ("ladder075-vca", *W, 2, [(G, "mod = src=macro2 dst=p1.drive amount=0.75\nmod = src=macro2 dst=vca amount=-0.45")], K, {}),
    ("crush", *W, 2, [(P1, P1 + "\np2 = Crusher bits=16 rate=48000 mix=0"),
                      (G, "mod = src=macro2 dst=p2.mix amount=1\nmod = src=macro2 dst=p2.bits amount=-0.6\nmod = src=macro2 dst=p2.rate amount=-0.4")], K, {}),
]
