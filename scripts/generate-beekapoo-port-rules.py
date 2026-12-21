#!/usr/bin/env python3
"""Validate definitions and emit a test fixture. Runtime uses the JSON directly."""
import argparse
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'res/Beekapoo/patch-rules'
TARGET = ROOT / 'build/tests/BeekapooDefinitionFixture.inc'


def groups(value, ids):
    if not isinstance(value, list):
        raise ValueError('Requirements must be arrays of OR groups')
    for group in value:
        if not isinstance(group, list) or not group:
            raise ValueError('Each OR group must be a nonempty array')
        if any(type(i) is not int or i not in ids for i in group):
            raise ValueError(f'Unknown port in {group}')
        if len(set(group)) != len(group):
            raise ValueError('Duplicate port within requirement group')
    return value


def validate(data):
    if set(data) != {'version', 'manufacturer', 'modules'} or data['version'] not in (1, 2):
        raise ValueError('Expected version 1 or 2, manufacturer and modules')
    if not isinstance(data['manufacturer'], str) or not data['manufacturer']:
        raise ValueError('Manufacturer must be a plugin slug')
    if not isinstance(data['modules'], dict):
        raise ValueError('Modules must be keyed by model slug')
    for slug, module in data['modules'].items():
        if not slug or set(module) - {'inputs', 'outputs', 'preferredOutputs', 'parameters', 'initialData', 'description', 'channels', 'initialMasks', 'randomGeneration', 'preferDifferentSources'}:
            raise ValueError(f'{slug}: unknown module fields')
        if 'randomGeneration' in module and not isinstance(module['randomGeneration'], bool):
            raise ValueError(f'{slug}: randomGeneration must be a boolean')
        ids = {}
        for side in ('inputs', 'outputs'):
            ports = module.get(side, {})
            if not isinstance(ports, dict) or any(not k.isdigit() or str(int(k)) != k for k in ports):
                raise ValueError(f'{slug}: ports must use nonnegative numeric IDs')
            ids[side] = {int(k) for k in ports}
        different = groups(module.get('preferDifferentSources', []), ids['inputs'])
        if any(len(group) < 2 for group in different):
            raise ValueError(f'{slug}: preferDifferentSources needs at least two inputs per group')
        for side in ('inputs', 'outputs'):
            for port, rule in module.get(side, {}).items():
                allowed = {'label', 'requiresInputs'} | ({'requiresOutputs', 'feedbackWeight'} if side == 'inputs' else {'exposeParameters', 'exposeWeight', 'modulationWeight'})
                if not isinstance(rule, dict) or set(rule) - allowed:
                    raise ValueError(f'{slug}/{side}/{port}: unknown fields')
                for key in ('feedbackWeight',) if side == 'inputs' else ('exposeWeight', 'modulationWeight'):
                    value = rule.get(key, 1)
                    if type(value) is not int or not 0 <= value <= 1000:
                        raise ValueError(f'{slug}/{side}/{port}: {key} must be an integer from 0 to 1000')
                if 'label' in rule and not isinstance(rule['label'], str):
                    raise ValueError('Label must be a string')
                if side=='outputs' and rule.get('exposeParameters'): groups([rule['exposeParameters']],{int(k) for k in module.get('parameters',{})})
                groups(rule.get('requiresInputs', []), ids['inputs'])
                groups(rule.get('requiresOutputs', []), ids['outputs'])
                if side == 'inputs' and any(int(port) in g for g in rule.get('requiresInputs', [])):
                    raise ValueError('Input cannot require itself')
        preferred = module.get('preferredOutputs', [])
        if preferred:
            groups([preferred], ids['outputs'])
        elif not isinstance(preferred, list):
            raise ValueError('preferredOutputs must be an array')
        # Input prerequisites are constructive dependencies. Reject cycles,
        # rather than letting a circular pair justify its own existence.
        graph = {int(k): {i for g in v.get('requiresInputs', []) for i in g}
                 for k, v in module.get('inputs', {}).items()}
        def visit(node, active, done):
            if node in active:
                raise ValueError(f'{slug}: circular input requirements')
            if node in done:
                return
            for other in graph.get(node, ()):
                visit(other, active | {node}, done)
            done.add(node)
        done = set()
        for node in graph:
            visit(node, set(), done)

        params = module.get('parameters', {})
        if not isinstance(params, dict): raise ValueError('parameters must be an object')
        for key, rule in params.items():
            if not key.isdigit() or str(int(key)) != key or int(key)>999999:
                raise ValueError('Invalid parameter ID')
            if not isinstance(rule, dict) or set(rule)-{'label','expose','initial'}:
                raise ValueError('Invalid parameter fields')
            if 'label' in rule and not isinstance(rule['label'],str): raise ValueError('Invalid label')
            expose = rule.get('expose',False)
            if not isinstance(expose,bool):
                if not isinstance(expose,dict) or set(expose)-{'requiresInputs','requiresOutputs'}: raise ValueError('Invalid expose')
                groups(expose.get('requiresInputs',[]),ids['inputs'])
                groups(expose.get('requiresOutputs',[]),ids['outputs'])
            if 'initial' not in rule: continue
            init=rule['initial']
            if not isinstance(init,dict) or set(init)-{'value','ranges','choices','requiresInputs','requiresOutputs'}: raise ValueError('Invalid initial')
            if len(set(init)&{'value','ranges','choices'}) != 1: raise ValueError('One initial value source required')
            groups(init.get('requiresInputs',[]),ids['inputs'])
            groups(init.get('requiresOutputs',[]),ids['outputs'])
            def number(v):
                if type(v) not in (int,float) or not math.isfinite(v) or abs(v)>3.402823466e38: raise ValueError('Invalid number')
            if 'value' in init: number(init['value'])
            if 'choices' in init:
                if not isinstance(init['choices'],list) or not init['choices']: raise ValueError('Empty choices')
                for v in init['choices']: number(v)
            if 'ranges' in init:
                if not isinstance(init['ranges'],list) or not init['ranges']: raise ValueError('Empty ranges')
                for band in init['ranges']:
                    if not isinstance(band,list) or len(band)!=2: raise ValueError('Invalid band')
                    for v in band: number(v)
                    if band[0]>band[1]: raise ValueError('Reversed band')
        if 'channels' in module:
            rows=module['channels']
            if not isinstance(rows,list) or len(rows)<2: raise ValueError('Need at least two channels')
            used={k:set() for k in ('inputs','outputs','parameters')}
            shape=None
            for row in rows:
                if not isinstance(row,dict) or set(row)-set(used): raise ValueError('Invalid channel fields')
                sizes=tuple(len(row.get(k,[])) for k in used)
                if sum(sizes)==0 or (shape is not None and sizes!=shape): raise ValueError('Inconsistent channels')
                shape=sizes
                for kind in used:
                    entries=row.get(kind,[])
                    known={int(k) for k in module.get(kind,{})}
                    if entries: groups([entries],known)
                    elif not isinstance(entries,list): raise ValueError('Invalid channel IDs')
                    if used[kind]&set(entries): raise ValueError('Channels overlap')
                    used[kind].update(entries)
        masks=module.get('initialMasks',{})
        if not isinstance(masks,dict): raise ValueError('Invalid masks')
        for key,mask in masks.items():
            if not key or not isinstance(mask,dict) or set(mask)!={'size','enabled'}: raise ValueError('Invalid mask fields')
            n=mask['size']; enabled=mask['enabled']
            if type(n)!=int or not 1<=n<=4096 or not isinstance(enabled,list) or len(enabled)!=2 or any(type(i)!=int for i in enabled) or not 0<=enabled[0]<=enabled[1]<=n: raise ValueError('Invalid mask counts')
        if 'initialData' in module and not isinstance(module['initialData'],dict): raise ValueError('Invalid initialData')


def cpp_groups(value):
    return '{' + ', '.join('{{' + ', '.join(map(str, group)) + '}}' for group in value) + '}'


def generate():
    lines = ['// Test fixture generated from runtime JSON; not linked into the plugin.',
             'inline const std::map<std::pair<std::string, std::string>, Spec>& portLibrary() {',
             '  static const auto rules = [] { std::map<std::pair<std::string, std::string>, Spec> result;']
    q = lambda s: json.dumps(s, ensure_ascii=True)
    for path in sorted(SOURCE.glob('*.json')):
        data=json.loads(path.read_text()); validate(data)
        for slug,module in sorted(data['modules'].items()):
            lines.append('    { Spec s; s.slug = '+q(slug)+';')
            for group in module.get('preferDifferentSources', []):
                lines.append('      s.preferDifferentSources.push_back({'+', '.join(map(str, group))+'});')
            if module.get('randomGeneration') is False:
                lines.append('      s.randomGeneration = false;')
            required={g[0] for r in module.get('outputs',{}).values() for g in r.get('requiresInputs',[]) if len(g)==1}
            for side in ('inputs','outputs'):
                for key,rule in sorted(module.get(side,{}).items(),key=lambda p:int(p[0])):
                    req=cpp_groups(rule.get('requiresInputs',[]))
                    affected=cpp_groups(rule.get('requiresOutputs',[]))
                    if side=='outputs':
                        lines.append('      s.outputs.push_back({'+key+', '+req+', '+str(int(int(key) in module.get('preferredOutputs',[])))+', {'+', '.join(map(str,rule.get('exposeParameters',[])))+'}, '+str(rule.get('exposeWeight',1))+', '+str(rule.get('modulationWeight',1))+'});')
                    else:
                        entry='{'+key+', '+req+', '+affected+', '+str(rule.get('feedbackWeight',1))+'}'
                        lines.append('      s.inputRules.push_back('+entry+');')
                        if int(key) not in required: lines.append('      s.modulationInputs.push_back('+entry+');')
            if 'parameters' in module: lines.append('      s.explicitParameters = true;')
            for key,rule in sorted(module.get('parameters',{}).items(),key=lambda p:int(p[0])):
                expose=rule.get('expose',False)
                if expose is not False:
                    e=expose if isinstance(expose,dict) else {}
                    lines.append('      s.parameters.push_back({'+key+', '+cpp_groups(e.get('requiresInputs',[]))+', '+cpp_groups(e.get('requiresOutputs',[]))+'});')
                if 'initial' not in rule: continue
                init=rule['initial'];lines.append('      { Range r('+key+', 0, 0);')
                for lo,hi in init.get('ranges',[]): lines.append('        r.ranges.push_back({'+str(lo)+', '+str(hi)+'});')
                for v in init.get('choices',[init['value']] if 'value' in init else []): lines.append('        r.choices.push_back('+str(v)+');')
                lines.append('        r.requiresInputs = '+cpp_groups(init.get('requiresInputs',[]))+'; r.requiresOutputs = '+cpp_groups(init.get('requiresOutputs',[]))+'; s.initial.push_back(r); }')
            for row in module.get('channels',[]):
                parts=['{'+', '.join(map(str,row.get(k,[])))+'}' for k in ('inputs','outputs','parameters')]
                lines.append('      s.channels.push_back({'+', '.join(parts)+'});')
            for key,mask in module.get('initialMasks',{}).items():
                lines.append('      s.initialMasks.push_back({'+q(key)+', '+str(mask['size'])+', '+str(mask['enabled'][0])+', '+str(mask['enabled'][1])+'});')
            if 'initialData' in module: lines.append('      s.initialData = '+q(json.dumps(module['initialData'],separators=(',',':')))+';')
            lines.append('      result[{'+q(data['manufacturer'])+', '+q(slug)+'}] = s; }')
    lines += ['    return result; }(); return rules;', '}', '']
    return '\n'.join(lines)


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--check',action='store_true',help='Validate only; runtime has no compiled rule table')
    args=parser.parse_args()
    content=generate()
    if not args.check:
        TARGET.parent.mkdir(parents=True,exist_ok=True)
        TARGET.write_text(content)

if __name__ == '__main__': main()
