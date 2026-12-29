#!/usr/bin/env python3
"""The check of the designer's hand-over (docs/design/prototyping/README.md, "The check").

It reads files as text and runs nothing of the hand-over; with --shoot, after a pass, it shoots the real page with the
folder laid over it in a headless Chrome or Edge. Python 3, standard library only.

    python tools/prototype_check.py --base origin/main     the files changed between that ref and HEAD
    python tools/prototype_check.py --folder <folder>      one folder as it stands
    python tools/prototype_check.py --self-check           the kit's facts and the example folder
    --shoot DIR                                            with --base or --folder: pictures of the page into DIR

A hand-over is one folder, prototypes/<yyyy-mm-dd>-<short-name>/: mock.css (his look over the page), mock.js (clicks
the page lacks), sketch .html files, views.txt (the views to shoot), notes in .md and pictures in .png.

The pull request workflow (.github/workflows/prototype-check.yml) runs main's copy of this script, so a pull request
cannot loosen its own check. The lead runs main's copy as well before a merge.

What it refuses is listed in docs/design/prototyping/README.md under "The check"; the two lists agree.
For a folder that passes, the check lists each file with script and its number of script lines.
It is a guard, not a sandbox: code written to hide a name (window['fe' + 'tch']) is not found by reading text. The
lead reads every script the check lists before opening the folder in the page.
"""
import argparse
import functools
import http.server
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import urllib.parse

PROTO = 'docs/design/prototyping'
PROTOTYPES = PROTO + '/prototypes'
# Folders a hand-over never changes: the example is copied, the old template is history.
FIXED = {'_template', '2026-12-29-example'}
EXAMPLE = '2026-12-29-example'
# The name the page loads by mock= (src/screen/page-play/mockup.js has the same pattern).
FOLDER_NAME = re.compile(r'^\d{4}-\d{2}-\d{2}-[A-Za-z0-9]+(?:-[A-Za-z0-9]+)*$')

MB = 1024 * 1024
MAX_FILE = 3 * MB
MAX_FOLDER = 15 * MB
MAX_FILES = 60

# The files of a hand-over: these three by name, in the folder itself; sketches, notes and pictures by type.
NAMED = {'mock.css', 'mock.js', 'views.txt'}
ALLOWED_TYPES = {'.html', '.md', '.png'}
# The files a browser reads as code: these get the address, path and code checks. .md and .txt are notes for people,
# never loaded by the page, so an address written in them is plain text and allowed.
CODE_TYPES = {'.html', '.js', '.css'}
# The files that can hold script: these get the code checks.
SCRIPT_TYPES = {'.html', '.js'}
# A font comes in no way: the page has the app's fonts.
FONT = [(re.compile(r'(?i)@font-face\b'), '@font-face: the page uses the app\'s fonts, a hand-over brings none'),
        (re.compile(r'(?i)\bdata:\s*(?:font/|application/(?:x-)?font|application/vnd\.ms-fontobject)'),
         'a data: font: the page uses the app\'s fonts, a hand-over brings none')]

NEW_MIN = 8

# --- Addresses ---------------------------------------------------------------------------------------------------
# Any network scheme, anywhere in a code file, comments included: a page draws from its own folder, kit/ and facts/.
# file: counts only as an address (file:/ or file:\), so the word "file:" in a sentence is not one.
NETWORK = re.compile(r'(?i)\b(?:https?|wss?|ftp):|\bfile:(?=[/\\])|\bmailto:')
# A protocol-relative address (//host) right after an attribute's = or a string's quote. A JavaScript comment starts
# with // too, but after a space or at a line's start, not glued to a quote or an =.
PROTOCOL_RELATIVE = re.compile(r'''[="'`]//[A-Za-z0-9\[]''')
# The XML namespace names of SVG, XLink and XHTML are names, never fetched. They are allowed only as a whole quoted
# string (xmlns="...", createElementNS('...'), const SVGNS = '...') that is not where a file is named (src=, href=,
# url(), @import): there it would be an address.
W3_NAMESPACES = {
    'http://www.w3.org/2000/svg',
    'http://www.w3.org/1999/xlink',
    'http://www.w3.org/1999/xhtml',
    'http://www.w3.org/XML/1998/namespace',
    'http://www.w3.org/2000/xmlns/',
}
REF_PLACE = re.compile(r'''(?i)(?:(?<![\w-])(?:src|href|xlink:href|action|formaction|poster|background|srcset|data|'''
                       r'''ping|manifest)\s*=\s*|\burl\(\s*|@import\s+)$''')
# data: is the page's own bytes, loaded from nowhere, so a data: picture or font is allowed. A data: document or
# script is refused: it runs code the check cannot read (often base64).
DATA = re.compile(r'(?i)\bdata:\s*([a-z0-9.+-]+/[a-z0-9.+-]+)?')
DATA_SCRIPT = re.compile(r'(?i)html|xml|svg|javascript|ecmascript|jscript')

# --- Paths -------------------------------------------------------------------------------------------------------
# The places a page names a file: HTML and SVG attributes (also a script's img.src = "..."), CSS url() and @import,
# and any quoted string that climbs with ../ (a look's images, a script's paths).
ATTR_REF = re.compile(r'''(?i)(?<![\w-])(src|href|xlink:href|action|formaction|poster|background|srcset|data|ping|manifest)'''
                      r'''\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+))''')
CSS_REF = re.compile(r'''(?i)\burl\(\s*(?:"([^"]*)"|'([^']*)'|([^)\s]*))\s*\)|@import\s+(?:"([^"]*)"|'([^']*)')''')
QUOTED = re.compile(r'''"([^"\n]*)"|'([^'\n]*)'|`([^`]*)`''')
DRIVE = re.compile(r'^[A-Za-z]:')
SCHEME = re.compile(r'^([A-Za-z][A-Za-z0-9+.-]*):')

# --- Code --------------------------------------------------------------------------------------------------------
# What a page and its scripts may not do: reach outside, keep anything, or run text as code. Matched on text with word
# boundaries, comments included, in every .html, .js and .svg file.
CODE = [
    (r'\bfetch\s*\(', 'fetch(: a page loads nothing itself'),
    (r'\bXMLHttpRequest\b', 'XMLHttpRequest: a page loads nothing itself'),
    (r'\bWebSocket\b', 'WebSocket: a page opens no connection'),
    (r'\bEventSource\b', 'EventSource: a page opens no connection'),
    (r'\bsendBeacon\b', 'sendBeacon: a page sends nothing'),
    (r'\bimport\s*\(', 'import(: a page loads no module'),
    (r'''\btype\s*=\s*["']?module\b''', 'type="module": a page loads no module'),
    (r'\beval\s*\(', 'eval(: no code from text'),
    (r'\b(?:new\s+)?Function\s*\(', 'new Function: no code from text'),
    (r'''\bset(?:Timeout|Interval)\s*\(\s*["'`]''', 'setTimeout or setInterval with a string: no code from text'),
    (r'\blocalStorage\b', 'localStorage: a page keeps nothing in the browser'),
    (r'\bsessionStorage\b', 'sessionStorage: a page keeps nothing in the browser'),
    (r'\bindexedDB\b', 'indexedDB: a page keeps nothing in the browser'),
    (r'\bdocument\s*\.\s*cookie\b', 'document.cookie: a page keeps nothing in the browser'),
    (r'\bwindow\s*\.\s*open\s*\(', 'window.open: a page opens no window'),
    (r'\bserviceWorker\b', 'serviceWorker: a page runs no worker'),
    (r'\b(?:Shared)?Worker\s*\(', 'Worker(: a page runs no worker'),
    (r'\bpostMessage\b', 'postMessage: a page talks to no other window'),
    (r'(?i)<\s*iframe\b', '<iframe>: a page holds no other page'),
    (r'(?i)<\s*object\b', '<object>: a page holds no other document'),
    (r'(?i)<\s*embed\b', '<embed>: a page holds no other document'),
    (r'(?i)<\s*form\b[^>]*?(?<![\w-])action\s*=', '<form action>: a page sends nothing'),
    (r'(?i)<\s*base\b', '<base>: it moves every address of the page'),
    (r'''(?i)<\s*meta\b[^>]*?http-equiv\s*=\s*["']?\s*refresh''', '<meta refresh>: a page goes nowhere by itself'),
]
CODE = [(re.compile(p), m) for p, m in CODE]
LINK = re.compile(r'(?is)<\s*link\b([^>]*)>')
LINK_REL = re.compile(r'''(?i)(?<![\w-])rel\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+))''')
LINK_RELS_ALLOWED = {'stylesheet', 'icon', 'shortcut'}
# An SVG is a picture: no script in it at all.
SVG_SCRIPT = [(re.compile(r'(?i)<\s*script\b'), '<script> in an SVG: a picture runs nothing'),
              (re.compile(r'''(?i)(?<![\w-])on[a-z]+\s*=\s*["']'''), 'an on...= handler in an SVG: a picture runs nothing'),
              (re.compile(r'(?i)<\s*foreignObject\b'), '<foreignObject> in an SVG: a picture holds no page')]

# --- Page script, listed for the lead ------------------------------------------------------------------------------
# A page's own script: the body of a script element, and an on...= handler attribute. The handler names are the DOM's
# event families, so a state a page invents (oneshot="Off") is not taken for one.
SCRIPT_ELEMENT = re.compile(r'(?is)<\s*script\b[^>]*>(.*?)<\s*/\s*script\s*>')
HANDLER = re.compile(r'''(?i)(?<![\w-])on(?:abort|afterprint|animation[a-z]*|auxclick|before[a-z]*|blur|cancel|'''
                     r'''can[a-z]*|change|click|close|content[a-z]*|context[a-z]*|copy|cue[a-z]*|cut|dblclick|drag[a-z]*|'''
                     r'''drop|duration[a-z]*|emptied|ended|error|focus[a-z]*|formdata|fullscreen[a-z]*|'''
                     r'''gotpointercapture|hashchange|input|invalid|key[a-z]*|language[a-z]*|load[a-z]*|'''
                     r'''lostpointercapture|message[a-z]*|mouse[a-z]*|offline|online|page[a-z]*|paste|pause|play[a-z]*|'''
                     r'''pointer[a-z]*|popstate|progress|ratechange|rejection[a-z]*|reset|resize|scroll[a-z]*|search|'''
                     r'''security[a-z]*|seek[a-z]*|select[a-z]*|slotchange|stalled|storage|submit|suspend|timeupdate|'''
                     r'''toggle|touch[a-z]*|transition[a-z]*|unhandled[a-z]*|unload|volumechange|waiting|webkit[a-z]*|'''
                     r'''wheel)\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+))''')

# --- Bindings ----------------------------------------------------------------------------------------------------
def attr_pattern(name):
    return re.compile(r'''(?<![\w-])''' + name + r'''\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+))''')


SETTING_ATTR = attr_pattern('setting')
PART_ATTR = attr_pattern('part')
NEW_ATTR = attr_pattern('new')
CS_ELEMENT = re.compile(r'<\s*/?\s*(cs-[A-Za-z0-9-]+)')
KIT_DEFINE = re.compile(r'''\bdefine\(\s*'(cs-[a-z0-9-]+)'\s*,''')


def first(m, start=1):
    for g in m.groups()[start - 1:]:
        if g is not None:
            return g
    return ''


def line_of(text, index):
    return text.count('\n', 0, index) + 1


class Report:
    def __init__(self, root):
        self.root = root
        self.problems = []
        self.seen = set()
        self.scripts = []

    def name(self, path):
        try:
            return os.path.relpath(path, self.root).replace('\\', '/')
        except ValueError:  # another drive
            return path.replace('\\', '/')

    def fail(self, path, line, message):
        where = self.name(path) if path else '(the change)'
        if line:
            where += f':{line}'
        key = (where, message)
        if key not in self.seen:
            self.seen.add(key)
            self.problems.append(f'FAIL {where}: {message}')

    def script(self, path, lines):
        self.scripts.append(f'Page script: {self.name(path)}: {lines} line{"" if lines == 1 else "s"}')

    def finish(self, what):
        for p in self.problems:
            print(p)
        if self.problems:
            print(f'{what}: {len(self.problems)} problem(s).')
            return 1
        for s in self.scripts:
            print(s)
        print(f'{what}: OK.')
        return 0


class Facts:
    """The names a page may use: settings.json's ids, parts.json's names, the elements kit.js registers."""

    def __init__(self, root):
        import json
        self.root = root
        base = os.path.join(root, PROTO)
        with open(os.path.join(base, 'facts', 'settings.json'), encoding='utf-8') as f:
            self.settings = {s['id'] for s in json.load(f)['settings']}
        with open(os.path.join(base, 'facts', 'parts.json'), encoding='utf-8') as f:
            self.parts = {p['name'] for p in json.load(f)['parts']}
        with open(os.path.join(base, 'kit', 'kit.js'), encoding='utf-8') as f:
            self.elements = set(KIT_DEFINE.findall(f.read()))


def read_text(path):
    with open(path, 'rb') as f:
        return f.read().decode('utf-8', errors='replace')


def inside(path, folder):
    path, folder = os.path.normcase(os.path.abspath(path)), os.path.normcase(os.path.abspath(folder))
    return path == folder or path.startswith(folder + os.sep)


# --- The checks on one file's text --------------------------------------------------------------------------------
def check_addresses(path, text, rep):
    for m in NETWORK.finditer(text):
        url = re.match(r'[^\s"\'<>)`]*', text[m.start():]).group(0)
        if url in W3_NAMESPACES:
            quote, after = text[m.start() - 1:m.start()], text[m.start() + len(url):m.start() + len(url) + 1]
            if quote in ('"', "'") and after == quote and not REF_PLACE.search(text[max(0, m.start() - 61):m.start() - 1]):
                continue
        rep.fail(path, line_of(text, m.start()), f'a network address ({url[:60]}): a page loads nothing from outside')
    for m in PROTOCOL_RELATIVE.finditer(text):
        rep.fail(path, line_of(text, m.start()), 'a protocol-relative address (//host): a page loads nothing from outside')
    for m in DATA.finditer(text):
        mime = m.group(1) or ''
        if mime and DATA_SCRIPT.search(mime):
            rep.fail(path, line_of(text, m.start()), f'a data: address of type {mime}: it can carry script')


def check_reference(path, line, ref, folder, facts, rep):
    """A file a page names stays in its own folder, kit/ or facts/."""
    ref = ref.strip()
    if not ref or ref.startswith('#'):
        return
    if DRIVE.match(ref):
        rep.fail(path, line, f'a drive path ({ref[:60]}): a page names files beside it, in kit/ or in facts/')
        return
    scheme = SCHEME.match(ref)
    if scheme:
        name = scheme.group(1).lower()
        if name not in ('http', 'https', 'ws', 'wss', 'ftp', 'file', 'mailto', 'data'):  # those have their own lines
            rep.fail(path, line, f'an address with {name}: ({ref[:60]}): a page names files beside it, in kit/ or in facts/')
        return
    if ref.startswith(('//', '\\\\')):
        rep.fail(path, line, f'an address on another host ({ref[:60]}): a page loads nothing from outside')
        return
    if ref.startswith(('/', '\\')):
        rep.fail(path, line, f'an absolute path ({ref[:60]}): use a path relative to the page')
        return
    plain = urllib.parse.unquote(re.split(r'[?#]', ref, maxsplit=1)[0]).replace('\\', '/')
    target = os.path.normpath(os.path.join(os.path.dirname(path), plain))
    # kit/ and facts/ as the folder sees them, two levels up.
    kit, facts_dir = (os.path.join(folder, '..', '..', name) for name in ('kit', 'facts'))
    if not (inside(target, folder) or inside(target, kit) or inside(target, facts_dir)):
        rep.fail(path, line, f'a path that leaves the prototype ({ref[:60]}): only its own folder, ../../kit/ and ../../facts/')


def check_paths(path, text, folder, facts, rep):
    refs = []
    for m in ATTR_REF.finditer(text):
        value = first(m, 2)
        if m.group(1).lower() == 'srcset':
            refs += [(m.start(), part.strip().split(' ')[0]) for part in value.split(',')]
        else:
            refs.append((m.start(), value))
    for m in CSS_REF.finditer(text):
        refs.append((m.start(), first(m)))
    for m in QUOTED.finditer(text):
        value = first(m)
        if '../' in value or '..\\' in value or DRIVE.match(value):
            refs.append((m.start(), value))
    for start, ref in refs:
        check_reference(path, line_of(text, start), ref, folder, facts, rep)


def check_code(path, text, rep):
    for pattern, message in CODE:
        for m in pattern.finditer(text):
            rep.fail(path, line_of(text, m.start()), message)
    for m in LINK.finditer(text):
        rel = LINK_REL.search(m.group(1))
        words = set((first(rel) if rel else '').lower().split())
        if not words or not words <= LINK_RELS_ALLOWED:
            rep.fail(path, line_of(text, m.start()), '<link> with a rel other than stylesheet or icon')
    if path.lower().endswith('.svg'):
        for pattern, message in SVG_SCRIPT:
            for m in pattern.finditer(text):
                rep.fail(path, line_of(text, m.start()), message)


def script_lines(path, text):
    """The lines of a page's own script in one file: all of a .js file; in an .html file, the script elements' bodies
    and the on...= handlers' values. Blank lines do not count."""
    def count(code):
        return sum(1 for line in code.splitlines() if line.strip())
    if path.lower().endswith('.js'):
        return count(text)
    n = 0
    for m in SCRIPT_ELEMENT.finditer(text):
        n += count(m.group(1))
    for m in HANDLER.finditer(SCRIPT_ELEMENT.sub('', text)):
        n += max(1, count(first(m)))
    return n


def check_bindings(path, text, facts, rep):
    # The kit reads no element in an HTML comment, so neither does this; the lines keep their numbers.
    text = re.sub(r'<!--.*?-->', lambda c: '\n' * c.group(0).count('\n'), text, flags=re.S)
    for m in SETTING_ATTR.finditer(text):
        if first(m) not in facts.settings:
            rep.fail(path, line_of(text, m.start()), f'setting="{first(m)}" is not an id in facts/settings.json')
    for m in PART_ATTR.finditer(text):
        if first(m) not in facts.parts:
            rep.fail(path, line_of(text, m.start()), f'part="{first(m)}" is not a name in facts/parts.json')
    for m in NEW_ATTR.finditer(text):
        words = first(m).strip()
        if len(words) < NEW_MIN:
            rep.fail(path, line_of(text, m.start()), f'new="{words}" says too little: what it does, in at least {NEW_MIN} characters')
    for m in CS_ELEMENT.finditer(text):
        if m.group(1) not in facts.elements:
            rep.fail(path, line_of(text, m.start()), f'<{m.group(1)}> is not an element of the kit (kit/README.md lists them)')


# --- The folder ---------------------------------------------------------------------------------------------------
def page_views(root):
    """The views the page has: its data-view= names (src/screen/page-play/index.html)."""
    return re.findall(r'''class="view" data-view="([a-z]+)"''', read_text(os.path.join(root, 'src/screen/page-play/index.html')))


def check_views(path, views, rep):
    """views.txt: one view of the page per line, # a note."""
    for n, line in enumerate(read_text(path).splitlines(), 1):
        word = line.split('#', 1)[0].strip()
        if word and word not in views:
            rep.fail(path, n, f'"{word[:40]}" is not a view of the page: one of {", ".join(views)} per line')


def check_folder(folder, facts, rep, list_scripts=True):
    """Every check of one hand-over folder; with list_scripts, the files that hold script, for the lead to read."""
    files, total = [], 0
    if not FOLDER_NAME.match(os.path.basename(os.path.normpath(folder))):
        rep.fail(folder, None, 'the folder\'s name: <yyyy-mm-dd>-<short-name>, letters, digits and hyphens (the page loads no other)')
    for dirpath, dirnames, filenames in os.walk(folder):
        for d in dirnames:
            if os.path.islink(os.path.join(dirpath, d)):
                rep.fail(os.path.join(dirpath, d), None, 'a link to another folder: only plain files')
        for name in filenames:
            path = os.path.join(dirpath, name)
            if os.path.islink(path):
                rep.fail(path, None, 'a link to another file: only plain files')
                continue
            files.append(path)
            size = os.path.getsize(path)
            total += size
            rel = os.path.relpath(path, folder).replace('\\', '/')
            ext = os.path.splitext(name)[1].lower()
            if rel not in NAMED and ext not in ALLOWED_TYPES:
                rep.fail(path, None, f'a file "{rel}": only {", ".join(sorted(NAMED))} in the folder itself, and '
                                     f'{", ".join(sorted(ALLOWED_TYPES))} files (sketches, notes, pictures)')
            if size > MAX_FILE:
                rep.fail(path, None, f'{size / MB:.1f} MB: a file is at most {MAX_FILE // MB} MB')
    if total > MAX_FOLDER:
        rep.fail(folder, None, f'{total / MB:.1f} MB in all: a hand-over is at most {MAX_FOLDER // MB} MB')
    if len(files) > MAX_FILES:
        rep.fail(folder, None, f'{len(files)} files: a hand-over has at most {MAX_FILES}')
    if not any(os.path.relpath(p, folder).replace('\\', '/') in ('mock.css', 'mock.js') or p.lower().endswith('.html') for p in files):
        rep.fail(folder, None, 'nothing to show: a hand-over has a mock.css, a mock.js or a sketch (.html)')

    for path in files:
        ext = os.path.splitext(path)[1].lower()
        if os.path.relpath(path, folder).replace('\\', '/') == 'views.txt':
            check_views(path, page_views(facts.root), rep)
        if ext not in CODE_TYPES:
            continue
        text = read_text(path)
        check_addresses(path, text, rep)
        check_paths(path, text, folder, facts, rep)
        for pattern, message in FONT:
            for m in pattern.finditer(text):
                rep.fail(path, line_of(text, m.start()), message)
        if ext in SCRIPT_TYPES:
            check_code(path, text, rep)
        if ext == '.html':
            check_bindings(path, text, facts, rep)
        if list_scripts and ext in ('.html', '.js'):
            lines = script_lines(path, text)
            if lines:
                rep.script(path, lines)


# --- The three ways in --------------------------------------------------------------------------------------------
def git(root, *args):
    run = subprocess.run(['git', *args], cwd=root, capture_output=True)
    if run.returncode != 0:
        sys.exit(f'git {" ".join(args)} failed: {run.stderr.decode(errors="replace").strip()}')
    return run.stdout.decode('utf-8', errors='replace')


def check_base(root, base, facts, rep):
    """The files changed between the base and HEAD lie in one new prototype folder, and that folder passes."""
    raw = git(root, 'diff', '--raw', '--no-renames', '-z', f'{base}...HEAD').split('\0')
    changes = []
    i = 0
    while i + 1 < len(raw):
        meta, path = raw[i], raw[i + 1]
        i += 2
        if not meta.startswith(':'):
            break
        old_mode, new_mode, _, _, status = meta[1:].split(' ')[:5]
        changes.append((status[0], new_mode, path))
    if not changes:
        rep.fail(None, None, f'no file changed between {base} and HEAD')
        return
    folders = set()
    prefix = PROTOTYPES + '/'
    for status, mode, path in changes:
        if not path.startswith(prefix) or '/' not in path[len(prefix):]:
            word = 'deletes' if status == 'D' else 'changes'
            rep.fail(None, None, f'it {word} {path}: a hand-over adds files in one folder under {prefix} and touches nothing else')
            continue
        folders.add(path[len(prefix):].split('/')[0])
        if mode in ('120000', '160000'):
            rep.fail(None, None, f'{path} is a link or a submodule: only plain files')
    if len(folders) > 1:
        rep.fail(None, None, f'it changes {len(folders)} prototype folders ({", ".join(sorted(folders))}): one hand-over, one folder')
    for name in sorted(folders & FIXED):
        rep.fail(None, None, f'it changes {prefix}{name}: copy {prefix}{EXAMPLE} to a folder of its own instead')
    checked = []
    for name in sorted(folders - FIXED):
        folder = os.path.join(root, PROTOTYPES, name)
        if os.path.isdir(folder):
            print(f'Checking {PROTOTYPES}/{name}')
            check_folder(folder, facts, rep)
            checked.append(folder)
        else:
            rep.fail(None, None, f'{PROTOTYPES}/{name} is deleted: a hand-over adds a folder')
    return checked


def check_self(root, facts, rep):
    """kit/facts.js is what make_facts_js.py writes from the facts; the example folder passes; kit/ loads nothing from
    outside."""
    base = os.path.join(root, PROTO)
    with tempfile.TemporaryDirectory() as tmp:
        os.makedirs(os.path.join(tmp, 'kit'))
        shutil.copytree(os.path.join(base, 'facts'), os.path.join(tmp, 'facts'))
        shutil.copy(os.path.join(base, 'kit', 'make_facts_js.py'), os.path.join(tmp, 'kit'))
        run = subprocess.run([sys.executable, '-I', os.path.join(tmp, 'kit', 'make_facts_js.py')], capture_output=True)
        made = os.path.join(tmp, 'kit', 'facts.js')
        if run.returncode != 0 or not os.path.isfile(made):
            rep.fail(os.path.join(base, 'kit', 'make_facts_js.py'), None, f'it failed: {run.stderr.decode(errors="replace").strip()}')
        else:
            with open(made, 'rb') as a, open(os.path.join(base, 'kit', 'facts.js'), 'rb') as b:
                if a.read() != b.read():
                    rep.fail(os.path.join(base, 'kit', 'facts.js'), None,
                             'stale: run python docs/design/prototyping/kit/make_facts_js.py and commit facts.js')
    check_folder(os.path.join(base, 'prototypes', EXAMPLE), facts, rep, list_scripts=False)
    for dirpath, _, filenames in os.walk(os.path.join(base, 'kit')):
        for name in filenames:
            if os.path.splitext(name)[1].lower() in CODE_TYPES:
                path = os.path.join(dirpath, name)
                check_addresses(path, read_text(path), rep)


# --- The pictures -------------------------------------------------------------------------------------------------
# The app's window at 100 %: the page fits itself into it as in the app. Ice, the look the app opens in.
WINDOW = (1280, 985)
VIEWS = ['play', 'synth']
BROWSERS = ['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser', 'chrome', 'microsoft-edge', 'msedge',
            'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe', 'C:/Program Files/Google/Chrome/Application/chrome.exe']
# Long enough for the page's own timers and the made-up synth's first answers; the clock runs fast in virtual time.
SETTLE_MS = 10000


def find_browser():
    for name in ([os.environ['CHROME']] if os.environ.get('CHROME') else []) + BROWSERS:
        path = shutil.which(name) or (name if os.path.isfile(name) else None)
        if path:
            return path
    return None


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


def shoot(root, folder, out):
    """The real page with the folder laid over it (mock=), each view views.txt names (else Play and Synth), and each
    sketch in the folder in the window's frame, as PNGs at 1280 by 985 in out. Returns the problems."""
    browser = find_browser()
    if not browser:
        return ['no Chrome or Edge found for the pictures (or set CHROME to one)']
    name = os.path.basename(os.path.normpath(folder))
    rel = os.path.relpath(folder, root).replace('\\', '/')
    look = any(os.path.isfile(os.path.join(folder, f)) for f in ('mock.css', 'mock.js'))
    views = VIEWS
    if os.path.isfile(os.path.join(folder, 'views.txt')):
        views = [w for w in (line.split('#', 1)[0].strip() for line in read_text(os.path.join(folder, 'views.txt')).splitlines()) if w] or VIEWS
    shots = [(f'{name}-{v}.png', {'view': v, 'mock': name}) for v in views] if look else []
    for sketch in sorted(f for f in os.listdir(folder) if f.lower().endswith('.html')):
        words = {'sketch': f'{rel}/{sketch}'}
        if look:
            words['mock'] = name
        shots.append((f'{name}-sketch-{os.path.splitext(sketch)[0]}.png', words))
    os.makedirs(out, exist_ok=True)
    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(QuietHandler, directory=root))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    problems = []
    try:
        for file, words in shots:
            url = (f'http://127.0.0.1:{server.server_address[1]}/src/screen/page-play/index.html?'
                   + urllib.parse.urlencode(words, safe='/'))
            path = os.path.join(out, file)
            with tempfile.TemporaryDirectory() as profile:
                run = subprocess.run([browser, '--headless', '--disable-gpu', '--hide-scrollbars', '--mute-audio',
                                      '--no-first-run', '--no-default-browser-check', '--force-device-scale-factor=1',
                                      f'--window-size={WINDOW[0]},{WINDOW[1]}', f'--virtual-time-budget={SETTLE_MS}',
                                      f'--user-data-dir={profile}', f'--screenshot={os.path.abspath(path)}', url],
                                     capture_output=True, timeout=180)
            if os.path.isfile(path):
                print(f'Picture: {file} ({"&".join(f"{k}={v}" for k, v in words.items())})')
            else:
                problems.append(f'no picture {file}: {run.stderr.decode(errors="replace").strip()[-300:]}')
    finally:
        server.shutdown()
    return problems


def find_root(given):
    if given:
        return os.path.abspath(given)
    if os.path.isdir(os.path.join(os.getcwd(), PROTO)):
        return os.getcwd()
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    parser = argparse.ArgumentParser(description="Check the designer's hand-over (docs/design/prototyping/README.md).")
    way = parser.add_mutually_exclusive_group(required=True)
    way.add_argument('--base', metavar='REF', help='check the files changed between REF and HEAD')
    way.add_argument('--folder', metavar='FOLDER', help='check one hand-over folder as it stands')
    way.add_argument('--self-check', action='store_true', help="check the kit's facts and the example folder")
    parser.add_argument('--root', help='the repository (default: the current folder, else this script\'s repository)')
    parser.add_argument('--shoot', metavar='DIR', help='after a pass, pictures of the page with the folder into DIR')
    args = parser.parse_args()

    root = find_root(args.root)
    facts = Facts(root)
    rep = Report(root)
    if args.base:
        folders = check_base(root, args.base, facts, rep) or []
        result = rep.finish(f'Prototype check against {args.base}')
    elif args.folder:
        folders = [os.path.abspath(args.folder)]
        if not os.path.isdir(folders[0]):
            sys.exit(f'{args.folder}: no such folder')
        check_folder(folders[0], facts, rep)
        result = rep.finish(f'Prototype check of {args.folder}')
    else:
        check_self(root, facts, rep)
        return rep.finish('Self-check of the prototyping kit')
    if result or not args.shoot:
        return result
    problems = [p for folder in folders for p in shoot(root, folder, args.shoot)]
    for p in problems:
        print(f'FAIL {p}')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
