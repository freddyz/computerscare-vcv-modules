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

# Beekapoo uses the same expander. Exercise its shipped vocabulary and
# transformation recipes in the normal test suite, without loading Rack.
names = json.loads((root / 'res/programs/beekapoo-names.json').read_text())
out += ['inline blunch::random_program::Catalogue testBeekNameCatalogue() {',
        '  blunch::random_program::Catalogue result;']
seen_words = set()
for category, words in names['words'].items():
    assert words and len(words) == len(set(words))
    for word in words:
        assert word and word.strip() == word
        assert word not in seen_words
        seen_words.add(word)
        out.append(f'  result.definitions[{literal(category)}].emplace_back(1, {literal(word)});')
for name, definition in names['definitions'].items():
    out.append(f'  result.definitions[{literal(name)}].emplace_back(1, {literal(definition)});')
for pattern in names['patterns']:
    weight = pattern['weight']
    assert type(weight) in (int, float) and math.isfinite(weight) and weight > 0
    out.append(f'  result.definitions["name"].emplace_back({weight}, {literal(pattern["template"])});')
out += ['  return result;', '}']
out += ['#include "Beekapoo/generation/BeekapooNameGenerator.hpp"',
        'inline beekapoo_names::Configuration testBeekNameConfiguration() {',
        '  beekapoo_names::Configuration result;',
        '  result.catalogue = testBeekNameCatalogue();']
indexed = names['indexed']
for words in list(names['words'].values()) + [indexed['extraWords']]:
    for word in words:
        out.append(f'  result.indexed.words.push_back({literal(word)});')
for field in ('blockedWords', 'blockedFragments'):
    for word in indexed[field]:
        out.append(f'  result.indexed.{field}.push_back({literal(word)});')
out.append(f'  result.indexed.mutationPercent = {indexed["mutationPercent"]};')
for source, replacements in indexed['mutationReplacements'].items():
    out += ['  { beekapoo_names::Mutation m;', f'    m.from = {literal(source)};']
    for replacement in replacements:
        out.append(f'    m.replacements.push_back({literal(replacement)});')
    out += ['    result.indexed.mutations.push_back(m); }']
def emit_name_part(part, target, depth=0):
    if depth > 16:
        raise ValueError('Naming template cycle or expansion limit')
    if isinstance(part, dict) and 'template' in part:
        return emit_name_part(indexed['templates'][part['template']], target, depth + 1)
    out.append('    { beekapoo_names::NamePart p;')
    if isinstance(part, str): out.append(f'      p.literal = {literal(part)};')
    elif 'sequence' in part or 'choice' in part:
        key = 'choice' if 'choice' in part else 'sequence'
        out.append(f'      p.choice = {str(key == "choice").lower()};')
        out.append(f'      p.limit = {part.get("limit", 0)}ull;')
        # Distinct parent reference survives nested local p declarations.
        out.append(f'      auto& children{depth} = p.children;')
        for child in part[key]: emit_name_part(child, f'children{depth}', depth + 1)
    elif 'word' in part: out.append('      p.word = true;')
    elif 'values' in part:
        for value in part['values']: out.append(f'      p.values.push_back({literal(value)});')
    elif 'alphabet' in part:
        out.append(f'      p.alphabet = {literal(part["alphabet"])};')
        out.append(f'      p.length = {part["length"]};')
    else:
        out.append('      p.number = true;')
        out.append(f'      p.minimum = {part["min"]}ull;')
        out.append(f'      p.maximum = {part["max"]}ull;')
    out.append(f'      {target}.push_back(p); }}')
for fmt in indexed['formats']:
    out += ['  { beekapoo_names::NameFormat f;', f'    f.id = {literal(fmt["id"])};',
            f'    f.limit = {fmt["limit"]}ull;']
    for part in fmt['parts']: emit_name_part(part, 'f.parts')
    out.append('    result.indexed.formats.push_back(f); }')
out.append('  beekapoo_names::prepareIndexedNames(result.indexed);')
out += ['  return result;', '}']
Path(sys.argv[1]).write_text('\n'.join(out) + '\n')
