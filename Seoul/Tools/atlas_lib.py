from pathlib import Path
import json,sys,math,struct,collections,hashlib,zlib,re
import numpy as np
import shapely as g
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';out=root/'Reference/Atlas';dest=db/'Atlas'
cache=Path(sys.argv[1])
def read(p):return json.loads(p.read_bytes())
def save(p,x):p.write_text(json.dumps(x,ensure_ascii=False,separators=(',',':')))
def load(f):
 with (cache/(f+'.jsonl')).open() as fh:
  for line in fh:yield json.loads(line)
tiles=read(cache/'tiles.json')
regions=read(out/'Bounds.json');areas=np.array([g.Polygon(i['ring']).buffer(0) for i in regions]);g.prepare(areas)
dt=g.STRtree(areas)
def district(p):
 k=dt.query(g.Point(p),predicate='intersects')
 return int(min(k)) if len(k) else -1
def gu(points):
 found=np.full(len(points),-1,dtype=int)
 a,b=dt.query(g.points(points),predicate='intersects');found[a]=b
 return found
def tile(p):return f'{math.floor(p[0]/1000)}_{math.floor(p[1]/1000)}'
def keep(p):return tile(p) in tiles and not (-65<p[0]<47 and -288<p[1]<425)
def xy(p):return [round(float(v),3) for v in p]
def unit(p):return p/max(.0001,np.linalg.norm(p))
def axis(line,s):return unit(np.subtract(line.interpolate(min(line.length,s+1.4)).coords[0],line.interpolate(max(0,s-1.4)).coords[0]))
def right(u):return np.array([-u[1],u[0]])
def sha(f):
 with f.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
def roadIndex():
 roads=[];lines=[];width=[]
 for t,i,k,w,n,s,flags,typ,name,pts in load('roads'):
  if flags&3:continue
  roads.append((t,i,k,w,n,s,flags,typ,name));lines.append(g.LineString(pts));width.append(w*.5)
 lines=np.asarray(lines);return roads,lines,np.array(width),g.STRtree(lines)
def fits(poly):
 if not poly.is_valid:poly=poly.buffer(0)
 return poly
def blocks():
 bb=[];pp=[]
 for t,i,tag,h,kind,fl,known,name,typ,r,holes in load('blocks'):
  if kind==5:continue
  poly=g.Polygon(r,holes)
  bb.append((t,i,tag,h,kind,fl,known,name,typ));pp.append(poly)
 pp=np.asarray(pp);err=~g.is_valid(pp);pp[err]=g.buffer(pp[err],0)
 return bb,pp,g.STRtree(pp)
def compact(tags,keys):return {k:tags[k] for k in keys if k in tags}
