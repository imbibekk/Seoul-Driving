"""Build the offline 25-district street atlas for the album."""
import json,math,struct,sys
from pathlib import Path
import shapely as g
root=Path(__file__).resolve().parents[1]
src=Path(sys.argv[1])/'public/data/seoul'
views=json.loads((root/'Reference/Metro/AlleyViews.json').read_bytes())
districts=json.loads((src/'manifest.json').read_bytes())['districts']
def ring(points):
 return [[round(x),round(y)] for x,y in g.Polygon(points).simplify(34).exterior.coords]
for view in views:
 x,y=view['at'];radius=158
 view['shape']=ring(next(d['ring'] for d in districts if d['name']==view['district']))
 box=g.box(x-radius,y-radius,x+radius,y+radius)
 view.update(blocks=[],lanes=[],poles=[],lines=[])
 def pt(X,Y,*rest):return [round(X-x,2),round(Y-y,2)]
 for i in range(math.floor((x-215)/1000),math.floor((x+215)/1000)+1):
  for j in range(math.floor((y-215)/1000),math.floor((y+215)/1000)+1):
   file=src/f'{i}_{j}.json'
   if not file.exists():continue
   data=json.loads(file.read_bytes())
   for block in data['buildings']:
    if len(block['ring'])>=3 and g.intersects(g.Polygon(block['ring']),box):
     view['blocks'].append([pt(*p) for p in block['ring']])
   for way in data['roads']:
    points=[p[:2] for p in way['points']]
    if len(points)>=2 and g.intersects(g.LineString(points),box):
     view['lanes'].append([way['id']==view['road'],way['width'],[pt(*p) for p in points]])
   raw=(root/'Content/Metro/Alleys'/f'{i}_{j}.bin').read_bytes();addr=8
   for _ in range(struct.unpack_from('<i',raw,4)[0]):
    X,Y,_,_,_,seed,n,d=struct.unpack_from('<5fiii',raw,addr);addr+=32
    q=pt(X,Y)
    if max(map(abs,q))<=radius:view['poles'].append([*q,int(seed%3!=0)])
    for k in range(n):
     end=pt(*struct.unpack_from('<2f',raw,addr));addr+=20
     if max(map(abs,q))<=radius or max(map(abs,end))<=radius:view['lines'].append([q,end])
    addr+=12*d
   assert addr==len(raw)
 assert view['poles'] and view['lines'] and any(r[0] for r in view['lanes'])
out=root.parent/'Views';out.mkdir(exist_ok=True)
(out/'Districts.js').write_text('const stops='+json.dumps(views,separators=(',',':'),ensure_ascii=False)+';\n')
print('Mapped',len(views),'local streets')
