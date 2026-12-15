"""Preserve explicit OSM floor counts and names of residential areas around numbered apartment blocks."""
from atlas_lib import *
import gzip
work=Path(sys.argv[2]);proof=root/'Reference/Real'
homes=read(root/'Reference/Residences/Blocks.json')
letters=''.join(sorted(set('동'+''.join(q['number']+q['label'] for q in homes))))
elig={(q['tile'],q['index']) for q in homes if q['walls'] and q['number'] and not q['label'] and q['height']>=12}
skip={(q['building'][0],q['building'][1]) for q in read(out/'Visits.json')}
skip.update((q['key'],q['index']) for q in read(root/'Reference/Courts/Sites.json')['sites'])
with gzip.open(proof/'Applied.jsonl.gz','rt') as f:
 for row in f:
  r=json.loads(row)
  if r[7] or r[8]:skip.add(tuple(r[:2]))
sets=[];meta=[]
for tag,attrs,pts in load('sites'):
 if tag[0]!='w' or attrs.get('landuse')!='residential' or 'building' in attrs or not attrs.get('name:ko',attrs.get('name')) or len(pts)<4 or pts[0]!=pts[-1]:continue
 name=attrs.get('name:ko',attrs.get('name')).strip()
 label=re.sub(r'\s*(아파트|APT)$','',name).strip()
 if not 2<=len(label)<=14 or any(c not in letters for c in label) or not re.search('[가-힣]',label):continue
 shape=g.Polygon(pts)
 if not shape.is_valid or shape.area<220 or shape.area>500000:continue
 sets.append(shape);meta.append((tag,name,label))
tree=g.STRtree(sets);print(len(elig),len(meta))
osm=read(Path(sys.argv[3])/'osm.json')['buildings']
rows=[];tally=collections.Counter();naming=collections.Counter()
for t,i,tag,h,k,fl,known,name,typ,ring,holes in load('blocks'):
 if k in (4,5) or (t,i) in skip:continue
 levels=0;label='';area='';text=''
 obj=osm.get(tag.split('-')[0],{}) if tag[0] in 'wr' and not fl else {}
 v=obj.get('building:levels','')
 if v.isdigit() and 1<=int(v)<=130 and 2.18<=h/int(v)<=6.15 and not {'min_height','building:min_level'}&obj.keys():levels=int(v)
 poly=None
 if (t,i) in elig:
  poly=g.Polygon(ring,holes)
  if poly.is_valid:
   hits=tree.query(poly,predicate='within')
   if len(hits)==1:
    area,text,label=meta[hits[0]]
    naming[area]+=1
 if not levels and not label:continue
 p=(poly if poly is not None else g.Polygon(ring,holes)).representative_point()
 d=district(p)
 if d>=0:rows.append([t,i,d,tag,levels,area,text,label,xy(p.coords[0])])
buf=bytearray();approved=[];per=[collections.Counter() for a in regions]
for r in rows:
 t,i,d,tag,levels,area,text,label,p=r
 if label and naming[area]<2:r[5:8]=['','',''];label=''
 if not levels and not label:continue
 ids=[letters.index(c) for c in label]
 approved.append(r)
 per[d]['floor_counts']+=bool(levels);per[d]['estate_names']+=bool(label)
 buf+=struct.pack('<3iBB'+'H'*len(ids),*map(int,t.split('_')),i,levels,len(ids),*ids)
save(proof/'Towers.json',dict(glyphs=letters,records=approved,per_district=per,source=sha(Path(sys.argv[3])/'osm.json')))
(db/'Towers.bin').write_bytes(struct.pack('<2I',0x544f5731,len(approved))+buf)
print(len(approved),sum(per,collections.Counter()),sum(1 for x in per if x['estate_names']),sum(1 for x in per if x['floor_counts']))
