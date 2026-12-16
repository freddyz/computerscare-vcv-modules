#!/usr/bin/env python3
"""Mega Horse panel using computerscare distorted type and perspective frames."""
from pathlib import Path
import subprocess, tempfile, xml.etree.ElementTree as E, importlib.util
ROOT=Path(__file__).resolve().parent.parent
N='http://www.w3.org/2000/svg';E.register_namespace('',N)
def tag(s):return '{'+N+'}'+s
spec=importlib.util.spec_from_file_location('type',ROOT/'scripts/svg_text_randomize.py');helper=importlib.util.module_from_spec(spec);spec.loader.exec_module(helper)
svg=E.Element(tag('svg'),width='345',height='380',viewBox='0 0 345 380')
E.SubElement(svg,tag('rect'),width='345',height='380',fill='#b9b9b9')
def embed(root,x,y,w,h,bounds=None,name='asset'):
    a,b,c,d=bounds or map(float,root.get('viewBox').split())
    group=E.SubElement(svg,tag('g'),id=name,transform=f'translate({x},{y}) scale({w/c},{h/d}) translate({-a},{-b})')
    for child in root:group.append(child)
def text(s,x,y,w,h,rand=25,center=False):
    with tempfile.TemporaryDirectory() as tmp:
        out=Path(tmp)/'text.svg'
        subprocess.run([str(ROOT/'scripts/gen.sh'),s,'--rand',str(rand),'--seed','mega-horse-'+s,'--output',str(out)],check=True,stdout=subprocess.DEVNULL)
        root=E.parse(out).getroot()
    points=[]
    for path in root.iter(tag('path')):
        for seg in helper.parse_path(path.get('d')):points.extend(seg['points'])
    xs=[p[0] for p in points];ys=[p[1] for p in points];bounds=(min(xs)-1,min(ys)-1,max(xs)-min(xs)+2,max(ys)-min(ys)+2)
    actual=min(w,h*bounds[2]/bounds[3])
    embed(root,x-actual*.5 if center else x,y,actual,h,bounds,'label-'+str(len(svg))+'-'+s.replace(' ','-'))
def frame(x,y,w,h,color):
    root=E.fromstring(subprocess.check_output(['python3',str(ROOT/'scripts/svg_fake_perspective_rect.py'),'--aspect',str(w/h),'--height',str(h),'--depth','3','--border','0.8','--color',str(color),'--rand','9','--seed',str(y)]))
    embed(root,x,y,w,h,name=f'frame-{x}-{y}')
def label(s,x,y,w=30):
    text(s,x,y,w,8,22,True)
text('Mega Horse',10,5,220,25,56)
logo=E.parse(ROOT/'res/components/computerscare-logo-normal.svg').getroot()
embed(logo,307,4,22,26,name='computerscare-logo')
svg[-1].set('transform','translate(318 17) rotate(13) skewX(-13) translate(-318 -17) '+svg[-1].get('transform'))
for i,names in [(0,['BPM','In','Ratio','Out']),(4,['Gate','Vary','Rhythm'])]:
    y=35+i*65
    frame(4,y,131,63,218)
    for j,s in enumerate(names):label(s,21+31*j if i==0 else 26+42*j,y+8,30 if i==0 else 38)
for i,s in enumerate(['Pattern','Length','Density']):
    y=100+i*65
    frame(4,y,131,63,232)
    for x,t in zip([26,59,86,116],[s,'Trim','CV','Spread']):label(t,x,y+7,40 if x==26 else 29)
for i,s in enumerate(['Motif','Phrase','Section','Movement','Work']):
    y=35+i*65
    frame(138,y,203,63,205 if i%2 else 227)
    text(s,239,y+4,98,11,35,True)
    for x,t in zip([157,190,259,290,321],['Scale','Offset','CV1','CV2','EOC']):
        label(t,x,y+18)
text('computerscare',172,364,154,12,48,True)
E.indent(svg)
E.ElementTree(svg).write(ROOT/'res/panels/ComputerscareMegaHorsePanel.svg',encoding='utf-8',xml_declaration=True)
