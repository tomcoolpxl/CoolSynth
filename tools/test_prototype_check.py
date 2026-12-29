"""A short test of tools/prototype_check.py: the example folder passes and its script is listed; a folder that breaks
each rule is refused; a pull request's change outside its one folder is refused.
python -m unittest tools/test_prototype_check.py   (standard library only; git for the --base cases)"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECK = os.path.join(ROOT, 'tools', 'prototype_check.py')
PROTOTYPES = os.path.join('docs', 'design', 'prototyping', 'prototypes')
EXAMPLE = os.path.join(ROOT, PROTOTYPES, '2026-12-29-example')
# What the check reads besides the folder: the facts, the kit's elements, the page's views.
READS = [os.path.join('docs', 'design', 'prototyping', 'facts', 'settings.json'),
         os.path.join('docs', 'design', 'prototyping', 'facts', 'parts.json'),
         os.path.join('docs', 'design', 'prototyping', 'kit', 'kit.js'),
         os.path.join('src', 'screen', 'page-play', 'index.html')]


def run(*args, cwd=None):
    return subprocess.run([sys.executable, CHECK, *args], capture_output=True, text=True, cwd=cwd)


class FolderCheck(unittest.TestCase):
    def make(self, files=(), name='2026-12-30-test', drop=()):
        """The example copied under a new name, with files added or replaced and others dropped."""
        folder = os.path.join(tempfile.mkdtemp(), name)
        self.addCleanup(shutil.rmtree, os.path.dirname(folder))
        shutil.copytree(EXAMPLE, folder)
        for f in drop:
            os.remove(os.path.join(folder, f))
        for rel, data in files:
            os.makedirs(os.path.dirname(os.path.join(folder, rel)) or folder, exist_ok=True)
            with open(os.path.join(folder, rel), 'wb') as f:
                f.write(data if isinstance(data, bytes) else data.encode())
        return run('--folder', folder, '--root', ROOT)

    def refused(self, result, words):
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn(words, result.stdout)
        self.assertNotIn('Page script:', result.stdout)

    def test_example_passes_and_its_script_is_listed(self):
        result = run('--folder', EXAMPLE, '--root', ROOT)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertRegex(result.stdout, r'Page script: \S*2026-12-29-example/mock\.js: \d+ lines\n')

    def test_sketch_notes_and_pictures_pass(self):
        sketch = '<title>A</title>\n<cs-block kind="well" name="Scope" size></cs-block>\n'
        result = self.make([('a.html', sketch), ('NOTES.md', 'See https://example.com for the idea.\n'),
                            ('shot.png', b'\x89PNG\r\n\x1a\n')])
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_a_sketch_alone_passes(self):
        result = self.make([('a.html', '<cs-block name="Arp"></cs-block>\n')], drop=['mock.css', 'mock.js'])
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_folder_refusals(self):
        cases = [
            ('the name', dict(name='round-tiles'), 'the folder\'s name'),
            ('nothing to show', dict(drop=['mock.css', 'mock.js']), 'nothing to show'),
            ('a font file', dict(files=[('Inter.woff2', b'wOF2')]), 'a file "Inter.woff2"'),
            ('another css', dict(files=[('more.css', 'a { color: red; }')]), 'a file "more.css"'),
            ('mock.css in a folder', dict(files=[('sub/mock.css', 'a { color: red; }')]), 'a file "sub/mock.css"'),
            ('a jpg', dict(files=[('shot.jpg', b'\xff\xd8')]), 'a file "shot.jpg"'),
            ('a large file', dict(files=[('big.png', b'\0' * (3 * 1024 * 1024 + 1))]), 'a file is at most'),
            ('an unknown view', dict(files=[('views.txt', 'synth\nmixer\n')]), '"mixer" is not a view'),
        ]
        for what, kw, words in cases:
            with self.subTest(what):
                self.refused(self.make(**kw), words)

    def test_css_refusals(self):
        for css, words in [('a { background: url("https://example.com/a.png"); }', 'network address'),
                           ('@import "//example.com/a.css";', 'protocol-relative'),
                           ('a { background: url("../../../src/x.png"); }', 'leaves the prototype'),
                           ('a { background: url("C:/x.png"); }', 'a drive path'),
                           ('a { background: url("/x.png"); }', 'an absolute path'),
                           ('@font-face { font-family: X; src: url("x.png"); }', '@font-face'),
                           ('a { src: url("data:font/woff2;base64,AAAA"); }', 'a data: font')]:
            with self.subTest(css=css):
                self.refused(self.make([('mock.css', css + '\n')]), 'mock.css:1: ')
                self.refused(self.make([('mock.css', css + '\n')]), words)

    def test_script_refusals(self):
        for code, words in [('fetch("a.json");', 'fetch('),
                            ('new XMLHttpRequest();', 'XMLHttpRequest'),
                            ('const s = new WebSocket(where);', 'WebSocket'),
                            ('navigator.sendBeacon(x);', 'sendBeacon'),
                            ('import("./more.js");', 'import('),
                            ('eval("1 + 1");', 'eval('),
                            ('new Function("a", "b");', 'new Function'),
                            ('setTimeout("go()", 10);', 'setTimeout or setInterval'),
                            ('localStorage.x = 1;', 'localStorage'),
                            ('document.cookie = "a";', 'document.cookie'),
                            ('window.open("a.html");', 'window.open'),
                            ('parent.postMessage(1);', 'postMessage'),
                            ('img.src = "https://example.com/a.png";', 'network address'),
                            ('img.src = "data:text/html,<b>";', 'data: address of type text/html')]:
            with self.subTest(code=code):
                result = self.make([('mock.js', code + '\n')])
                self.refused(result, 'mock.js:1: ')
                self.assertIn(words, result.stdout)

    def test_sketch_refusals(self):
        for html, words in [('<iframe></iframe>', '<iframe>'),
                            ('<base href="x/">', '<base>'),
                            ('<link rel="preload" href="a.png">', '<link> with a rel'),
                            ('<script>fetch("a")</script>', 'fetch('),
                            ('<cs-knob setting="pA.nothing"></cs-knob>', 'not an id'),
                            ('<cs-nothing></cs-nothing>', 'not an element of the kit')]:
            with self.subTest(html=html):
                self.refused(self.make([('a.html', html + '\n')]), words)

    def test_self_check(self):
        result = run('--self-check', '--root', ROOT)
        self.assertEqual(result.returncode, 0, result.stdout)


class BaseCheck(unittest.TestCase):
    """--base on a small repository of its own: main with what the check reads, a branch with the hand-over."""

    def repo(self, changes):
        root = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, root, ignore_errors=True)
        git = lambda *a: subprocess.run(['git', '-c', 'user.name=t', '-c', 'user.email=t@t', *a], cwd=root, capture_output=True, check=True)
        git('init', '-q', '-b', 'main')
        for rel in READS:
            os.makedirs(os.path.join(root, os.path.dirname(rel)), exist_ok=True)
            shutil.copy(os.path.join(ROOT, rel), os.path.join(root, rel))
        shutil.copytree(EXAMPLE, os.path.join(root, PROTOTYPES, '2026-12-29-example'))
        git('add', '-A'); git('commit', '-q', '-m', 'main')
        git('checkout', '-q', '-b', 'hand-over')
        for rel, data in changes:
            path = os.path.join(root, rel)
            if data is None:
                os.remove(path)
                continue
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w', encoding='utf-8') as f:
                f.write(data)
        git('add', '-A'); git('commit', '-q', '-m', 'hand-over')
        return run('--base', 'main', '--root', root, cwd=root)

    def test_one_new_folder_passes(self):
        result = self.repo([(os.path.join(PROTOTYPES, '2026-12-30-tiles', 'mock.css'), 'a { color: red; }\n')])
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_refusals(self):
        new = os.path.join(PROTOTYPES, '2026-12-30-tiles', 'mock.css')
        for changes, words in [([(new, 'a{}'), (os.path.join('src', 'screen', 'page-play', 'index.html'), 'x')], 'touches nothing else'),
                               ([(new, 'a{}'), (os.path.join(PROTOTYPES, '2026-12-30-more', 'mock.css'), 'a{}')], 'one hand-over, one folder'),
                               ([(os.path.join(PROTOTYPES, '2026-12-29-example', 'mock.css'), 'a{}')], 'copy docs/design/prototyping/prototypes/2026-12-29-example'),
                               ([(os.path.join(PROTOTYPES, '2026-12-29-example', 'mock.js'), None)], 'copy docs/design/prototyping/prototypes/2026-12-29-example')]:
            with self.subTest(words=words):
                result = self.repo(changes)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn(words, result.stdout)


if __name__ == '__main__':
    unittest.main()
