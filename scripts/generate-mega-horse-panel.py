#!/usr/bin/env python3
"""Mega Horse panel using computerscare distorted type and perspective frames."""
from pathlib import Path
from functools import lru_cache
import subprocess, tempfile, xml.etree.ElementTree as E, importlib.util
ROOT=Path(__file__).resolve().parent.parent
N='http://www.w3.org/2000/svg';E.register_namespace('',N)
def tag(s):return '{'+N+'}'+s
spec=importlib.util.spec_from_file_location('type',ROOT/'scripts/svg_text_randomize.py');helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
svg=E.Element(tag('svg'),width='270',height='380',viewBox='0 0 270 380')
E.SubElement(svg,tag('rect'),width='270',height='380',fill='#b9b9b9')
def embed(root,x,y,w,h,bounds=None,name='asset'):
    a,b,c,d=bounds or map(float,root.get('viewBox').split())
    group=E.SubElement(svg,tag('g'),id=name,transform=f'translate({x},{y}) scale({w/c},{h/d}) translate({-a},{-b})')
    for child in root:group.append(child)
@lru_cache(None)
def lettering(s,rand):
    with tempfile.TemporaryDirectory() as tmp:
        out=Path(tmp)/'text.svg'
        subprocess.run([str(ROOT/'scripts/gen.sh'),s,'--rand',str(rand),'--seed','mega-horse-'+s,'--output',str(out)],check=True,stdout=subprocess.DEVNULL)
        root=E.parse(out).getroot()
    points=[]
    for path in root.iter(tag('path')):
        for seg in helper.parse_path(path.get('d')):points.extend(seg['points'])
    xs=[p[0] for p in points];ys=[p[1] for p in points];bounds=(min(xs)-1,min(ys)-1,max(xs)-min(xs)+2,max(ys)-min(ys)+2)
    return root,bounds
def text(s,x,y,w,h,rand=25,center=False):
    root,bounds=lettering(s,rand)
    actual=min(w,h*bounds[2]/bounds[3])
    embed(root,x-actual*.5 if center else x,y,actual,h,bounds,'label-'+str(len(svg))+'-'+s.replace(' ','-'))
def frame(x,y,w,h,color,depth=3,distortion=9):
    root=E.fromstring(subprocess.check_output(['python3',str(ROOT/'scripts/svg_fake_perspective_rect.py'),'--aspect',str(w/h),'--height',str(h),'--depth',str(depth),'--border','0.8','--color',str(color),'--rand',str(distortion),'--seed',str(int(x+y))]))
    embed(root,x,y,w,h,name=f'frame-{x}-{y}')
def label(s,x,y,w=30):
    text(s,x,y,w,8,22,True)
text('Mega Horse',4,8,78,21,56)
logo=E.parse(ROOT/'res/components/computerscare-logo-normal.svg').getroot()
embed(logo,243,6,21,25,name='computerscare-logo')
svg[-1].set('transform','translate(254 18) rotate(13) skewX(-13) translate(-254 -18) '+svg[-1].get('transform'))
frame(85,1,123,36,220)
for x,s in zip([99,124,148,169],['BPM','In','Ratio','Out']):
    text(s,x,4,23,7,20,True)

for lane in range(4):
    x=38.5+57.5*lane
    frame(x,39,57.5,340,215 if lane%2 else 237,1.6,5)
    for section,y in enumerate([73,131,160,189,248,307]):
        tilt=(-.6,.35,.75,-.4)[(lane+section)%4]
        E.SubElement(svg,tag('path'),d=f'M {x+3} {y-tilt} l 51 {2*tilt}',
                     stroke='#858585', **{'stroke-width':'0.55','stroke-opacity':'0.65'})

    E.SubElement(svg,tag('path'),d=f'M {x+28.5} 76 l .9 52',
                 stroke='#858585', **{'stroke-width':'0.55','stroke-opacity':'0.65'})

    text('1',x+14.5,288,10,9,40,True)
    text('2',x+42.5,257,10,9,40,True)

for name,y in [('Clock',56),('Length',145.5),('Density',174.5),('Pitch',218),('CV',277),('Gate',324)]:
    text(name,19.5,y-5,35,10,32,True)
text('Pattern',18,89,32,9,32,True)
text('Weirdness',20.5,106,35,9,32,True)
label('Rhythm',19.5,349,34)
label('EOC',19.5,362,22)
E.indent(svg)
E.ElementTree(svg).write(ROOT/'res/panels/ComputerscareMegaHorsePanel.svg',encoding='utf-8',xml_declaration=True)
