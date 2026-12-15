"""Find drivable, straight runs flanked by surveyed trees, checking the game road exclusion field."""
from pathlib import Path
import zlib,struct,json,sys,numpy as np,shapely as g
from collections import Counter
root=Path(__file__).resolve().parents[1]
src=Path(sys.argv[1])/'public/data/seoul';mapdir=root/'Content/Metro'
manifest=json.loads((src/'manifest.json').read_bytes())
regions={d['name']:g.Polygon(d['ring']) for d in manifest['districts']}
counts=np.zeros(11,int);kept=counts.copy();trees=[];starts=[];roads=[];mapped=[]
for k in manifest['tiles']:
 t=json.loads((src/(k+'.json')).read_bytes())
 x,y=map(int,k.split('_'))
 tr=np.asarray(t.get('streetTrees',[]))
 if len(tr):
  counts+=np.bincount(tr[:,2].astype(int),minlength=11)
  grid=np.frombuffer(zlib.decompress((mapdir/"Ground"/(k+".bin")).read_bytes()[4:]),np.uint8)
  assert grid.size==4*1024*1024,grid.size
  ix,iy=np.floor(tr[:,:2]-[1000*x,1000*y]).astype(int).T+12
  off=4*(iy*1024+ix)+3
  keep=(grid[off]|grid[off+4]|grid[off-4]|grid[off+4096]|grid[off-4096])>0
  kept+=np.bincount(tr[keep,2].astype(int),minlength=11)
  trees.extend(tr[keep])
  mapped.append(np.column_stack((np.rint((tr[:,:2]+[20000.,19000.])*1.5),tr[:,2]+16*(~keep))))
 for r in t['roads']:
  if r.get('bridge') or not r.get('name') or not 5.6<=r['width']<=19 or r['kind'] in ('motorway','trunk','cycleway','footway','pedestrian','steps','path','track'):continue
  for p,q in zip(r['points'],r['points'][1:]):
   dx=q[0]-p[0];dy=q[1]-p[1];length=(dx*dx+dy*dy)**.5
   if length<42:continue
   starts.append((p[0]+dx*.15,p[1]+dy*.15,dx/length,dy/length,r['width'],length))
   roads.append([r['name'],r['id']])
tr=np.array(trees)
idx=g.STRtree(g.points(tr[:,:2]))
table=[]
for j,(x,y,u,v,w,L) in enumerate(starts):
 d=min(87.,L*.78)
 ids=idx.query(g.Point(x+u*d*.5,y+v*d*.5),predicate='dwithin',distance=d*.5+6)
 if len(ids)<8:continue
 a,b,c=tr[ids].T;f=(a-x)*u+(b-y)*v;h=(b-y)*u-(a-x)*v
 mask=(f>-3)&(f<d)&(abs(h)<w*.5+4.8)&(abs(h)>w*.33)
 if mask.sum()<7:continue
 region=next((k for k,r in regions.items() if r.contains(g.Point(x,y))),None)
 if not region:continue
 for species in set(c[mask]):
  positions=mask&(c==species)
  left=int((positions&(h<0)).sum());right=int(positions.sum())-left
  if left+right<6:continue
  score=(left+right+min(left,right)*1.7)*np.clip((16-w)*.067,.54,1.)+.015*min(200,L)
  table.append(dict(code=int(species),name=roads[j][0],district=region,ref=roads[j][1],point=[round(x,3),round(y,3)],heading=[u,v],length=round(L,2),width=w,hits=[left,right],rank=round(float(score),3)))
table.sort(key=lambda a:-a['rank'])
encoded=np.vstack(mapped)
assert encoded.min()>=0 and encoded[:,:2].max()<65536
with open(root/'Reference/Seasons/TreeMap.bin','wb') as f:
 for x,y,s in encoded.astype(int):
  f.write(struct.pack('<HHB',x,y,s))
result=dict(source='seoul-drive/public/data/seoul · OA-23040',survey=counts.tolist(),screened=kept.tolist(),runs=[])
for code in range(11):
 seen=set()
 for r in table:
  if r['code']==code and r['name'] not in seen:
   seen.add(r['name']);result['runs'].append(r)
   if len(seen)==1:print(r)
   if len(seen)==9:break
print(counts,kept)
(root/'Reference/Seasons/Avenues.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
