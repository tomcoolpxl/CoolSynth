"""Render every factory sound for the bank review, with the copied renderer in this folder.

Per sound (one bank file of its own under sounds/, so two rooms' Kalimbas stay apart):
  phrase   the WP10 preview phrase for its kind (two bars at 120, docs/design/interface-packages/WP10-proposals.md)
  chord    the normalizer's test stimulus held 4 s: C4 Eb4 G4 C5 at velocity 100 for a poly sound, C4 alone for a mono,
           arp or chord-memory sound, the kit's downbeat (36 38 42) for a kit; also the level against the bank's target
  vel      the kind's test note at velocity 30, 80 and 127, each held 2 s, 3.5 s apart
  rest     the test note at velocity 100 held 4 s, every macro at its stored position
  mN-sweep the test note held 6 s while macro N goes 0 to 1 (0.5 s to 5.5 s): the renderer has no macro input, so every
           src=macroN and via=macroN of the sound reads the expression pedal instead, and CC 11 is ramped
  mN-one   the rest render with macro N stored at 1 (envelope times are read once per note: a sweep over a held note
           cannot show a macro that stretches them)
usage: python -E -P render_all.py [name-substring ...]
"""
import sys, os, re, json, subprocess
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
RENDER = os.path.join(HERE, "CoolSynthRender.exe")
SOUNDS = os.path.join(HERE, "sounds")
OUT = os.path.join(HERE, "renders")

E = 0.23  # an eighth note's sounding length at 120, a little detached

PHRASES = {
    "Bass": ([(36, 0.0, E), (36, .25, E), (48, .5, E), (36, .75, E), (39, 1.0, E), (39, 1.25, E), (31, 1.5, E), (34, 1.75, E),
              (36, 2.0, 2.0)], 7.0),
    "Lead": ([(60, 0, E), (63, .25, E), (67, .5, E), (72, .75, .48), (70, 1.25, .30), (67, 1.5, .30), (63, 1.75, 2.25)], 7.0),
    "Pad": ([(n, 0, 4.0, 80) for n in (48, 55, 58, 63, 67)], 9.0),
    "Keys": ([(n, 0, 1.0, 90) for n in (48, 52, 55, 59)] + [(64, 1.0, .48, 60), (67, 1.5, .48, 80), (71, 2.0, .48, 100), (72, 2.5, 1.5, 115)], 7.0),
    "Pluck & Bell": ([(n, .25 * i, .5) for i, n in enumerate((60, 67, 72, 75, 79, 75, 72, 67))] + [(60, 2.0, 2.0), (72, 2.0, 2.0)], 7.0),
    "Strings": ([(n, 0, 4.0, 70) for n in (48, 55, 63)] + [(67, 0, 2.0, 70), (68, 2.0, 1.0, 70), (67, 3.0, 1.0, 70)], 8.0),
    "Brass & Winds": ([(55, 0, .2, 110), (60, .25, .2, 110), (64, .5, 1.48, 110)] + [(n, 2.0, 2.0, 120) for n in (60, 64, 67)], 7.0),
    "Drums & Hits": ([(48, b + t, .2, v) for b in (0.0, 2.0) for t, v in ((0, 110), (.75, 70), (1.0, 110), (1.5, 90), (1.75, 120))], 6.0),
    "Arp & Sequence": ([(n, 0, 4.0) for n in (48, 51, 55, 58)], 7.0),
    "Texture & FX": ([(48, 0, 4.0)], 8.0),
}

def test_note(s):
    if s["name"] == "808 Kit":
        return 38
    k = s["kind"]
    return {"Bass": 36, "Drums & Hits": 48, "Texture & FX": 48, "Arp & Sequence": 48}.get(k, 60)

def notes_arg(notes):
    return ",".join("%d:%.3f:%.3f:%d" % (n[0], n[1], n[2], n[3] if len(n) > 3 else 100) for n in notes)

def slug(s):
    return "%s-%s" % (s["file"][:2], re.sub(r"[^a-z0-9]+", "-", s["name"].lower()).strip("-"))

def block_text(s):
    return "[%s]\n%s\n" % (s["name"], "\n".join(s["lines"]))

def mode_of(s):
    play = " ".join(l for l in s["lines"] if re.match(r"(a\.)?play\s*=", l))
    if "mode=kit" in play:
        return "kit"
    mono = "mode=mono" in play or "mode=legato" in play
    chordmem = any(re.match(r"chord\s*=", l) for l in s["lines"])
    return "single" if (mono or s["arp"] or chordmem) else "chord"

def jobs_for(s):
    sl = slug(s)
    d = os.path.join(OUT, sl)
    os.makedirs(d, exist_ok=True)
    base = os.path.join(SOUNDS, sl + ".csbank")
    open(base, "w", encoding="utf-8").write(block_text(s))
    tn = test_note(s)
    notes, secs = PHRASES[s["kind"]]
    jobs = [(base, notes_arg(notes), secs, None, os.path.join(d, "phrase.wav"))]
    m = mode_of(s)
    chord = [(36, 0, 4.0), (38, 0, 4.0), (42, 0, 4.0)] if m == "kit" else ([(60, 0, 4.0)] if m == "single" else [(n, 0, 4.0) for n in (60, 63, 67, 72)])
    jobs.append((base, notes_arg(chord), 6.5, None, os.path.join(d, "chord.wav")))
    jobs.append((base, notes_arg([(tn, 0, 2.0, 30), (tn, 3.5, 2.0, 80), (tn, 7.0, 2.0, 127)]), 10.5, None, os.path.join(d, "vel.wav")))
    jobs.append((base, notes_arg([(tn, 0, 4.0, 100)]), 6.5, None, os.path.join(d, "rest.wav")))
    ramp = "0:11:0," + ",".join("%.2f:11:%d" % (0.5 + 0.05 * i, round(127 * i / 100)) for i in range(101))
    for mac in s["macros_used"]:
        text = block_text(s)
        sw = os.path.join(SOUNDS, "%s-m%d-sweep.csbank" % (sl, mac))
        open(sw, "w", encoding="utf-8").write(re.sub(r"\b(src|via)=macro%d\b" % mac, r"\1=expression", text))
        jobs.append((sw, notes_arg([(tn, 0, 6.0, 100)]), 7.5, ramp, os.path.join(d, "m%d-sweep.wav" % mac)))
        one = os.path.join(SOUNDS, "%s-m%d-one.csbank" % (sl, mac))
        open(one, "w", encoding="utf-8").write(text + "macros = macro%d=1\n" % mac)
        jobs.append((one, notes_arg([(tn, 0, 4.0, 100)]), 6.5, None, os.path.join(d, "m%d-one.wav" % mac)))
    return jobs

def run(job):
    bank, notes, secs, cc, out = job
    if os.path.exists(out):
        return out, 0, []
    name = re.match(r"\[(.*)\]", open(bank, encoding="utf-8").readline()).group(1)
    cmd = [RENDER, "--bank", bank, "--preset", name, "--notes", notes, "--seconds", str(secs), "--out", out]
    if cc:
        cmd += ["--cc", cc]
    r = subprocess.run(cmd, capture_output=True, text=True, cwd=HERE, creationflags=0x08000000)
    errs = [l for l in (r.stderr or "").splitlines() if l.strip()]
    return out, r.returncode, errs

def main():
    only = sys.argv[1:]
    os.makedirs(SOUNDS, exist_ok=True)
    bank = json.load(open(os.path.join(HERE, "bank.json"), encoding="utf-8"))
    jobs = []
    for s in bank:
        if only and not any(o.lower() in s["name"].lower() for o in only):
            continue
        jobs += jobs_for(s)
    print(len(jobs), "renders", flush=True)
    problems = {}
    with ThreadPoolExecutor(max_workers=8) as ex:
        for i, (out, code, errs) in enumerate(ex.map(run, jobs)):
            if code != 0 or errs:
                problems[out] = {"code": code, "stderr": errs[:8]}
            if i % 100 == 0:
                print(i, flush=True)
    json.dump(problems, open(os.path.join(HERE, "render_problems.json"), "w"), indent=1)
    print("done;", len(problems), "with messages")

if __name__ == "__main__":
    main()
