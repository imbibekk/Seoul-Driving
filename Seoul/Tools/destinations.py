"""Align the sixth shortcut to the named arterial in the road snapshot."""
from pathlib import Path
import math,json,sys
p=Path(__file__).resolve().parents[1]/'Content/Metro/index.txt'
rows=p.read_text().splitlines()
assert rows[30].startswith('Teheran-ro|')
source=Path(sys.argv[1])/'public/data/seoul'
candidates=[]
for x in (5,6):
 for y in (7,8):
  for road in json.loads((source/f'{x}_{y}.json').read_bytes())['roads']:
   if road['name']!='테헤란로' or road['bridge'] or road['width']<10:continue
   for a,b in zip(road['points'],road['points'][1:]):
    d=math.dist(a,b)
    if d<28:continue
    mx,my=(a[0]+b[0])*.5,(a[1]+b[1])*.5
    candidates.append((math.dist((mx,my),(5750,8200))-.37*d,mx,my,math.atan2(b[1]-a[1],b[0]-a[0])))
_,x,y,theta=min(candidates)
rows[30]=f'Teheran-ro|{x}|{y}|{theta}'
print(rows[30])
p.write_text('\n'.join(rows)+'\n')
