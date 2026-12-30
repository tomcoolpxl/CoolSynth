#!/usr/bin/env python3
"""The held knob's check (docs/design/screen.md, "The link"): a stepped knob dragged with the mouse keeps its drag.

On the stand-in synth (link-fake.js) with a note held, a knob is dragged slowly up past its top and back down, with the
values coming back while it moves; then its wheel turned up and down. It fails when the knob leaves the page during the
drag (its card made again: the Voice LFO's card, whose picture goes at S&H), when the drag does not stop on every
choice up and down in order, when a stop gets fewer pixels than the rest (the first and the last got half when a place
was rounded), when the setting stays dragging after the release, or when a wheel notch moves nothing.

    python tools/held_knob_check.py               the knobs below
    --root PATH                                   another checkout's copy of the page (an older one, to see it fail)

It serves the checkout on a free local port and drives a headless Edge (or Chromium) through Playwright.
Exit code 0 when every knob keeps its drag, 1 otherwise.
"""
import argparse
import functools
import http.server
import os
import sys
import threading

from playwright.sync_api import sync_playwright

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# (setting's end, Mods tile to choose first or "", view, what it is)
KNOBS = [("lfo1.shape", "Voice LFO 1", "synth", "a modulator card's choice"), ("pA.g1.p1", "", "synth", "a source card's choice"),
         ("arpPattern", "", "play", "the Arp row's choice"), ("pA.play.voices", "", "synth", "a count (Voices)"),
         ("pA.g1.oct", "", "synth", "Oct"), ("pA.g1.semi", "", "synth", "Semitone"),
         ("lfo1.shape", "Voice LFO 1", "large", "a large view's choice")]

# the knob in the large view where one is open, else the first shown
FIND = """(suffix) => { const big = document.getElementById('bigPicture'), shown = big && !big.hidden ? [...big.querySelectorAll('cs-knob')] : [];
  const k = [...shown, ...document.querySelectorAll('cs-knob')].find(k => (k.getAttribute('setting') || '').endsWith(suffix) && k.getClientRects().length);
  if (!k) return null; window.__k = k; const r = k.getBoundingClientRect(); return [r.x + r.width / 2, r.y + Math.min(20, r.height / 2), k.getAttribute('setting'), shown.includes(k)]; }"""
STATE = """(id) => { const k = window.__k, e = Link.get(id) || {}; return { inPage: k.isConnected, text: e.text, dragging: e.dragging || 0, choices: e.choices || [] }; }"""


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def serve(root):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=os.path.dirname(root)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, f"http://127.0.0.1:{server.server_address[1]}/{os.path.basename(root)}/src/screen/page-play/index.html"


def check(ctx, url, suffix, tile, view):
    """The faults found dragging and wheeling one knob."""
    page = ctx.new_page()
    page.goto(url + f"?view={'synth' if view == 'large' else view}&theme=ice&note=60")
    page.wait_for_function("document.documentElement.getAttribute('data-cs-ready') === '1'")
    page.wait_for_timeout(1000)
    if tile:
        page.evaluate("""(t) => { const c = [...document.querySelectorAll('cs-chip[kind="mod"]')].find(c => c.textContent.trim() === t); if (c) c.click(); }""", tile)
        page.wait_for_timeout(600)
    if view == "large":
        # the LFO's large view, as a click on its card's picture opens it (it closes when the picture goes: S&H)
        page.evaluate("""() => BigPicture.open('pA.mod.lfo1.large', null)""")
        page.wait_for_timeout(800)
    found = page.evaluate(FIND, suffix)
    if not found:
        page.close()
        return [f"no knob {suffix}"]
    x, y, sid, inLarge = found
    if (view == "large") != inLarge:
        page.close()
        return ["no large view with the knob" if view == "large" else "a large view open"]
    choices = page.evaluate(STATE, sid)["choices"]
    faults, seq, runs, cur, start, left = [], [], [], None, 0, False
    page.mouse.move(x, y)
    page.mouse.down()
    top = max(400, 18 * len(choices) + 40)
    ups, downs = list(range(2, top + 1, 2)), list(range(top - 2, -1, -2))
    for i, dy in enumerate(ups + downs):
        page.mouse.move(x, y - dy)
        page.wait_for_timeout(16)
        s = page.evaluate(STATE, sid)
        left = left or not s["inPage"]
        if not seq or seq[-1] != s["text"]:
            seq.append(s["text"])
        if i < len(ups) and s["text"] != cur:
            if cur is not None:
                runs.append(dy - start)
            cur, start = s["text"], dy
    page.mouse.up()
    page.wait_for_timeout(300)
    after = page.evaluate(STATE, sid)
    # up from where it was to the last, then down to the first: the travel past the top is not kept, as a slider's
    at = choices.index(seq[0]) if seq and seq[0] in choices else 0
    want = choices[at:] + choices[:-1][::-1]
    if left:
        faults.append("the knob left the page during the drag")
    if seq != want:
        faults.append("the drag stopped on " + " > ".join(map(str, seq)))
    middle = runs[1:]  # the press starts inside the first stop
    if middle and min(middle) < max(middle) - 4:
        faults.append(f"uneven stops: {runs} px")
    if after["dragging"]:
        faults.append("still dragging after the release")
    # the wheel: one notch at a time up to the top and back, each a stop of its own (not in the LFO's large view: it
    # closes at S&H, whose shape has no picture, once nothing holds it)
    if not left and view != "large":
        wheeled = []
        page.mouse.move(x, y)
        for i in range(2 * len(choices)):
            page.mouse.wheel(0, -100 if i < len(choices) else 100)
            page.wait_for_timeout(50)
            t = page.evaluate(STATE, sid)["text"]
            if not wheeled or wheeled[-1] != t:
                wheeled.append(t)
        if len(set(wheeled)) < len(choices):
            faults.append("the wheel reached " + " > ".join(map(str, wheeled)))
        # the capture lost mid-drag (let go outside the window): the release lands elsewhere, and a pointer passing
        # over the knob after, its button up, must move nothing
        page.mouse.move(x, y)
        page.mouse.down()
        page.mouse.move(x, y - 30)
        page.evaluate("() => { try { window.__k.releasePointerCapture(1); } catch (_) {} }")
        page.mouse.move(x + 300, y - 30)
        page.mouse.up()
        page.wait_for_timeout(200)
        held = page.evaluate(STATE, sid)["text"]
        for dy in range(30, -31, -3):
            page.mouse.move(x, y + dy)
            page.wait_for_timeout(16)
        page.wait_for_timeout(200)
        passed = page.evaluate(STATE, sid)
        if passed["text"] != held or passed["dragging"]:
            faults.append(f"after a lost capture a pointer passing over moved it: {held} > {passed['text']}" + (", still dragging" if passed["dragging"] else ""))
    page.close()
    return faults


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--root", default=ROOT)
    args = ap.parse_args()
    server, url = serve(os.path.abspath(args.root))
    bad = 0
    with sync_playwright() as pw:
        try:
            browser = pw.chromium.launch(channel="msedge", headless=True)
        except Exception:
            browser = pw.chromium.launch(headless=True)
        ctx = browser.new_context(viewport={"width": 1280, "height": 985}, device_scale_factor=1)
        ctx.set_default_timeout(30000)
        for suffix, tile, view, what in KNOBS:
            faults = check(ctx, url, suffix, tile, view)
            print(f"{what} ({suffix}): " + ("keeps its drag" if not faults else "; ".join(faults)))
            bad += bool(faults)
        browser.close()
    server.shutdown()
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
