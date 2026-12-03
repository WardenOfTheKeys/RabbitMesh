#!/usr/bin/env python3
# Finds menu rows whose text won't fit the T-Deck's 320 px screen: every literal label (and an info
# row's literal value) in src/*.cpp, measured in the menu's font (LovyanGFX Font2, read from the
# library PlatformIO downloaded: build once first). Lists each row that would be cut or overlap.
# Usage: tools/check_text_fit.py [repo root]. Exit status 1 when something doesn't fit.
import re,sys,glob,os
root=sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
src=open(f'{root}/.pio/libdeps/t-deck-rabbit/LovyanGFX/src/lgfx/Fonts/Font16.h').read()
m=re.search(r'widtbl_f16\[96\]\s*=\s*[^{]*\{(.*?)\}',src,re.S)
W=[int(x,0) for x in re.findall(r'0x[0-9a-fA-F]+|\d+',re.sub(r'//.*','',m.group(1)))]
def w(s): return sum(W[ord(c)-32] if 32<=ord(c)<128 else 8 for c in s)
RX=308
lit=r'"((?:[^"\\]|\\.)*)"'
out=[]
for f in sorted(glob.glob(f'{root}/src/*.cpp')):
    txt=open(f).read()
    for mm in re.finditer(r'(?:->|\.)\s*(toggle|action|submenu|value|adjust|info)\(\s*(?:String\()?'+lit,txt):
        kind,label=mm.group(1),mm.group(2)
        line=txt[:mm.start()].count('\n')+1
        lw=w(label)
        # literal value for info rows
        val=''
        if kind=='info':
            v=re.match(r'[^;]*?return\s+(?:String\()?'+lit, txt[mm.end():mm.end()+250])
            if v: val=v.group(1)
        vw=w(val)
        if kind=='toggle': avail=RX-50
        elif kind=='action': avail=RX-12
        elif kind=='submenu': avail=RX-26
        else: avail=RX-vw-24
        avail=max(avail,60)
        if lw>avail or (val and lw+vw+24>RX-12):
            out.append((os.path.basename(f),line,kind,label,val,lw,vw,avail))
for o in out: print(f'{o[0]}:{o[1]} {o[2]:8} label {o[5]}px/{o[7]}  "{o[3]}"' + (f'  value {o[6]}px "{o[4]}"' if o[4] else ''))
print(len(out),'rows')
sys.exit(1 if out else 0)
