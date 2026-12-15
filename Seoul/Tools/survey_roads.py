"""Compare fragments to named directional MOCT links and explicit OSM way tags. Drop ambiguous inferences."""
from pathlib import Path
import sys,math,json,re,collections
import shapely as g,numpy as np
cache=Path(sys.argv[1])
root=Path(__file__).resolve().parents[1];dst=root/'Reference/Survey'
ways=json.loads((cache/'osm.json').read_bytes())['roads']
records=[];lines=[]
for line in (cache/'roads.jsonl').open():
 i,meta,s=json.loads(line)
 if meta[4]!='000' or meta[5]!='0' or meta[1] not in range(1,9):continue
 records.append(meta);lines.append(s)
lines=g.from_wkb(lines);tree=g.STRtree(lines)
data=json.loads((cache/'roadlist.json').read_bytes())
def integer(v):
 return int(v) if v and re.fullmatch('[0-9]+',v) else 0
def check(j,l):
 # Sample interior points, compare heading and reject points past the end of a candidate link.
 samples=np.arange(.1,1,.2)*l.length
 pts=g.line_interpolate_point(l,samples)
 a,b=tree.query(pts,predicate='dwithin',distance=10.5)
 keep=[k for k,m in enumerate(b) if records[m][2]==j['name']]
 if not keep:return None
 a,b=a[keep],b[keep];s=lines[b];p=pts[a]
 def vec(line,d):
  v=g.get_coordinates(g.line_interpolate_point(line,np.minimum(g.length(line),d+2)))-g.get_coordinates(g.line_interpolate_point(line,np.maximum(0,d-2)))
  return v/np.maximum(.001,np.linalg.norm(v,axis=1))[:,None]
 f=g.line_locate_point(s,p)
 dot=(vec(l,samples[a])*vec(s,f)).sum(1)
 dis=g.distance(s,p)
 near={}
 for k,m,d,c,z,len_ in zip(a,b,dis,dot,f,g.length(s)):
  if abs(c)<.966 or (z<.01 or z>len_-.01) and d>1.35:continue
  order=k,c>0
  if order not in near or near[order][0]>d:near[order]=(d,m)
 fw=[];bw=[]
 for k in range(5):
  if (k,True) in near:fw.append(near[k,True][1])
  if (k,False) in near:bw.append(near[k,False][1])
 if len(fw)<4 or not j['oneway'] and len(bw)<4:return None
 groups=[fw] if j['oneway'] else [fw,bw]
 lanes=[{records[v][1] for v in group} for group in groups]
 idx=sorted(set(sum(groups,[])));speeds={records[v][3] for v in idx}
 new=sum(next(iter(a)) for a in lanes) if all(len(a)==1 for a in lanes) else 0
 return new,next(iter(speeds)) if len(speeds)==1 else 0,[records[k][:4] for k in idx]
out=[];c=collections.Counter()
for key,i,w,n,r in data:
 tags=ways[str(r['id'])];ol=integer(tags.get('lanes'));os=integer(tags.get('maxspeed'))
 ow=tags.get('width','').strip()
 ow=float(ow.removesuffix('m')) if re.fullmatch(r'\d+(\.\d+)? *m?',ow) else 0.
 if r['kind']=='living_street' or tags.get('tunnel') or tags.get('indoor') or tags.get('covered')=='yes' or tags.get('oneway')=='-1':continue
 if not (r['name'] or ol or os or ow):continue
 l=g.LineString(r['points'])
 if l.length<4:continue
 hit=check(r,l) if r['name'] and l.length>8 else None
 orig=int(r.get('maxspeed') or 0)
 if orig not in range(10,111,5):orig=0
 nn=n;ww=w;ss=orig;why=[]
 if hit:
  c['both_or_forward']+=1
  li,sp,refs=hit
  if 1<=li<=8 and li!=n and ol in (0,li) and (r['oneway'] or li%2==0) and li<=n:
   nn=li;why.append('ITS lanes')
  if sp in range(10,111,5) and sp!=ss and os in (0,sp):ss=sp;why.append('ITS limit')
 else:
  refs=[]
  if ol and ol<=8 and (r['oneway'] or ol%2==0) and ol!=n and (not r.get('lanes') or ol<n and r['name'] and l.length>15):
   nn=ol;why.append('OSM lanes')
  if not ss and os in range(10,111,5):ss=os;why.append('OSM limit')
 # Keep through lanes continuous across the 0 m tile edge by Gwanghwamun.
 # Seoul reports seven through lanes. Retain the official approach turn counts near Sajik-ro separately.
 if r['name']=='세종대로' and key=='0_-1' and i in (309,342):
  assert ol in (3,4) and n==ol+1;nn=ol;why=['Sejong approach']
 if nn!=n:
  ww=round(3.2*nn+(1 if not r['oneway'] and nn>=4 else 0),2)
  if ww>w+.01:
   if 2.72<=w/nn<=3.95:ww=w
   else:nn=n;ww=w;why=[s for s in why if 'lanes' not in s]
 if 3.15<=ow<=min(36,w) and 2.66<=ow/nn<=4.1 and abs(ow-ww)>.15 and ol in (0,nn):
  ww=ow;why.append('OSM width')
 if ww<3.15 or w<3.15 or ww>w+.01:continue
 if (nn,ww,ss)==(n,w,orig):continue
 if not r['oneway'] and nn<2:continue
 if not why:continue
 out.append(dict(tile=key,index=i,way=r['id'],name=r['name'],pos=list(l.interpolate(.5,normalized=True).coords[0]),length=round(l.length,2),old=[w,n,orig],new=[ww,nn,ss],oneway=r['oneway'],why=why,links=refs,tags={k:v for k,v in tags.items() if k in ('width','maxspeed','lanes')}))
 c.update(why)
print(c,len(out),sum(i['length'] for i in out))
(dst/'Roads.json').write_text(json.dumps(out,ensure_ascii=False,separators=(',',':')))
