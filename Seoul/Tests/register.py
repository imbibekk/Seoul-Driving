"""Verify all UE streams against the two gzip ledgers. Runs with standard Python 3.10+."""
import json,struct,gzip,hashlib,math,collections
from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda p:json.loads(p.read_bytes())
proof=root/'Reference/Real'
glyphs=read(root/'Reference/Metro/Shopfronts.json')['glyphs']
dest=root/'Content/Metro'
cov=read(proof/'Coverage.json')
source=read(proof/'Source.json')
def rows(name):
 with gzip.open(proof/(name+'.jsonl.gz'),'rt',encoding='utf8') as f:
  for line in f:yield json.loads(line)
by_id={};matched=collections.Counter()
for row in rows('Records'):
 t,i,tag,h,kind,fl,known,zone,rid,fit,n,serial,name,nr,code,cat,detail,f,height,main,how,date,material=row
 assert fit>=(.92 if tag.startswith('g') else .83) and 0<=zone<25 and 0<n<=source['records']
 assert n not in by_id and how in (1,2) and kind not in (4,5)
 by_id[n]=(t,i,zone,code,name,nr)
 matched[zone]+=1
assert len(by_id)==source['matched']==cov['total']['matched']
assert len(cov['tiles'])==762 and len(cov['districts'])==25
applied=iter(rows('Applied'));starts=read(proof/'Walks.json')
sites={(r[3],r[4]) for r in starts}
total=collections.Counter();districts=[collections.Counter() for _ in range(25)]
for t,meta in cov['tiles'].items():
 data=(dest/'Real'/(t+'.bin')).read_bytes()
 assert hashlib.sha256(data).hexdigest()==meta['sha256']
 magic,num=struct.unpack_from('<2I',data)
 assert magic==0x52454732 and num==meta.get('built',0)
 at=8;last=-1
 for j in range(num):
  tile,id,gu,n,material,tris,lower,h,floors,wall,way,same,xy=next(applied)
  assert t==tile
  key,idx,z,code,name,nr=by_id[n]
  assert (key,idx,z,code)==(t,id,gu,material)
  i,edge,height,cut,count,cover,levels,letters,nums=struct.unpack_from('<iiffiBBBB',data,at);at+=24
  assert last<i and (i,edge,count,cover,levels)==(id,wall,tris,code,floors)
  assert abs(height-h)<.001 and abs(cut-lower)<.001 and 0<=count<=180 and cut<=3.16
  last=i;counter=districts[gu];counter['built']+=1
  if letters:
   assert 0<=edge and nums and 0<letters<=18 and 0<nums<=18
   pos=struct.unpack_from('<ff',data,at);at+=8
   assert math.dist(pos,xy)<.002
   ids=struct.unpack_from('<'+'H'*(letters+nums),data,at);at+=len(ids)*2
   assert ''.join(glyphs[k] for k in ids)==name+nr and len(name)==letters
   counter['plates']+=1;counter['same_street']+=int(same)
  else:assert edge==-1 and not nums
  if count:
   assert code in (1,2,3)
   part=struct.unpack_from('<'+'f'*(count*9),data,at);at+=count*36
   assert all(math.isfinite(n) for n in part) and min(part[2::3])==0 and .27<max(part[2::3])<3.16
   counter['pitched']+=1;total['faces']+=count
  if (t,i) in sites:
   assert count and letters and same
   sites.remove((t,i))
 assert at==len(data),t
assert not sites and next(applied,None) is None
for j,c in enumerate(districts):
 assert matched[j]==cov['districts'][j]['matched']
 for k in ('plates','same_street','pitched','built'):
  assert c[k]==cov['districts'][j][k] and c[k]>0
 total.update(c)
visits=(dest/'LocalWalks.bin').read_bytes()
assert struct.unpack_from('<2I',visits)==(0x574c4b32,len(starts)) and len(visits)==8+52*len(starts)
for j,item in enumerate(starts):
 d,k,score,t,i,p,u,h,mid,name,nr,roof,w,gap=item
 entry=struct.unpack_from('<4i9f',visits,8+j*52)
 assert entry[:4]==(d,*map(int,t.split('_')),i) and math.dist(entry[4:],[*p,*u,*mid,h,w,gap])<.003
 assert j>=25 or j==d
print('Verified 762 tiles and 25 districts.',dict(total),'Walk anchors',len(starts))
people=read(proof/'Pedestrians.json');areas=read(proof/'Areas.json')
raw=(dest/'Neighborhoods.bin').read_bytes()
assert hashlib.sha256(raw).hexdigest()==people['built_sha256']
assert struct.unpack_from('<3I',raw)==(0x50504c31,425,762)
assert len(raw)==12+425*4*13*4+762*20008
assert set(z['district'] for z in people['zones'])==set(range(25))
assert len(people['zones'])==len(areas['zones'])==425
reached=set()
at=12
for z,m in zip(people['zones'],areas['zones']):
 assert z['cells']>0 and z['id']==m['id'] and z['quarters']==m['quarters']
 assert m['coverage'][0]>=m['coverage'][1]+m['towerOnly']>0
 for q,row in enumerate(z['quarters']):
  w=people['weekdays'][q];days=sum(w)
  v=struct.unpack_from('<13f',raw,at);at+=52
  for j,length in enumerate([6,5,3,3,4,3]):
   assert abs(v[j]-row[j+1]/length/days/z['area']/people['median'])<.00001
  for j,n in enumerate(w):
   assert abs(v[j+6]-row[j+7]*days/row[0]/n)<.00001
for t in cov['tiles']:
 assert struct.unpack_from('<ii',raw,at)==tuple(map(int,t.split('_')))
 at+=8
 reached.update(struct.unpack_from('<10000H',raw,at));at+=20000
assert reached==set(range(426)) and at==len(raw)
ob=read(proof/'Towers.json');houses=read(root/'Reference/Residences/Blocks.json')
assert ob['glyphs']==''.join(sorted(set('동'+''.join(r['number']+r['label'] for r in houses))))
sites={(h['tile'],h['index']) for h in houses if h['walls'] and h['number'] and not h['label']}
raw=(dest/'Towers.bin').read_bytes()
assert struct.unpack_from('<II',raw)==(0x544f5731,len(ob['records']))
at=8;tagged=set()
for t,i,d,tag,levels,code,name,label,p in ob['records']:
 assert (t,i) not in tagged;tagged.add((t,i))
 assert struct.unpack_from('<3iBB',raw,at)==(*map(int,t.split('_')),i,levels,len(label));at+=14
 if label:
  assert (t,i) in sites and label in name and code.startswith('w')
  assert ''.join(ob['glyphs'][g] for g in struct.unpack_from('<'+'H'*len(label),raw,at))==label
  at+=2*len(label)
assert at==len(raw)
assert all(r['floor_counts']>0 and r['estate_names']>0 for r in ob['per_district'])
print('Verified',len(tagged),'tower records, 425 neighborhood shapes and all 1,700 quarterly profiles')
routeproof=read(proof/'Starts.json')
assert len(starts)==routeproof['accepted']==sum(routeproof['by_town'])
assert [r[3:5] for r in starts]==[r[:2] for r in routeproof['passed']]
assert min(row[-1] for row in routeproof['passed'])>.24
assert min(routeproof['by_town'])>0
assert sum(z['coverage'][1]+z['towerOnly'] for z in areas['zones'])==469587
for name,expected in [('streetTrees',286974),('matchedCrossings',1822),('extraTrees',5391)]:
 assert sum(z[name] for z in areas['zones'])==expected
assert all(z['roadMetres'] and z['streetTrees'] for z in areas['zones'])
print('Neighborhood inventory checks passed. Starts',len(starts))
