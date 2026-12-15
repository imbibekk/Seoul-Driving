"""Compare all published district duties with the actual passenger database."""
from pathlib import Path
import struct,json,zlib,math
from collections import Counter
root=Path(__file__).resolve().parents[1]
metro=root/'Content/Metro';ref=root/'Reference/Duties'
read=lambda path:json.loads(path.read_bytes())
db=read(ref/'Shifts.json')
choices=read(ref/'Selection.json');pool=read(ref/'Options.json')
index=list(map(int,(root/'Source/Seoul/Private/DutyLines.inl').read_text().split(',')))
raw=zlib.decompress((metro/'transit.bin').read_bytes()[4:])
rows=[r.split('|') for r in (metro/'services.txt').read_text().splitlines()]
assert len(rows)==4340 and struct.unpack_from('<ii',raw)==(0x53425431,len(rows))
data=[];off=8
for row in rows:
 n,m,a,b=struct.unpack_from('<iiff',raw,off);off+=16
 pts=list(struct.iter_unpack('<ff',raw[off:off+n*8]));off+=n*8
 stop=list(struct.iter_unpack('<fii',raw[off:off+m*12]));off+=m*12
 data.append((a,b,pts,stop))
assert off==len(raw)
assert len(index)==len(choices)==len(pool)==len(db)==len(set(index))==25
def at(points,s):
 for left,right in zip(points,points[1:]):
  d=math.dist(left,right)
  if d>s:return tuple(x+(y-x)*s/d for x,y in zip(left,right))
  s-=d
 raise ValueError('Short path')
total=0.;lines=Counter()
for k,(id,choice,pairs,area) in enumerate(zip(index,choices,pool,db)):
 pair=area['legs']
 assert pairs[choice]==pair and len(pair)==2
 left,right=pair
 assert left['origin']==k and id==left['idx'] and right['idx']==id+1
 assert left['route']==right['route'] and left['line']==right['line'] and left['seq']+1==right['seq']
 assert left['end']==right['start'] and left['arrival']==right['pickup'] and left['last']==right['first']
 assert math.dist(left['track'][-1],right['track'][0])<.3
 lines[left['line']]+=1
 for l in pair:
  a,b,pts,stops=data[l['idx']]
  record=rows[l['idx']]
  assert record==[str(l[key]) for key in 'route line seq start end pickup arrival first last origin dest'.split()]
  assert l['a']==a and l['b']==b and abs(l['metres']-(b-a))<=.00501
  assert [round(d-a,3) for d,_,_ in stops if a<d<b]==l['lamps']
  track=l['track']
  for j,p in enumerate(track):
   assert math.dist(at(pts,a+j*(b-a)/(len(track)-1)),p)<.0008
  total+=b-a
print('Verified 25 drivers, 50 consecutive segments, 75 stops,',len(lines),'lines and',round(total,2),'metres')
