#!/usr/bin/env python3
"""The guide's pictures (docs/guide.md, docs/guide/*.png): the page on the stand-in synth (link-fake.js), headless,
at the window's 1280 by 985 and 1x, in Ice.

    python tools/guide_pictures.py            writes docs/guide/play.png, synth.png, large-view.png, matrix.png and
                                              preferences.png

Play, Synth and the Amp Env's large view show Quill Tines, the Matrix Static Hit (four routes), Preferences its
Display section. The stand-in's version words are an old made-up number, so the version is hidden. Each picture is
reduced to 256 colours without dithering (Pillow), which keeps a flat screen's look under 400 KB. It serves the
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
QUILL_TINES, STATIC_HIT = 1, 6  # the stand-in's sounds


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
    Image.open(path).convert("RGB").quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(path, optimize=True)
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
        page = load(ctx, url, QUILL_TINES)
        shot(page, "play.png")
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
        page = load(ctx, url, STATIC_HIT)
        click(page, '[part="tab.matrix"]')
        shot(page, "matrix.png")
        page.close()
        page = load(ctx, url, QUILL_TINES, "&prefs=1")
        click(page, '[part="prefs.section.display"]')
        shot(page, "preferences.png")
        page.close()
        browser.close()
    server.shutdown()


if __name__ == "__main__":
    main()
