"""Read all 762 feature streams independently. Optional --cache checks the matched source tags, register and shapes."""
from pathlib import Path
import argparse,collections,json,struct,math,hashlib
root=Path(__file__).resolve().parents[1];data=root/'Content/Metro';db=data/'Atlas';ref=root/'Reference/Atlas'
def read(k):return json.loads((ref/(k+'.json')).read_bytes())
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
parser=argparse.ArgumentParser();parser.add_argument('--cache',type=Path);args=parser.parse_args()
cov=read('Coverage');visits=read('Visits');nums=cov['totals']
assert len(visits)==25 and len(cov['streams'])==762
profile=read('Inputs')
for f,h in profile['files'].items():assert sha(data/f)==h
def unpack(buf,fmt):
 global offset
 v=struct.unpack_from('<'+fmt,buf,offset);offset+=struct.calcsize('<'+fmt);return v
counts=[0]*10
chosen=set()
for k,source in cov['streams'].items():
 p=db/(k+'.bin');b=p.read_bytes();offset=0
 assert sha(p)==source['sha256']
 head,*sizes=unpack(b,'11i')
 assert head==0x41544c31 and sizes==source['rows']
 for section,(n,fmt) in enumerate(zip(sizes,['iff','4i','i5f','i5fii','ii','4fi','i6f','4fi','i6f','i6f'])):
  counts[section]+=n
  for j in range(n):
   v=unpack(b,fmt)
   assert all(map(math.isfinite,v)),(k,section,j)
   if section==0:assert .0009<abs(v[1]-v[2])<.053 and 2.8<=v[2]<=400
   if section in (2,3,5,6,7,8):
    start=2 if section in (5,7) else 3
    assert abs(math.hypot(*v[start:start+2])-1)<.0001
   if section==3:
    assert 3<=v[-1]<=20
    ids=unpack(b,str(v[-1])+'H');assert max(ids)<4096
    if v[-2]:chosen.add((k,v[0]))
   if section==6:assert v[-1]>1 and v[-2]>=3.15
   if section==7:assert 1<=v[-1]<=7
   if section==8:assert 1<=v[0]<=5
 assert offset==len(b),k
assert counts[:9]==[nums[i] for i in ['refined_heights','finishes','doors','fronts','paths','arrows','crossings']]+[nums['trees']+nums['furniture'],nums['lined_fields']]
assert len(chosen)==25 and sha(db/'Visits.bin')==cov['visits'] and (db/'Clear.bin').stat().st_size==23818604
cross=read('Crosswalks');byID={q[3]:q for q in cross['positions']}
assert len(byID)==len(cross['positions'])==nums['crossings']
for rec in cross['rows']:
 assert byID[rec[3]][:5]==rec[:5] and rec[-1]>=.84 and rec[-2]<=1.75
for i,v in enumerate(visits):
 c=cov['districts'][i];r=v['registry']
 assert c['name']==v['district'] and all(c[t]>0 for t in ['crossings','boundaries','spaces','lined_fields','paths','confirmed_heights','fronts'])
 assert (r[0],r[1]) in chosen and r[2]==i and r[7]>.9249 and r[6]>0
 assert r[:3]==v['building'][:3] and v['court'][1]==v['crossing'][2]==i
 assert math.dist(v['point'],v['building'][5])>7
assert sum(r[9] for r in read('Spaces'))==counts[9]
print('All 762 streams, 25 districts, 75 selected sites and original source tile hashes passed.',counts)
if args.cache:
 cache=args.cache
 for name in ['sites.jsonl','turns.json']:assert sha(cache/name)==profile[name]
 heights={r[3]:r for r in read('Heights')}
 assert len(heights)==nums['confirmed_heights']
 sv=cache.parent/'sv-cache'
 assert sha(sv/'buildings.jsonl')==profile['registry'] and sha(sv/'roads.jsonl')==profile['network']
 for line in (sv/'buildings.jsonl').open():
  j,meta,_=json.loads(line)
  rec=heights.pop(j,None)
  if rec:assert rec[4]==meta[0] and abs(rec[5]-meta[3])<.0001 and rec[7]>=.925 and rec[10]==meta[1]
 assert not heights
 xref=json.loads((cache/'xref.json').read_bytes())
 for q in byID.values():assert math.dist(q[5],xref[q[3]][0])<.015 and math.dist(q[6],xref[q[3]][1])<.002
 objects={q[2]:q for q in read('Trees')+read('Furniture')}
 portals={q[3]:q for q in read('Doors')}
 spaces={q[2]:q for q in read('Spaces')}
 for line in (cache/'sites.jsonl').open():
  tag,info,coords=json.loads(line)
  if tag in objects:assert math.dist(objects.pop(tag)[4],coords[0])<.002
  if tag in portals:
   q=portals.pop(tag);assert math.dist(q[5],coords[0])<.65 and info['entrance']==q[4]
  if tag in spaces:assert all(info[k]==v for k,v in spaces.pop(tag)[7].items()) and coords[0]==coords[-1]
 assert not objects and not portals and not spaces
 print('Matched register IDs, crossing IDs, street objects, doors and source area tags passed.')
