"""A short test of tools/prototype_check.py: the template, filled in, passes; a few bad pages are refused.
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
FILLED = {'Summary': 'VA 1 gains two controls.', 'Made against': 'facts version 0.12.2', 'Boards': 'index.html: the lid open.',
          'New controls': 'Drift: a slow random pitch wander per voice.\nSync: hard sync to source 2.'}


class PrototypeCheck(unittest.TestCase):
    def make(self, snippet=''):
        folder = os.path.join(tempfile.mkdtemp(), 'prototypes', '2026-12-13-test')
        self.addCleanup(shutil.rmtree, os.path.dirname(os.path.dirname(folder)))
        shutil.copytree(TEMPLATE, folder)
        with open(os.path.join(folder, 'HANDOVER.md'), encoding='utf-8') as f:
            text = f.read()
        for heading, words in FILLED.items():
            text = text.replace(f'## {heading}\n', f'## {heading}\n\n{words}\n', 1)
        with open(os.path.join(folder, 'HANDOVER.md'), 'w', encoding='utf-8') as f:
            f.write(text)
        with open(os.path.join(folder, 'index.png'), 'wb') as f:
            f.write(b'\x89PNG\r\n\x1a\n')
        with open(os.path.join(folder, 'index.html'), encoding='utf-8') as f:
            page = f.read().replace('<body>\n', '<body>\n' + snippet + '\n', 1)
        with open(os.path.join(folder, 'index.html'), 'w', encoding='utf-8') as f:
            f.write(page)
        return subprocess.run([sys.executable, CHECK, '--folder', folder, '--root', ROOT], capture_output=True, text=True)

    def test_filled_template_passes(self):
        run = self.make()
        self.assertEqual(run.returncode, 0, run.stdout)

    def test_refusals(self):
        for snippet, words in [('<img src="https://example.com/a.png">', 'network address'),
                               ('<img src="../../../x.png">', 'leaves the prototype'),
                               ('<script>fetch("a.json")</script>', 'fetch('),
                               ('<iframe></iframe>', '<iframe>'),
                               ('<cs-knob setting="pA.nothing"></cs-knob>', 'not an id'),
                               ('<cs-knob new="Wobble: a wobble"></cs-knob>', 'New controls')]:
            with self.subTest(snippet=snippet):
                run = self.make(snippet)
                self.assertEqual(run.returncode, 1, run.stdout)
                self.assertIn('index.html:17: ', run.stdout)
                self.assertIn(words, run.stdout)

    def test_self_check(self):
        run = subprocess.run([sys.executable, CHECK, '--self-check', '--root', ROOT], capture_output=True, text=True)
        self.assertEqual(run.returncode, 0, run.stdout)


if __name__ == '__main__':
    unittest.main()
