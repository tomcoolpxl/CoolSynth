#!/usr/bin/env python3
"""The Play view at every window size (docs/design/screen.md, "The web editor in the plugin"; D724): the page fits the
window at its start and after every resize, in the web views as they differ.

Older WebKit answers an element's box without the page's zoom (before Safari 26.4), draws no text under 9 px of the
window whatever the zoom (26.5 still), and counts a svg drawn at its box's size at its width over the zoom (before 26.5).
So below a zoom of 1 the title
bar's gear left the window and the Arp window grew until the lens was a sliver. The page runs here on the stand-in synth
(link-fake.js) with its fit as inside CoolSynth, in a window of the page's shape. The window is dragged through many
sizes, quickly, and let go, smaller and larger. At the start, once it has settled, and after every drag it fails when:

    a part of the title bar is outside the window, or a click on the gear does not open Preferences;
    the page is narrower or wider than the window;
    the lens, or the column beside it, is not as wide as at full size;
    a key pressed near its top or its bottom plays another loudness than at full size;
    the page reports an error.

Once a run it also widens the Arp's picture by hand: the box that holds it must stay as wide as it was.

    python tools/window_size_check.py             the engines below, those this computer has
    --engine edge|edge-old|webkit                 only this one; again for more. edge-old is Edge answering an element's
                                                  box as the older WebKit does; the text and the svg need a real one
    --webkit PATH                                 another WebKit build's program (else the one Playwright installed:
                                                  1.55's is WebKit 26.0, with all three)
    --root PATH                                   another checkout's copy of the page (an older one, to see it fail)
    --pictures DIR                                a picture of the page after the start and after every drag

It serves the checkout on a free local port and drives the browsers headless through Playwright.
Exit code 0 when every engine run passes, 1 on a fault or when no engine could run.
"""
import argparse
import functools
import http.server
import os
import sys
import threading

from playwright.sync_api import Error, sync_playwright

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WIDE = 1280  # the page's own width (shared/editor.js)
START = 0.75
DRAGS = [0.5, 1.25, 0.88, 0.62, 1.0, 0.75]  # each drag's last size, of the page's own
STEPS = 24  # the sizes on the way there

# the page's fit as inside CoolSynth: Link.live, which link.js sets false in a browser
LIVE = """(() => { let link; Object.defineProperty(window, 'Link', { configurable: true, get: () => link,
  set: (v) => { link = v; if (v) { v.live = true; const was = v.action; window.__velocities = [];
    v.action = function (name, a) { if (name === 'note.on') window.__velocities.push(a.velocity); return was.apply(this, arguments); }; } } }); })();"""
# WebKit before Safari 26.4: a box without the page's zoom (a transform stays in it), and no currentCSSZoom
OLD = """(() => { const real = Element.prototype.getBoundingClientRect;
  Element.prototype.getBoundingClientRect = function () { const r = real.call(this), z = parseFloat(document.documentElement.style.zoom) || 1;
    return new DOMRect(r.x / z, r.y / z, r.width / z, r.height / z); };
  delete Element.prototype.currentCSSZoom; })();"""

# a box in the window's px whatever the web view's boxes are in, and the page's facts, all from the body's known width
FACTS = """() => {
  const root = document.documentElement.style, z = parseFloat(root.getPropertyValue('--fit-scale')) || parseFloat(root.zoom) || 1;
  const k = z / (document.body.getBoundingClientRect().width / 1280);
  const box = (e) => { const r = e.getBoundingClientRect(); return { left: r.left * k, right: r.right * k, top: r.top * k, bottom: r.bottom * k }; };
  const q = (s) => document.querySelector(s), shown = (e) => e.getClientRects().length > 0;
  const own = (s) => { const b = box(q(s)); return Math.round((b.right - b.left) / z); };
  // the title bar with the longest words it shows, whatever the stand-in's are
  const say = (s, words) => { const e = q('cs-topbar ' + s); if (e && e.textContent !== words) e.textContent = words; };
  say('.cs-load', '32/32 voices \u00b7 CPU 100%'); say('.topbar-version', 'v1.0.0-rc.10');
  const bar = [...q('cs-topbar').querySelectorAll('*')].filter(shown), gear = q('cs-topbar .cs-gear'), g = box(gear);
  const x = (g.left + g.right) / 2, y = (g.top + g.bottom) / 2, hit = document.elementFromPoint(x, y);
  return { wide: innerWidth, zoom: z, page: 1280 * z, bar: Math.max(...bar.map((e) => box(e).right)),
    gear: [x, y], hit: !!hit && gear.contains(hit), lens: own('#lens'), side: own('.lens-side') }; }"""
# a white key's top and bottom as the pointer finds them, and an x that is on no black key
KEY = """() => { const key = [...document.querySelectorAll('cs-keys [data-note]')].filter((e) => e.getClientRects().length).map((e) => Number(e.dataset.note));
  const at = (x, y) => { const e = document.elementFromPoint(x, y), n = e && e.closest && e.closest('cs-keys [data-note]'); return n && n.dataset.note; };
  if (!key.length) return null;
  for (let x = Math.round(innerWidth / 2); x < innerWidth; x += 1) {
    let foot = innerHeight - 1; while (foot > innerHeight * 0.9 && !at(x, foot)) foot -= 1;
    const low = at(x, foot); if (!low) continue;
    let top = foot, bottom = foot;
    while (at(x, top - 0.5) === low) top -= 0.5;
    while (bottom < innerHeight && at(x, bottom + 0.5) === low) bottom += 0.5;
    if (bottom - top > 20 * innerWidth / 1280 && at(x - 1, top) === low && at(x + 1, top) === low) return [x, top, bottom]; }
  return null; }"""
# the picture made far wider by hand, a frame's time for the page to answer, and the box that holds it
WIDEN = """async () => { const part = document.querySelector('#arpWindow .lane-part'), svg = part.querySelector(':scope > svg'), was = part.clientWidth;
  svg.setAttribute('width', 900); const now = part.clientWidth; svg.setAttribute('width', was); return [was, now]; }"""


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def serve(root):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=os.path.dirname(root)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, f"http://127.0.0.1:{server.server_address[1]}/{os.path.basename(root)}/src/screen/page-play/index.html"


def launch(pw, engine, webkit):
    """The browser, or None where this computer has none."""
    try:
        if engine == "webkit":
            return pw.webkit.launch(**({"executable_path": webkit} if webkit else {}))
        try:
            return pw.chromium.launch(channel="msedge")
        except Error:
            return pw.chromium.launch()
    except Error as e:
        print(f"{engine}: not run, no such browser here ({str(e).splitlines()[0]})")
        return None


def look(page, full):
    """The faults of the page as it stands."""
    f, faults = page.evaluate(FACTS), []
    if f["bar"] > f["wide"] + 0.5:
        faults.append(f"the title bar ends at {f['bar']:.0f} of {f['wide']}")
    if abs(f["page"] - f["wide"]) > f["wide"] * 0.01:
        faults.append(f"the page is {f['page']:.0f} wide in a window of {f['wide']}")
    if full and (abs(f["lens"] - full["lens"]) > 2 or abs(f["side"] - full["side"]) > 2):
        faults.append(f"the lens is {f['lens']} wide and the column beside it {f['side']}, not {full['lens']} and {full['side']}")
    if not f["hit"]:
        faults.append("the gear is not under its own place")
    else:
        page.mouse.click(*f["gear"])
        page.wait_for_timeout(150)
        if not page.evaluate("() => { const p = document.getElementById('prefs'); return !!p && !p.hidden; }"):
            faults.append("a click on the gear opened nothing")
        page.keyboard.press("Escape")
        page.wait_for_timeout(100)
    key = page.evaluate(KEY)
    if not key:
        faults.append("no key found to press")
    else:
        x, top, bottom = key
        for share in (0.1, 0.9):
            page.mouse.move(x, top + (bottom - top) * share)
            page.mouse.down()
            page.mouse.up()
        played = page.evaluate("window.__velocities.splice(0)")
        want = [20 + 107 * share for share in (0.1, 0.9)]  # keys.js velocityOf
        # two pixels' worth either way: WebKit cuts the pointer's place to a whole pixel, and finds the key up to one
        # before its box
        near = 2 * 107 / (bottom - top) + 2
        if len(played) != 2 or any(abs(p - w) > near for p, w in zip(played, want)):
            faults.append(f"a key at a tenth and at nine tenths of its length plays {played}, not {[round(w) for w in want]}")
    return faults


def run(browser, engine, url, pictures):
    ctx = browser.new_context(viewport={"width": WIDE, "height": 900}, device_scale_factor=1)
    ctx.set_default_timeout(30000)
    ctx.add_init_script(LIVE)
    if engine == "edge-old":
        ctx.add_init_script(OLD)
    errors, bad = [], 0

    def opened(width, height, tall):
        page = ctx.new_page()
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.set_viewport_size({"width": width, "height": height})
        page.goto(url + "?view=play&theme=ice&sound=3" + (f"&tall={tall}" if tall else ""))
        page.wait_for_function("document.documentElement.getAttribute('data-cs-ready') === '1' && document.querySelector('#arpWindow .lane-part > svg')")
        return page

    def say(what, faults):
        nonlocal bad
        faults = faults + ["page error: " + e for e in dict.fromkeys(errors)]
        errors.clear()
        print(f"{engine}: {what}: " + ("fits" if not faults else "; ".join(faults)), flush=True)
        bad += bool(faults)

    # the page's own height and the lens's width at full size, as the first editor on a computer measures them
    page = opened(WIDE, 900, 0)
    page.wait_for_timeout(2500)
    tall = round(page.evaluate("() => innerHeight / (parseFloat(document.documentElement.style.getPropertyValue('--fit-scale')) || parseFloat(document.documentElement.style.zoom) || 1)"))
    page.close()
    page = opened(WIDE, tall, tall)
    page.wait_for_timeout(1500)
    full = page.evaluate(FACTS)
    was, now = page.evaluate(WIDEN)
    page.close()
    errors.clear()
    print(f"{engine} {browser.version}: the page is {WIDE} by {tall}, the lens {full['lens']} wide, the column beside it {full['side']}")
    if now != was:
        say("the Arp's picture made wider by hand", [f"its box went from {was} to {now}"])
    size = lambda share: (round(WIDE * share), round(tall * share))

    page = opened(*size(START), tall)
    page.wait_for_timeout(300)
    say(f"at its start, {START:.0%}", look(page, full))
    page.wait_for_timeout(2500)
    say(f"settled, {START:.0%}", look(page, full))
    at = START
    for i, to in enumerate([None] + DRAGS):
        if to is not None:
            for step in range(1, STEPS + 1):
                w, h = size(at + (to - at) * step / STEPS)
                page.set_viewport_size({"width": w, "height": h})
            page.wait_for_timeout(1500)
            say(f"dragged from {at:.0%} to {to:.0%}", look(page, full))
            at = to
        if pictures:
            page.mouse.move(1, 1)
            page.screenshot(path=os.path.join(pictures, f"{engine}-{browser.version}-{i}-{at:.0%}".replace("%", "") + ".png"))
    ctx.close()
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--root", default=ROOT)
    ap.add_argument("--engine", action="append", choices=["edge", "edge-old", "webkit"])
    ap.add_argument("--webkit")
    ap.add_argument("--pictures")
    args = ap.parse_args()
    if args.pictures:
        os.makedirs(args.pictures, exist_ok=True)
    server, url = serve(os.path.abspath(args.root))
    bad = ran = 0
    with sync_playwright() as pw:
        for engine in args.engine or ["edge", "edge-old", "webkit"]:
            browser = launch(pw, engine, args.webkit)
            if browser is None:
                continue
            ran += 1
            bad += run(browser, engine, url, args.pictures)
            browser.close()
    server.shutdown()
    print(f"{ran} engine(s) run, {bad} fault(s)")
    return 1 if bad or not ran else 0


if __name__ == "__main__":
    sys.exit(main())
