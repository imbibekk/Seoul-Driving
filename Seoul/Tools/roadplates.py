"""Build road-name panels with Hangul taken from each mapped segment."""
from pathlib import Path
import json,math,struct,sys
base=Path(__file__).resolve().parents[1]
data=base/'Content/Metro';plates=data/'Names';plates.mkdir(exist_ok=True)
glyphs=json.loads((base/'Reference/Metro/Shopfronts.json').read_text())['glyphs']
def encode(s):
 return struct.pack('<B'+'H'*len(s),len(s),*[glyphs.index(i) for i in s])
names=set();total=0
for file in sorted(data.glob('*[0-9]_*[0-9].bin')):
 j=json.loads((Path(sys.argv[1])/'public/data/seoul'/(file.stem+'.json')).read_bytes())
 boards=[];taken=[]
 for r in sorted(j['roads'],key=lambda r:-r['width']):
  label=r.get('name','').split('(')[0].strip()
  if not label or len(label)>15 or any(c not in glyphs for c in label):continue
  if r['width']<5.5 or r['bridge'] or r['kind'] in ['footway','path','pedestrian','track','steps','cycleway']:continue
  for a,b in zip(r['points'],r['points'][1:]):
   length=math.dist(a,b)
   if length<23:continue
   ux,uy=(b[0]-a[0])/length,(b[1]-a[1])/length
   for i,sign in enumerate([1] if r['oneway'] or length<48 else [1,-1]):
    x,y=(b if sign==1 else a)
    x-=ux*sign*9.;y-=uy*sign*9.
    if any(math.hypot(p-x,q-y)<(102 if l==label else 33) for p,q,l in taken):continue
    taken.append((x,y,label));names.add(label)
    boards.append(struct.pack('<5f',x,y,ux*sign,uy*sign,min(36.,r['width']))+encode(label))
 total+=len(boards)
 (plates/file.name).write_bytes(struct.pack('<i',len(boards))+b''.join(boards))
print(total,'panels',len(names),'names')
