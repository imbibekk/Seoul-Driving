"""Match heritage footprints by their full ordered exterior against the shipped City streams."""
from pathlib import Path
import math,sys,json,struct,zlib,hashlib
from collections import defaultdict,Counter
import numpy as np
from shapely.geometry import Polygon
root=Path(__file__).resolve().parents[1]
metro=root/'Content/Metro'
def records(key):
 data=zlib.decompress((metro/(key+'.bin')).read_bytes()[4:])
 i=50816
 for slot in range(struct.unpack_from('<i',data,i)[0]):
  h,k,n,v,t=struct.unpack_from('<fiiii',data,i+4 if slot==0 else i)
  i+=24 if slot==0 else 20
  end=struct.unpack_from('<i',data,i)[0]
  i+=4*n
  yield slot,h,k,data[i:i+end*8]
  i+=v*8+t*4
def collect(base):
 d=Path(base)/'public/data'
 jobs=defaultdict(dict)
 sources={};flagged=0;extra={279961008,279961009,279963624,791760612,810681793,1412675430}
 for f in [d/'gwanghwamun.json']+[d/'seoul'/(k+'.json') for k in json.loads((d/'seoul/manifest.json').read_bytes())['tiles']]:
  raw=f.read_bytes()
  if f.stem not in ['gwanghwamun','1_-2'] and b'"palace":true' not in raw.replace(b' ',b''):continue
  for b in json.loads(raw)['buildings']:
   if f.stem in ['1_-2','1_-1','-1_0','0_-1','-1_-1'] and ((b.get('structure')=='wood' and b['name'] in ['창덕궁','창경궁','경복궁','종묘','숭정전','숭정문','경희궁지내','(경희궁지내)','태령전','서울문묘']) or b['id'] in ['g15850','g15851','g15840','g15696','g15701','g15713','w787954258-0','w894940661-0']):extra.add(b['id'])
   if not b['palace'] and b['id'] not in extra:continue
   key=f.stem
   if key=='gwanghwamun':
    p=Polygon(b['ring']).representative_point()
    if abs(p.x)>=650 or abs(p.y)>=850 or b['id']==170199440:continue
    key=f'{math.floor(p.x/1000)}_{math.floor(p.y/1000)}'
   ring=np.array(b['ring'],dtype='<f4').tobytes()
   assert ring not in jobs[key]
   jobs[key][ring]=b
   sources[str(f.relative_to(d))]=hashlib.sha256(raw).hexdigest()
 rows=[]
 for key,table in sorted(jobs.items()):
  for i,h,k,ring in records(key):
   if ring not in table:continue
   b=table.pop(ring)
   assert k==4 or b['id'] in extra
   p=Polygon(b['ring'],b['holes'])
   corners=list(p.minimum_rotated_rectangle.exterior.coords)
   a,q=max(zip(corners,corners[1:]),key=lambda e:math.dist(*e))
   w=math.dist(a,q);depth=p.minimum_rotated_rectangle.area/w
   u=complex(q[0]-a[0],q[1]-a[1])/w
   if u.real<0:u=-u
   center=list(p.minimum_rotated_rectangle.centroid.coords[0])
   rows.append(dict(key=key,index=i,kind=k,id=str(b['id']),name=b['name'],en=b['en'],height=h,tagged=b['heightKnown'],palace=b['palace'],center=center,u=[u.real,u.imag],width=w,depth=depth,fill=p.area/(w*depth),outline=b['ring'],holes=b['holes']))
  assert not table,key
 assert sum(r['palace'] for r in rows)==76
 out=root/'Reference/Courts'
 out.mkdir(exist_ok=True)
 (out/'Sites.json').write_text(json.dumps(dict(sources=sources,sites=rows),ensure_ascii=False,separators=(',',':')))
 print(len(rows),Counter(r['key'] for r in rows))
if __name__=='__main__':collect(sys.argv[1])
