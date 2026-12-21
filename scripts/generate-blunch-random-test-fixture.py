#!/usr/bin/env python3
"""Expose the shipped JSON recipes to the SDK-independent C++ regression tests."""
import json
import math
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
config = json.loads((root / 'res/programs/blunch-random.json').read_text())
assert config['schemaVersion'] == 1

def literal(text):
    assert isinstance(text, str) and len(text.encode()) <= 4096
    return '"' + ''.join('\\x%02x' % byte for byte in text.encode()) + '"'

out = ['#include "Blunch/BlunchRandomProgram.hpp"',
       'inline blunch::random_program::Catalogue testRandomCatalogue() {',
       '  blunch::random_program::Catalogue result;']
for key in ('startup', 'randomize'):
    out.append(f'  result.{key} = {literal(config[key])};')
for name, definition in config['definitions'].items():
    choices = [{'weight': 1, 'template': definition}] if isinstance(definition, str) else definition
    assert choices and len(choices) <= 64
    total = 0
    for choice in choices:
        weight = choice['weight']
        assert type(weight) in (int, float) and math.isfinite(weight) and weight >= 0
        total += weight
        out.append(f'  result.definitions[{literal(name)}].emplace_back({weight}, {literal(choice["template"])});')
    assert math.isfinite(total) and total > 0
out += ['  return result;', '}']

# Do not compile the 20,000-word vocabulary into thousands of push_back calls.
# Exercise the shipped JSON through the real parser at runtime instead.
# Keep the vocabulary integrity checks that the old generated fixture enforced.
names = json.loads((root / 'res/programs/beekapoo-names.json').read_text())
seen_words = set()
for words in names['words'].values():
    assert words and len(words) == len(set(words))
    for word in words:
        assert word and word.strip() == word and word not in seen_words
        seen_words.add(word)
out += [
    '#include <memory>',
    '#include "Beekapoo/generation/BeekapooNameJson.hpp"',
    'inline std::shared_ptr<json_t> testBeekNameJson() {',
    '  json_error_t error;',
    '  auto* data = json_load_file("res/programs/beekapoo-names.json", 0, &error);',
    '  if (!data) throw std::runtime_error(error.text);',
    '  return std::shared_ptr<json_t>(data, json_decref);',
    '}',
    'inline blunch::random_program::Catalogue testBeekNameCatalogue() {',
    '  return beekapoo_names::catalogueFromJson(testBeekNameJson().get());',
    '}',
    'inline beekapoo_names::Configuration testBeekNameConfiguration() {',
    '  return beekapoo_names::configurationFromJson(testBeekNameJson().get());',
    '}',
]
Path(sys.argv[1]).write_text('\n'.join(out) + '\n')
