"""A short test of tools/prototype_check.py: the template passes, with or without notes and pictures; a page with
scripts of its own passes and its script files are listed; a few bad pages and scripts are refused.
python -m unittest tools/test_prototype_check.py   (standard library only)"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECK = os.path.join(ROOT, 'tools', 'prototype_check.py')
TEMPLATE = os.path.join(ROOT, 'docs', 'design', 'prototyping', 'prototypes', '_template')


class PrototypeCheck(unittest.TestCase):
    def make(self, snippet='', extras=()):
        folder = os.path.join(tempfile.mkdtemp(), 'prototypes', '2026-12-13-test')
        self.addCleanup(shutil.rmtree, os.path.dirname(os.path.dirname(folder)))
        shutil.copytree(TEMPLATE, folder)
        for name, data in extras:
            with open(os.path.join(folder, name), 'wb') as f:
                f.write(data)
        with open(os.path.join(folder, 'index.html'), encoding='utf-8') as f:
            page = f.read().replace('<body>\n', '<body>\n' + snippet + '\n', 1)
        with open(os.path.join(folder, 'index.html'), 'w', encoding='utf-8') as f:
            f.write(page)
        return folder, subprocess.run([sys.executable, CHECK, '--folder', folder, '--root', ROOT], capture_output=True, text=True)

    def test_without_note_or_pictures_passes(self):
        folder, run = self.make('<cs-knob new="Drift: a slow random pitch wander per voice"></cs-knob>')
        self.assertEqual([n for n in os.listdir(folder) if n.lower().endswith(('.md', '.png'))], [])
        self.assertEqual(run.returncode, 0, run.stdout)

    def test_with_note_and_pictures_passes(self):
        _, run = self.make(extras=[('NOTES.md', b'# Notes\n\nSee https://example.com for the idea.\n'),
                                   ('index.png', b'\x89PNG\r\n\x1a\n')])
        self.assertEqual(run.returncode, 0, run.stdout)

    def test_refusals(self):
        for snippet, words in [('<img src="https://example.com/a.png">', 'network address'),
                               ('<img src="../../../x.png">', 'leaves the prototype'),
                               ('<script>fetch("a.json")</script>', 'fetch('),
                               ('<iframe></iframe>', '<iframe>'),
                               ('<cs-knob setting="pA.nothing"></cs-knob>', 'not an id'),
                               ('<cs-knob new="Wobble"></cs-knob>', 'says too little')]:
            with self.subTest(snippet=snippet):
                _, run = self.make(snippet)
                self.assertEqual(run.returncode, 1, run.stdout)
                self.assertIn('index.html:17: ', run.stdout)
                self.assertIn(words, run.stdout)

    def test_page_script_passes_and_is_listed(self):
        snippet = ('<script src="mine.js"></script>\n'
                   '<script>\nCS.ready.then(() => CS.set("lid", "closed"));\n</script>\n'
                   '<cs-button part="lid" onclick="CS.set(\'lid\', \'open\')">Open</cs-button>')
        mine = b'// a pick-to-pin mode\nCS.ready.then(() => {\n\n  console.log(CS.state());\n});\n'
        _, run = self.make(snippet, extras=[('mine.js', mine)])
        self.assertEqual(run.returncode, 0, run.stdout)
        self.assertRegex(run.stdout, r'Page script: \S*/2026-12-13-test/index\.html: 2 lines\n')
        self.assertRegex(run.stdout, r'Page script: \S*/2026-12-13-test/mine\.js: 4 lines\n')
        self.assertRegex(run.stdout, r'Page script: \S*/2026-12-13-test/look\.js: \d+ lines\n')
        self.assertTrue(run.stdout.rstrip().endswith(': OK.'), run.stdout)

    def test_script_refusals(self):
        for code, words in [('fetch("a.json");', 'fetch('),
                            ('eval("1 + 1");', 'eval('),
                            ('img.src = "https://example.com/a.png";', 'network address'),
                            ('const s = new WebSocket(where);', 'WebSocket'),
                            ('import("./more.js");', 'import(')]:
            with self.subTest(inline=code):
                _, run = self.make('<script>' + code + '</script>')
                self.assertEqual(run.returncode, 1, run.stdout)
                self.assertIn('index.html:17: ', run.stdout)
                self.assertIn(words, run.stdout)
                self.assertNotIn('Page script:', run.stdout)
            with self.subTest(file=code):
                _, run = self.make('<script src="mine.js"></script>', extras=[('mine.js', code.encode() + b'\n')])
                self.assertEqual(run.returncode, 1, run.stdout)
                self.assertIn('mine.js:1: ', run.stdout)
                self.assertIn(words, run.stdout)

    def test_self_check(self):
        run = subprocess.run([sys.executable, CHECK, '--self-check', '--root', ROOT], capture_output=True, text=True)
        self.assertEqual(run.returncode, 0, run.stdout)


if __name__ == '__main__':
    unittest.main()
