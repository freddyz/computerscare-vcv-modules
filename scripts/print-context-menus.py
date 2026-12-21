#!/usr/bin/env python3
"""Capture real module panels and light context menus into a compact print PDF.

Examples:
  scripts/print-context-menus.py
  scripts/print-context-menus.py beekapoo
  scripts/print-context-menus.py phlooper blunch voly-pector --output output/pdf/selected-menus.pdf
Requires the native macOS preview runner and Python's reportlab and Pillow.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent


def normalize(text):
    return re.sub(r"[^a-z0-9]", "", text.lower().removeprefix("computerscare-"))


def select_modules(requested, manifest):
    if not requested or requested == ["all"]:
        return manifest
    result = []
    for name in requested:
        matches = [m for m in manifest if normalize(name) in
                   (normalize(m['slug']), normalize(m['name']))]
        if len(matches) != 1:
            raise ValueError(f"Unknown or ambiguous module: {name}. Use --list to see names.")
        if matches[0] not in result:
            result.append(matches[0])
    return result


def make_pdf(captures, destination, selection):
    from PIL import Image
    import reportlab
    from reportlab.lib.pagesizes import letter
    from reportlab.pdfbase import pdfmetrics
    from reportlab.pdfbase.ttfonts import TTFont
    from reportlab.pdfgen import canvas

    fonts = Path(reportlab.__file__).parent / 'fonts'
    pdfmetrics.registerFont(TTFont('MenuSans', str(fonts / 'Vera.ttf')))
    pdfmetrics.registerFont(TTFont('MenuSansBold', str(fonts / 'VeraBd.ttf')))
    records = json.loads((captures / 'menus.json').read_text())
    by_slug = {r['slug']: r for r in records}
    if set(by_slug) != {m['slug'] for m in selection}:
        raise ValueError('Captured modules do not match the requested set')
    records = [by_slug[m['slug']] for m in selection]
    page_w, page_h = letter
    margin, gutter = 23, 16
    column = (page_w - 2 * margin - gutter) / 2
    # Keep menu text at the same readable scale across cards. Panels can shrink
    # independently; long menus move to the next column instead of clipping.
    menu_scale = .64
    cards = []
    for r in records:
        menu_w = r['menuWidth'] * menu_scale
        menu_h = r['menuHeight'] * menu_scale
        panel_space = column - menu_w - 8
        if panel_space < 38:
            # Very wide custom menu entries get a full-width card.
            width = page_w - 2 * margin
            panel_space = width - menu_w - 12
        else:
            width = column
        panel_scale = min(panel_space / r['panelWidth'], 150 / r['panelHeight'])
        pw, ph = r['panelWidth'] * panel_scale, r['panelHeight'] * panel_scale
        cards.append(dict(r=r, width=width, mw=menu_w, mh=menu_h, pw=pw, ph=ph,
                          height=25 + max(ph, menu_h) + 12))
    pages = []
    top, bottom = page_h - 65, 29
    y = [top, top]
    placed = []
    for card in cards:
        if card['height'] > top-bottom:
            raise ValueError(f"Menu too tall for a readable page: {card['r']['name']}")
        wide = card['width'] > column
        col = 0 if wide else (0 if y[0] >= y[1] else 1)
        at = min(y) if wide else y[col]
        if at-card['height'] < bottom:
            pages.append(placed); placed=[]; y=[top,top]; col=0;at=top
        placed.append((card, margin+col*(column+gutter), at))
        if wide:
            y=[at-card['height']]*2
        else:
            y[col]=at-card['height']
    # The common Rack commands occupy one compact card, not 25 repeated menus.
    common = captures / 'rack-common.png'
    with Image.open(common) as im:
        iw, ih = im.size
    common_w = min(column, iw / 3 * menu_scale)
    common_h = ih * common_w / iw
    card=dict(common=True,width=column,height=common_h+41,mw=common_w,mh=common_h)
    col=0 if y[0]>=y[1] else 1
    if y[col]-card['height']<bottom:
        pages.append(placed);placed=[];y=[top,top];col=0
    placed.append((card,margin+col*(column+gutter),y[col]))
    if placed:pages.append(placed)

    destination.parent.mkdir(parents=True,exist_ok=True)
    pdf=canvas.Canvas(str(destination),pagesize=letter,pageCompression=1)
    pdf.setTitle('computerscare - module context menus')
    pdf.setAuthor('computerscare')
    for number, placements in enumerate(pages,1):
        pdf.setFillColorRGB(.08,.08,.08)
        pdf.setFont('MenuSansBold',15)
        pdf.drawString(margin,page_h-29,'computerscare / context menus')
        pdf.setFont('MenuSans',7.4)
        pdf.drawString(margin,page_h-43,'Main menus with module panels. Submenu arrows retained; shared Rack commands shown once.')
        for card,x,at in placements:
            pdf.setFillColorRGB(.08,.08,.08)
            pdf.setFont('MenuSansBold',9)
            if card.get('common'):
                pdf.drawString(x,at-10,'Shared Rack commands')
                pdf.drawImage(str(common),x,at-22-card['mh'],width=card['mw'],height=card['mh'],mask='auto')
                continue
            r=card['r']; title=r['name']+(' (hidden / legacy)' if r['hidden'] else '')
            size=9
            while pdfmetrics.stringWidth(title,'MenuSansBold',size)>card['width'] and size>7:size-=.25
            pdf.setFont('MenuSansBold',size);pdf.drawString(x,at-10,title)
            pdf.bookmarkPage(r['slug']);pdf.addOutlineEntry(r['name'],r['slug'],0)
            top_image=at-22
            pdf.drawImage(str(captures/(r['slug']+'-panel.png')),x,top_image-card['ph'],
                          width=card['pw'],height=card['ph'],mask='auto')
            mx=x+card['pw']+8
            pdf.drawImage(str(captures/(r['slug']+'-menu.png')),mx,top_image-card['mh'],
                          width=card['mw'],height=card['mh'],mask='auto')
            pdf.setStrokeColorRGB(.82,.82,.82);pdf.setLineWidth(.35)
            pdf.line(x,at-card['height']+5,x+card['width'],at-card['height']+5)
        pdf.setFillColorRGB(.4,.4,.4);pdf.setFont('MenuSans',7)
        pdf.drawString(margin,15,'Light print edition / current module defaults / Rack 2')
        pdf.drawRightString(page_w-margin,15,f'{number} / {len(pages)}')
        pdf.showPage()
    pdf.save()
    print(f'{destination} ({len(records)} modules, {len(pages)} pages)')


def main():
    parser=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('modules',nargs='*',help='all (default), short slugs, full slugs, or quoted module names')
    parser.add_argument('--list',action='store_true',help='List module names without rendering')
    parser.add_argument('--output',type=Path,default=ROOT/'output/pdf/computerscare-context-menus.pdf')
    parser.add_argument('--captures',type=Path,default=ROOT/'build/previews/context-menus',help='Scratch directory for native PNGs')
    parser.add_argument('--renderer',choices=['glfw','cgl'],default='glfw')
    parser.add_argument('--no-build',action='store_true',help='Reuse the built plugin; preview runner still rebuilds if needed')
    parser.add_argument('--assemble-only',action='store_true',help='Reassemble existing captures without rendering')
    args=parser.parse_args()
    manifest=json.loads((ROOT/'plugin.json').read_text())['modules']
    if args.list:
        for m in manifest:print(m['slug'].removeprefix('computerscare-')+'  /  '+m['name'])
        return
    try:selection=select_modules(args.modules,manifest)
    except ValueError as e:parser.error(str(e))
    try:import reportlab, PIL
    except ImportError:
        bundled = Path.home() / '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/bin/python3'
        if bundled.exists() and Path(sys.executable).resolve() != bundled.resolve():
            os.execv(str(bundled), [str(bundled), str(Path(__file__).resolve()), *sys.argv[1:]])
        parser.error('Install reportlab and Pillow: python3 -m pip install reportlab Pillow')
    captures=args.captures.resolve();destination=args.output.resolve()
    if not args.assemble_only:
        env=os.environ.copy();env['CONTEXT_MENU_PRINT']='1'
        env['CONTEXT_MENU_MODULES']=','.join(m['slug'] for m in selection)
        cmd=[str(ROOT/'scripts/preview-module.sh'),'groups','--renderer',args.renderer,
             '--scale','3','--output',str(captures)]
        if args.no_build:cmd.append('--no-build')
        subprocess.run(cmd,cwd=ROOT,env=env,check=True)
    make_pdf(captures,destination,selection)


if __name__=='__main__':
    main()
