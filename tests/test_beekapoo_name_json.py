#!/usr/bin/env python3
"""Exercise the real JSON parser through the standalone, Rack-free name runner."""
import copy
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class NameTemplates(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(['python3', str(ROOT / 'scripts/beekapoo-names.py'), '--count', '0'], check=True)
        cls.source = json.loads((ROOT / 'res/programs/beekapoo-names.json').read_text())

    def run_config(self, templates, part, valid=True):
        data = copy.deepcopy(self.source)
        data['indexed']['templates'] = templates
        data['indexed']['formats'] = [{'id': 'test', 'limit': 100, 'parts': [part]}]
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'names.json'
            path.write_text(json.dumps(data))
            result = subprocess.run([str(ROOT / 'build/tools/beekapoo-names'), str(path), '8', '0', 'tiered'], text=True, capture_output=True)
        self.assertEqual(result.returncode == 0, valid, result.stderr)
        return result.stdout

    def test_recursive_composition(self):
        templates = {'root': {'values': ['oak', 'elm']},
                     'word': {'choice': [{'template': 'root'}, {'sequence': [{'template': 'root'}, 'wood']}]},
                     'name': {'sequence': [{'template': 'word'}, ' ', {'min': 1, 'max': 9}]}}
        names = self.run_config(templates, {'template': 'name'})
        self.assertEqual(names, self.run_config(templates, {'template': 'name'}))
        for line in names.splitlines():
            self.assertRegex(line.split('\t')[1], r'^(oak|elm)(wood)? [1-9]$')

    def test_invalid_templates(self):
        for templates, part in [
            ({}, {'template': 'missing'}),
            ({'x': {'template': 'x'}}, {'template': 'x'}),
            ({'x': {'template': 'y'}, 'y': {'template': 'x'}}, {'template': 'x'}),
            ({}, {'choice': []}),
            ({}, {'sequence': []}),
            ({}, {'word': True, 'choice': ['a']}),
            ({}, {'sequence': ['a'], 'limit': 0}),
            ({}, {'sequence': [{'alphabet': 'abcdef', 'length': 16}] * 3}),
        ]:
            with self.subTest(part=part, templates=templates):
                self.run_config(templates, part, False)

    def test_raw_vocabulary(self):
        words = sum(self.source['words'].values(), []) + self.source['indexed']['extraWords']
        for word in ['benign', 'hog', 'sow', 'pig', 'oink', 'porcine', 'canter', 'foal']:
            self.assertIn(word, words)
        blocked = set(self.source['indexed']['blockedWords'])
        fragments = self.source['indexed']['blockedFragments']
        for word in words:
            self.assertNotIn(word.lower(), blocked)
            self.assertFalse(any(f in word.lower() for f in fragments), word)


if __name__ == '__main__':
    unittest.main()
