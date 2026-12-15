"""Recover register precision and verified floor data. Only a unique, reciprocal shape match may supply a centimetre height."""
from atlas_lib import *
sv=Path(sys.argv[2]);info=[];wkb=[]
for line in (sv/'buildings.jsonl').open():
 j,record,geom=json.loads(line)
 id,use,approval,m,label,floors=record
 if not m or not (2.85<=m<=400) or floors and not 2.06<=m/floors<=7.5:continue
 info.append((j,id,m,floors,use,label));wkb.append(geom)
sh=g.from_wkb(wkb);del wkb
err=~g.is_valid(sh);sh[err]=g.buffer(sh[err],0);index=g.STRtree(sh)
print('Candidate records',len(sh),flush=True)
checked=[];part=[];allrows=[];seen=collections.Counter()
def group(rows):
 if not rows:return
 polys=np.array([g.Polygon(r[-2],r[-1]) for r in rows])
 err=~g.is_valid(polys);polys[err]=g.buffer(polys[err],0)
 centres=g.centroid(polys)
 a,b=index.query(centres,predicate='within')
 f=np.array([str(info[v][1])==rows[k][2][1:].split('-')[0] for k,v in zip(a,b)],dtype=bool)
 a,b=a[f],b[f]
 if not len(a):return
 overlap=g.area(g.intersection(sh[b],polys[a]))
 fit=np.minimum(overlap/g.area(sh[b]),overlap/g.area(polys[a]))
 zones=gu(g.get_coordinates(centres[a]))
 for j in np.flatnonzero((fit>.925)&(zones>=0)):
  k=a[j];v=b[j];t,i,tag,h,kind,lev,known,name,typ,_,_=rows[k]
  rid,oid,metres,floors,use,label=info[v]
  if abs(h-metres)>.052 or not known or lev and floors and lev!=floors:continue
  pos=xy(centres[k].coords[0]);di=int(zones[j])
  checked.append([t,i,di,rid,oid,metres,floors or lev,round(float(fit[j]),4),h,pos,use])
  seen[rid]+=1
for r in load('blocks'):
 if not r[2].startswith('g') or r[4] in (4,5) or not r[6]:continue
 part.append(r)
 if len(part)==20000:group(part);part=[]
group(part)
counts=collections.Counter((r[0],r[1]) for r in checked)
checked=[r for r in checked if seen[r[3]]==1 and counts[r[0],r[1]]==1]
print('register confirmed',len(checked),'precision',sum(abs(r[5]-r[8])>.001 for r in checked))
save(out/'Heights.json',checked)
