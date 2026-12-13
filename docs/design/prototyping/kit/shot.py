#!/usr/bin/env python3
"""Screenshots of kit pages, for AI agents: python kit/shot.py PAGE.html|FOLDER [options]

Writes a PNG per page beside the page (index.html gives index.png): 1280 wide, the page's full
height, device scale 1. A folder means every .html page in it. Uses Chrome or Edge, headless,
from file://; never opens a window. Standard library only.

  --look NAME    adds ?look=NAME; the picture is then index-NAME.png
  --state K=V    adds ?K=V, any state the page's panel has (lid=closed, layer=B, tab=matrix);
                 repeatable; the picture name gets -V for each
  --scale 2      device scale (the picture is then 2560 wide)
  --out DIR      write the pictures to DIR instead of beside the pages
Set CS_BROWSER to the path of a Chrome or Edge to use that one.
"""
import argparse, os, pathlib, re, shutil, subprocess, sys, tempfile, urllib.parse

WIDTH = 1280
WAIT_MS = 15000


def find_browser():
    env = os.environ.get('CS_BROWSER')
    if env:
        return env if pathlib.Path(env).exists() or shutil.which(env) else None
    pf = [os.environ.get(k) for k in ('PROGRAMFILES', 'PROGRAMFILES(X86)', 'LOCALAPPDATA')]
    candidates = []
    for base in filter(None, pf):
        candidates += [pathlib.Path(base, 'Google/Chrome/Application/chrome.exe'),
                       pathlib.Path(base, 'Microsoft/Edge/Application/msedge.exe')]
    candidates += [pathlib.Path('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'),
                   pathlib.Path('/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge'),
                   pathlib.Path('/Applications/Chromium.app/Contents/MacOS/Chromium')]
    for c in candidates:
        if c.exists():
            return str(c)
    # installed browsers first: launcher shims on PATH can keep state between runs
    for n in ['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser', 'chrome',
              'microsoft-edge', 'microsoft-edge-stable', 'msedge']:
        p = shutil.which(n)
        if p:
            return p
    return None


def run(browser, args, profile):
    cmd = [browser, '--headless=new', '--disable-gpu', '--no-first-run', '--no-default-browser-check',
           '--hide-scrollbars', '--allow-file-access-from-files', f'--user-data-dir={profile}',
           f'--virtual-time-budget={WAIT_MS}'] + args
    return subprocess.run(cmd, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=120)


def shoot(browser, page, query, name_suffix, scale, out_dir, profile):
    url = page.resolve().as_uri() + ('?' + urllib.parse.urlencode(query) if query else '')
    m = None
    for _ in range(3):  # a slow first start can miss the wait; try again
        dom = run(browser, ['--dump-dom', f'--window-size={WIDTH},1000', url], profile).stdout
        m = re.search(r'data-cs-height="(\d+)"', dom)
        if m:
            break
    if not m:
        print(f'{page.name}: the kit did not finish (no data-cs-height); is this a kit page?', file=sys.stderr)
        return None
    height = int(m.group(1))
    target = ((out_dir or page.parent) / f'{page.stem}{name_suffix}.png').resolve()
    target.parent.mkdir(parents=True, exist_ok=True)
    target.unlink(missing_ok=True)
    run(browser, [f'--screenshot={target}', f'--window-size={WIDTH},{height}',
                  f'--force-device-scale-factor={scale}', url], profile)
    if not target.exists():
        print(f'{page.name}: the browser wrote no picture', file=sys.stderr)
        return None
    print(f'{target}  {WIDTH * scale} x {height * scale}')
    return target


def main():
    ap = argparse.ArgumentParser(description='Screenshots of kit pages.')
    ap.add_argument('target')
    ap.add_argument('--look')
    ap.add_argument('--state', action='append', default=[])
    ap.add_argument('--scale', type=int, default=1)
    ap.add_argument('--out')
    a = ap.parse_args()
    browser = find_browser()
    if not browser:
        sys.exit('shot.py: no Chrome or Edge found; install one or set CS_BROWSER to its path')
    t = pathlib.Path(a.target)
    pages = sorted(t.glob('*.html')) if t.is_dir() else [t]
    if not pages or not all(p.exists() for p in pages):
        sys.exit(f'shot.py: no page at {t}')
    query, suffix = {}, ''
    if a.look:
        query['look'] = a.look
        suffix += '-' + a.look
    for s in a.state:
        k, _, v = s.partition('=')
        query[k] = v
        suffix += '-' + v
    out_dir = pathlib.Path(a.out) if a.out else None
    profile = tempfile.mkdtemp(prefix='cs-shot-')
    try:
        ok = [shoot(browser, p, query, suffix, a.scale, out_dir, profile) for p in pages]
    finally:
        shutil.rmtree(profile, ignore_errors=True)
    sys.exit(0 if all(ok) else 1)


if __name__ == '__main__':
    main()
