#!/usr/bin/env python3
"""The guide's pictures (docs/guide.md, docs/guide/*.png): the page on the stand-in synth (link-fake.js), headless,
at the window's 1280 by 985 and 1x, in Studio, the default look.

    python tools/guide_pictures.py            writes docs/guide/play.png, synth.png, large-view.png, matrix.png and
                                              preferences.png

All show Velour Stack, a factory sound with two layers, with a chord held and its eight pinned knobs
turned; Play has the arp running, Preferences shows its Display section. The slots, routes and macros are the factory sound's,
the other knobs' values the stand-in's defaults. The stand-in's version words
are an old made-up number, so the version is hidden. The pictures are kept in full colour, compressed by Pillow (under 400 KB
each): reduced to 256 colours, Studio's greys or its small coloured parts come out in another colour. It serves the
checkout on a free local port and drives a headless Edge (or Chromium) through Playwright, as kept_views_check.py.
Look at each picture before committing it.
"""
import functools
import http.server
import os
import sys
import threading

from PIL import Image
from playwright.sync_api import sync_playwright

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "guide")
VELOUR_STACK = 7  # the stand-in's fullest sound with two layers
CHORD = "&chord=48,52,57"  # held, so the scope and the keys show it; A3 last, the 220 Hz the small scope always says
# the pinned knobs, all turned, each to its own value in per cent: Digital, Open, Breathe, Swell, Shimmer, Width, Wobble, Space
PINNED = [45, 60, 30, 20, 40, 70, 25, 50]
OUT_STAGE = '[part="lens.stage.out"]'  # the scope on the output: the stand-in's three saws run off it at the Amp


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def serve():
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=os.path.dirname(ROOT)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, f"http://127.0.0.1:{server.server_address[1]}/{os.path.basename(ROOT)}/src/screen/page-play/index.html"


def load(ctx, url, sound, extra=""):
    page = ctx.new_page()
    page.on("pageerror", lambda e: print("page error:", e))
    page.goto(f"{url}?sound={sound}{extra}")
    page.wait_for_function("() => window.Link && window.Play && document.querySelectorAll('cs-card').length > 0")
    page.evaluate("(percents) => percents.forEach((p, i) => window.Link.set('macro' + (i + 1), p / 100))", PINNED)
    page.wait_for_timeout(1500)
    return page


def click(page, sel, wait=900):
    page.evaluate(f"() => document.querySelector('{sel}').click()")
    page.wait_for_timeout(wait)


def shot(page, name):
    page.evaluate("""() => { for (const e of document.querySelectorAll('[part="version"], .prefs-version'))
                               e.style.visibility = 'hidden'; }""")
    page.wait_for_timeout(200)
    path = os.path.join(OUT, name)
    page.screenshot(path=path)
    Image.open(path).convert("RGB").save(path, optimize=True)
    look = page.evaluate("() => document.querySelector('cs-panel').getAttribute('look')")
    print(f"{name}: {os.path.getsize(path)} bytes, {look}")


def main():
    os.makedirs(OUT, exist_ok=True)
    server, url = serve()
    with sync_playwright() as pw:
        try:
            browser = pw.chromium.launch(channel="msedge", headless=True)
        except Exception:
            browser = pw.chromium.launch(headless=True)
        ctx = browser.new_context(viewport={"width": 1280, "height": 985}, device_scale_factor=1)
        ctx.set_default_timeout(30000)
        page = load(ctx, url, VELOUR_STACK, CHORD + "&arp=on")
        click(page, OUT_STAGE)
        shot(page, "play.png")
        page.close()
        page = load(ctx, url, VELOUR_STACK, CHORD)
        click(page, OUT_STAGE)
        click(page, '[part="view.editor"]')
        shot(page, "synth.png")
        opened = page.evaluate("""() => {
          const all = [...document.querySelectorAll('.view[data-view="synth"] [data-opens]')].filter((e) => e.getClientRects().length);
          const amp = all.find((e) => /amp/i.test(e.getAttribute('data-opens')));
          if (amp) amp.click();
          return !!amp;
        }""")
        if not opened:
            sys.exit("no Amp Env picture to open")
        page.wait_for_timeout(1200)
        shot(page, "large-view.png")
        page.close()
        page = load(ctx, url, VELOUR_STACK, CHORD)
        click(page, '[part="tab.matrix"]')
        shot(page, "matrix.png")
        page.close()
        page = load(ctx, url, VELOUR_STACK, CHORD + "&prefs=1")
        click(page, OUT_STAGE)
        click(page, '[part="prefs.section.display"]')
        shot(page, "preferences.png")
        page.close()
        browser.close()
    server.shutdown()


if __name__ == "__main__":
    main()
