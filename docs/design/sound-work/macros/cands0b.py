"""Identity tests, processor slots: an added processor at mix 0."""
W = ("Workshop", "Basic Wavetable")
P1 = "p1 = Ladder cutoff=20000 res=0 key=0 bass=0"
CANDS = [
    ("p2-crusher-mix0", *W, 2, [(P1, P1 + "\np2 = Crusher bits=16 rate=48000 mix=0")], [], {}),
    ("p2-folder-mix0", *W, 2, [(P1, P1 + "\np2 = Folder drive=0 mix=0")], [], {}),
    ("p2-drive-mix0", *W, 2, [(P1, P1 + "\np2 = Drive drive=0 mix=0")], [], {}),
    ("p2-drive-tone-mix0", *W, 2, [(P1, P1 + "\np2 = Drive drive=0 curve=soft tone=1 mix=0")], [], {}),
]
