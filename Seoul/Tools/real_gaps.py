from atlas_lib import *
import gzip,csv
work=Path(sys.argv[2]);proof=root/'Reference/Real'
zones=read(proof/'Areas.json')['zones']
areas=[g.Polygon(np.array(z['rings'][0])*50).buffer(0) for z in zones if z['dong'] in ('위례동','잠실7동','반포본동')]
idx=g.STRtree(areas);names=[z['dong'] for z in zones if z['dong'] in ('위례동','잠실7동','반포본동')]
tiles1=set()
for poly in areas:
 x,y,x1,y1=poly.bounds
 for i in range(math.floor(x/1000)-1,math.floor(x1/1000)+2):
  for j in range(math.floor(y/1000)-1,math.floor(y1/1000)+2):tiles1.add(f'{i}_{j}')
stats=collections.defaultdict(collections.Counter);selected={}
for t,i,tag,h,k,fl,known,n,typ,co,holes in load('blocks'):
 if t not in tiles1:continue
 p=g.Polygon(co,holes)
 z=idx.query(p.representative_point(),predicate='within')
 if len(z):
  a=names[z[0]]
  selected[t,i]=(a,tag,n,typ,h)
  stats[a]['ids',tag[0]]+=1;stats[a][typ]+=1;stats[a]['known']+=known
  if n:stats[a]['named']+=1
  if fl:stats[a]['floors']+=1
doc=read(root/'Reference/Residences/Blocks.json');
for r in doc.get('blocks',[]) if isinstance(doc,dict) else doc:
 k=r['tile'],r['index']
 if k in selected:stats[selected[k][0]]['homes']+=1
pairs={}
for s in (work/'links').open():
 t,i,*r=json.loads(s)
 if (t,i) in selected:
  a=selected[t,i][0];stats[a]['links']+=1
  if selected[t,i][3]=='apartments':pairs[r[-2]]=selected[t,i]
print({a:b.most_common(11) for a,b in stats.items()})
example=collections.Counter()
for i,line in enumerate((work/'survey').open()):
 if i not in pairs:continue
 a,*rest=pairs[i]
 if example[a]<2:print(a,rest,line.strip()[:155])
 example[a]+=1
for a in names:print(a,collections.Counter(r[2] for r in selected.values() if r[0]==a).most_common(6))
