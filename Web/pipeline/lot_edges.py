"""Yards and pavements that reach across a map-tile border.

Each tile paints the ground around its own roads and buildings. A building just over the border would have its yard cut off
in a straight line, so this lists, per tile, the neighbouring outlines whose surroundings show inside it and are not already
covered by the tile's own. Run from Web: python3 pipeline/lot_edges.py
"""
import collections,json,math,re
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent/'public/data'
NARROW={'footway','path','cycleway'};CELL=8
tiles={}
for f in (ROOT/'seoul').glob('*.json'):
    m=re.fullmatch(r'(-?\d+)_(-?\d+)',f.stem)
    if m:tiles[int(m[1]),int(m[2])]=json.loads(f.read_text())
def reach(px,pz,a,b):
    dx,dz=b[0]-a[0],b[1]-a[1];l=dx*dx+dz*dz
    t=0 if l==0 else max(0,min(1,((px-a[0])*dx+(pz-a[1])*dz)/l))
    return math.hypot(px-a[0]-dx*t,pz-a[1]-dz*t)
def outlines(t):
    for b in t['buildings']:
        if len(b['ring'])>2:yield 0,b['ring']+[b['ring'][0]],8
    for r in t['roads']:
        if not r.get('bridge') and not r.get('layer'):yield (2 if r['kind'] in NARROW else 1),r['points'],r['width']/2+(1.5 if r['kind'] in NARROW else 8)
def index(items):
    g=collections.defaultdict(list)
    for n,(_,p,r) in enumerate(items):
        for a,b in zip(p,p[1:]):
            for cx in range(int((min(a[0],b[0])-r)//CELL),int((max(a[0],b[0])+r)//CELL)+1):
                for cz in range(int((min(a[1],b[1])-r)//CELL),int((max(a[1],b[1])+r)//CELL)+1):g[cx,cz].append((a,b,r,n))
    return g
all_items={k:list(outlines(t)) for k,t in tiles.items()}
result={};cut=0
for key,t in sorted(tiles.items()):
    x0,z0,x1,z1=t['bounds'];near=[]
    for i in(-1,0,1):
        for j in(-1,0,1):
            if (i or j) and (key[0]+i,key[1]+j) in all_items:
                for item in all_items[key[0]+i,key[1]+j]:
                    p,r=item[1],item[2]
                    if max(q[0] for q in p)>x0-r and min(q[0] for q in p)<x1+r and max(q[1] for q in p)>z0-r and min(q[1] for q in p)<z1+r:near.append(item)
    own,other=index(all_items[key]),index(near);keep=set()
    n=int((x1-x0)/2)
    for s in range(n):
        for d in (.5,3,6):
            for x,z in((x0+d,z0+2*s),(x1-d,z0+2*s),(x0+2*s,z0+d),(x0+2*s,z1-d)):
                c=int(x//CELL),int(z//CELL);hits=[h for h in other.get(c,()) if h[3] not in keep and reach(x,z,h[0],h[1])<h[2]]
                if hits and not any(reach(x,z,a,b)<r for a,b,r,_ in own.get(c,())):
                    cut+=1;keep.update(h[3] for h in hits)
    rows=[]
    for n in sorted(keep):
        kind,p,r=near[n]
        # Only the stretch near this tile matters.
        parts=[q for i,q in enumerate(p) if any(x0-60<w[0]<x1+60 and z0-60<w[1]<z1+60 for w in p[max(0,i-1):i+2])] if kind else p[:-1]
        rows.append([kind,round((r-(1.5 if kind==2 else 8))*2,1) if kind else 0,[round(v,1) for q in parts for v in q]])
    if rows:result['%d_%d'%key]=rows
out=ROOT/'seoul-edges';out.mkdir(exist_ok=True)
for f in out.glob('*.json'):f.unlink()
for key in tiles:(out/('%d_%d.json'%key)).write_text(json.dumps(result.get('%d_%d'%key,[]),separators=(',',':')))
print('cut samples',cut,'tiles',len(result),'outlines',sum(map(len,result.values())),'KB',sum(f.stat().st_size for f in out.glob('*.json'))//1024)
