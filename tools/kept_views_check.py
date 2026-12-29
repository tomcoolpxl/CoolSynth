#!/usr/bin/env python3
"""The kept views' check (docs/design/screen.md, "The Synth view page"): a view or layer shown again equals a fresh page.

The page keeps each view and layer it has shown (a switch draws nothing again). This check loads the page on the
stand-in synth (link-fake.js) for each of its 8 sounds, switches views and layers many times, then shows each view
(Play, Synth, Matrix) in each layer and compares it with a fresh page brought to the same view and layer: the shown
cards with their lane, size, knobs, picture, width and every shown setting's value, and the Mods lane's tiles.
A layer B the switches added ("+ Layer B" adds one) is added to the fresh page by the same action first, so both
show the same sound.

    python tools/kept_views_check.py              every sound
    python tools/kept_views_check.py 5 7          some sounds
    --switches N                                  the switches before the comparison (27)

It serves the checkout itself on a free local port and drives a headless Edge (or Chromium) through Playwright
(pip install playwright). Exit code 0 when every view equals its fresh page, 1 otherwise, each difference printed.
"""
import argparse
import functools
import http.server
import os
import sys
import threading

from playwright.sync_api import sync_playwright

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SNAP = r"""() => {
  const shown = (el) => el.getClientRects().length > 0;
  const cards = [...document.querySelectorAll('cs-card')].filter(shown).map((c) => {
    const l = c.closest('cs-lane');
    const knobs = [...c.querySelectorAll('cs-knob[setting], cs-switch[setting], cs-readout[setting]')].filter(shown).map((k) => k.getAttribute('setting') + '=' + (k.getAttribute('text') || k.getAttribute('value') || (k.hasAttribute('on') ? 'on' : '')));
    return [(l && l.id) || '', c.getAttribute('name') || c.dataset.code || '', c.getAttribute('size') || 'normal', c.hasAttribute('wide'), c.getAttribute('knobs') || '',
            !!(c.getAttribute('path') || '').length, c.hasAttribute('off'), Math.round(c.getBoundingClientRect().width), knobs.join(' ')];
  });
  const chips = [...document.querySelectorAll('cs-chip[kind="mod"]')].filter(shown).map((c) => c.textContent + (c.hasAttribute('chosen') ? '*' : ''));
  const panel = document.querySelector('cs-panel');
  return { cards, chips, view: panel.getAttribute('view'), layer: panel.getAttribute('layer') };
}"""
VIEW = {"synth": '[part="view.editor"]', "matrix": '[part="tab.matrix"]', "play": '[part="view.play"]'}
CASES = [("synth", "A"), ("synth", "B"), ("play", "B"), ("play", "A"), ("matrix", "A"), ("matrix", "B")]
SWITCHES = ['[part="view.editor"]', '[part="tab.layerB"]', '[part="tab.matrix"]', '[part="view.play"]', '[part="tab.layerA"]',
            '[part="view.editor"]', '[part="tab.layerB"]', '[part="tab.layerA"]', '[part="view.play"]']


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def serve():
    """The checkout's parent served on a free port, so the page's paths are as the preview server's."""
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=os.path.dirname(ROOT)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, f"http://127.0.0.1:{server.server_address[1]}/{os.path.basename(ROOT)}/src/screen/page-play/index.html"


def steady(page):
    """The snapshot once two taken 400 ms apart agree (at most 20 s): the page has settled."""
    last = None
    for _ in range(50):
        now = page.evaluate(SNAP)
        if now["cards"] and now == last:
            return now
        last = now
        page.wait_for_timeout(400)
    return last


def load(ctx, url, sound):
    for _ in range(3):
        page = ctx.new_page()
        try:
            page.goto(f"{url}?sound={sound}")
            page.wait_for_function("() => window.Link && window.Play && document.querySelectorAll('cs-card').length > 0")
            page.wait_for_timeout(700)
            return page
        except Exception as err:  # a slow load: once more
            print(f"  sound {sound}: loading again ({str(err)[:60]})")
            page.close()
    raise RuntimeError(f"sound {sound}: the page did not load")


def click(page, sel):
    page.evaluate(f"() => document.querySelector('{sel}').click()")
    page.wait_for_timeout(700)


def show(page, view, layer):
    if page.evaluate("() => document.querySelector('cs-panel').getAttribute('layer')") != layer:
        click(page, f'[part="tab.layer{layer}"]')
    click(page, VIEW[view])
    return steady(page)


def fresh(ctx, url, sound, view, layer, two):
    page = load(ctx, url, sound)
    if two and page.evaluate("() => Play.state('layers')") != "two":
        page.evaluate("() => Link.act('layer.add', {}, 'Layer B')")
        page.wait_for_function("() => Play.state('layers') === 'two'")
        page.wait_for_timeout(700)
    if layer == "B":
        click(page, '[part="tab.layerB"]')
    click(page, VIEW[view])
    snap = steady(page)
    page.close()
    return snap


def differences(kept, new):
    out = []
    for a, b in zip(kept["cards"], new["cards"]):
        if a != b:
            out.append(f"    kept:  {a}\n    fresh: {b}")
    if len(kept["cards"]) != len(new["cards"]):
        out.append(f"    cards: kept {len(kept['cards'])}, fresh {len(new['cards'])}")
    for k in ("chips", "view", "layer"):
        if kept[k] != new[k]:
            out.append(f"    {k}: kept {kept[k]}, fresh {new[k]}")
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("sounds", nargs="*", type=int, default=list(range(8)))
    ap.add_argument("--switches", type=int, default=27)
    args = ap.parse_args()
    server, url = serve()
    bad = total = 0
    errors = []
    with sync_playwright() as pw:
        try:
            browser = pw.chromium.launch(channel="msedge", headless=True)
        except Exception:
            browser = pw.chromium.launch(headless=True)
        ctx = browser.new_context(viewport={"width": 1280, "height": 985}, device_scale_factor=1)
        ctx.set_default_timeout(30000)
        for sound in args.sounds:
            page = load(ctx, url, sound)
            page.on("pageerror", lambda e: errors.append(str(e)))
            for i in range(args.switches):
                page.evaluate(f"() => document.querySelector('{SWITCHES[i % len(SWITCHES)]}').click()")
                page.wait_for_timeout(250)
            two = page.evaluate("() => Play.state('layers')") == "two"
            for view, layer in CASES:
                kept, new = show(page, view, layer), fresh(ctx, url, sound, view, layer, two)
                total += 1
                found = differences(kept, new)
                print(f"sound {sound} {view} {layer}: {'same as a fresh page' if not found else 'DIFFERS'}")
                if found:
                    bad += 1
                    print("\n".join(found))
            page.close()
        browser.close()
    server.shutdown()
    print(f"{total} views, {bad} differ from a fresh page" + (f"; page errors: {errors[:3]}" if errors else ""))
    return 1 if bad or errors else 0


if __name__ == "__main__":
    sys.exit(main())
