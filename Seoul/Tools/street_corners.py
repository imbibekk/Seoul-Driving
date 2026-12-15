"""Rank corner starts around each district using geometry from the compiled city."""
from pathlib import Path
import shapely as g,numpy as np,struct,json
base=Path(__file__).resolve().parents[1]
out=base/'Reference/Walks'
districts=json.loads((base/'Reference/Cafes/Districts.json').read_bytes())['districts']
corners=np.loadtxt(out/'Corners.csv',delimiter=',')
routes={}
with open(base/'Content/Metro/walknet.bin','rb') as f:
 for i in range(struct.unpack('<ii',f.read(8))[1]):
  n=abs(struct.unpack('<i',f.read(4))[0]);p=np.frombuffer(f.read(n*8),dtype='<f4').reshape(-1,2).astype(float)
  if n>2:routes[i]=(p,np.r_[0,np.linalg.norm(np.diff(p,axis=0),axis=-1).cumsum()])
x,y=corners[:,3:5].T
tree=g.STRtree(g.points(x,y))
counts=np.bincount(tree.query(g.points(x,y),predicate='dwithin',distance=120)[0])
scenes=[];hpp=[]
for district in districts:
 inside=g.contains_xy(g.Polygon(district['ring']),x,y)
 scores=np.hypot(x-district['x'],y-district['y'])-65*np.minimum(counts,23)+abs(corners[:,5])*500
 picks=[]
 for k in np.argsort(np.where(inside,scores,np.inf)):
  if not inside[k]:break
  j,a,b,east,south,cosine=corners[k];j=int(j);p,d=routes[j]
  if b-a>7 or a<11 or d[-1]-b<11:continue
  if abs(np.diff(d)[np.searchsorted(d,b+.1)-1])<9:continue
  if any(np.hypot(east-other['at'][0],south-other['at'][1])<55 for other in picks):continue
  s=np.r_[a-10,d[(d>a-9.99)&(d<b+9.99)],b+10]
  track=np.array([np.interp(s,d,m) for m in p.T]).T
  picks.append(dict(id=j,enter=a,leave=b,at=[east,south],turn=round(float(np.degrees(np.arccos(cosine)))),track=track.round(3).tolist()))
  if len(picks)>=12:break
 assert picks
 scenes.append(dict(name=district['name'],corners=picks))
 hpp.append(' {'+','.join('{%d,%.4f,%.4f}'%(r['id'],r['enter'],r['leave']) for r in picks)+'}')
(out/'Starts.json').write_text(json.dumps(scenes,ensure_ascii=False,separators=(',',':'))+'\n')
(base/'Source/Seoul/Private/WalkStarts.inl').write_text(',\n'.join(hpp)+'\n')
print('Candidates',sum(len(s['corners']) for s in scenes))
