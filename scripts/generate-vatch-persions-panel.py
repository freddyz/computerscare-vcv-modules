#!/usr/bin/env python3
"""Vatch Persions panel using computerscare distorted type and perspective frames."""
from pathlib import Path
import subprocess, tempfile, xml.etree.ElementTree as E, importlib.util
ROOT=Path(__file__).resolve().parent.parent
N='http://www.w3.org/2000/svg';E.register_namespace('',N)
def tag(s):return '{'+N+'}'+s
spec=importlib.util.spec_from_file_location('type',ROOT/'scripts/svg_text_randomize.py');helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
svg=E.Element(tag('svg'),width='60',height='380',viewBox='0 0 60 380')
def embed(root,x,y,w,h,bounds=None,name='asset'):
    a,b,c,d=bounds or map(float,root.get('viewBox').split())
    group=E.SubElement(svg,tag('g'),id=name,transform=f'translate({x},{y}) scale({w/c},{h/d}) translate({-a},{-b})')
    for child in root:group.append(child)
def text(s,x,y,w,h,rand=25,center=False,stretch=1):
    with tempfile.TemporaryDirectory() as tmp:
        out=Path(tmp)/'text.svg'
        subprocess.run([str(ROOT/'scripts/gen.sh'),s,'--rand',str(rand),'--seed','settings-'+s,'--output',str(out)],check=True,stdout=subprocess.DEVNULL)
        root=E.parse(out).getroot()
    points=[]
    for path in root.iter(tag('path')):
        for seg in helper.parse_path(path.get('d')):points.extend(seg['points'])
    xs=[p[0] for p in points];ys=[p[1] for p in points];bounds=(min(xs)-1,min(ys)-1,max(xs)-min(xs)+2,max(ys)-min(ys)+2)
    actual_width=min(w,h*bounds[2]/bounds[3])*stretch
    embed(root,x-actual_width/2 if center else x,y,actual_width,h,bounds,'label-'+s.replace(' ','-'))
text('Vatch',28,5,43,15,42,center=True)
text('Persions',28,21,46,15,42,center=True)
text('Save',28,181,29,11,35,center=True)
text('computerscare',28,365,45,7,42,center=True)
logo=E.parse(ROOT/'res/components/computerscare-logo-normal.svg').getroot()
group=E.SubElement(logo,tag('g'),transform='translate(.15 .36) rotate(-5 4 4) skewX(-3) scale(.99 .91)')
for child in list(logo):
    if child.tag==tag('g') and child is not group:
        logo.remove(child)
        group.append(child)
logo.set('width','24');logo.set('height','24')
embed(logo,15,337,26,26,name='computerscare-vatch-persions-logo')
for group in svg.iter(tag('g')):
    if 'fill' in group.attrib:
        group.set('fill', '#eeeeee')
for path in logo.iter(tag('path')):
    ink = '#242424' if path.get('id') in ('rect5874','rect5880') else '#eeeeee'
    path.set('style', f'fill:{ink};stroke:none')
E.SubElement(svg, tag('path'), d='M 5 199 L 52 197', stroke='#939393', fill='none')
E.indent(svg);E.ElementTree(svg).write(ROOT/'res/panels/ComputerscareVatchPersionsPanel.svg',encoding='utf-8',xml_declaration=True)

# The menu mark has transparent eye openings and no backing plate.
paths={path.get('id'):path for path in logo.iter(tag('path'))}
for path in paths.values():
    path.set('style','fill:#ffffff;fill-rule:evenodd;stroke:none')
for outer,inner in [('rect5872','rect5874'),('rect5878','rect5880')]:
    eye,hole=paths[outer],paths[inner]
    outline=helper.parse_path(eye.get('d'))
    if eye.attrib.pop('transform',None)=='scale(-1,1)':
        helper.transform_segments(outline,[-1,0,0,1,0,0])
    outline.extend(helper.parse_path(hole.get('d')))
    # Parsed horizontal and vertical segments now have both coordinates.
    for segment in outline:
        if segment['cmd'] in ('H','V'):
            segment['cmd']='L'
    eye.set('d',helper.path_to_string(outline))
    for parent in logo.iter():
        if hole in parent:
            parent.remove(hole)
            break
E.ElementTree(logo).write(ROOT/'res/panels/SettingsLogo.svg',encoding='utf-8',xml_declaration=True)
