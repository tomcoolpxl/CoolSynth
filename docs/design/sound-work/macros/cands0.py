"""Identity tests: does an added insert or envelope at its rest setting change any sample?"""
W = ("Workshop", "Basic Wavetable")
S = ("Arcade", "SCC Lead")
CANDS = [
    ("drive-mix0", *W, 2, [("voice = env2ToP1=0", "voice = env2ToP1=0\ni1 = Drive amount=0 mix=0")], [], {}),
    ("drive-amt0", *W, 2, [("voice = env2ToP1=0", "voice = env2ToP1=0\ni1 = Drive amount=0 mix=1")], [], {}),
    ("drive-mix0-routed", *W, 2, [("voice = env2ToP1=0", "voice = env2ToP1=0\ni1 = Drive amount=0 mix=0"),
                                  ("mod = src=macro2 dst=p1.drive amount=0.35",
                                   "fx = src=macro2 dst=i1.amount amount=0.6\nfx = src=macro2 dst=i1.mix amount=1")], [], {}),
    ("eq-flat", *S, 1, [("i1 = Delay time=120 feedback=0 mix=0.18", "i1 = Delay time=120 feedback=0 mix=0.18\ni2 = EQ low=0 tilt=0 high=0")], [], {}),
    ("lofi-mix0", *S, 1, [("i1 = Delay time=120 feedback=0 mix=0.18", "i1 = Delay time=120 feedback=0 mix=0.18\ni2 = LoFi wow=0 flutter=0 bits=16 rate=48000 bandwidth=1 mix=0")], [], {}),
    ("env3-added", "Studio 1982", "Prophet Brass", 3,
     [("env2 = attack=70 decay=650 sustain=0.4 release=300",
       "env2 = attack=70 decay=650 sustain=0.4 release=300\nenv3 = attack=600 decay=1 sustain=1 release=5000"),
      ("mod = src=macro3 dst=env1.time amount=0.3",
       "mod = src=macro3 dst=env1.time amount=0.3\nmod = src=macro3 dst=vca amount=-1\nmod = src=env3 dst=vca amount=1 via=macro3")], [], {}),
]
