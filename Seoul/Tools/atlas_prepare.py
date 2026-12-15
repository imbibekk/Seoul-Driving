"""Join original features in game order to the compiled streets, building survey and regional boundary."""
from pathlib import Path
import sys,json,struct,zlib,math,collections,hashlib
import shapely as g
import numpy as np
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';out=root/'Reference/Atlas'
ref,cache,sv,regions=map(Path,sys.argv[1:]);src=ref/'public/data'
def read(f):return json.loads(f.read_bytes())
def dump(f,x):f.write_text(json.dumps(x,ensure_ascii=False,separators=(',',':')))
def sig(f):
 with f.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
di=[dict(name=d['name'],ring=d['ring']) for d in read(regions)['districts']]
dump(out/'Bounds.json',di)
lookup=lambda key:{(b['tile'],b['index']):b for b in read(root/'Reference/Survey'/key)}
change=lookup('Buildings.json');street=lookup('Roads.json')
core=collections.defaultdict(list)
for b in read(src/'gwanghwamun.json')['buildings']:
 if b['id']==170199440 or len(b['ring'])<3:continue
 p=g.Polygon(b['ring']).representative_point()
 if abs(p.x)<650 and abs(p.y)<850:core[f'{math.floor(p.x/1000)}_{math.floor(p.y/1000)}'].append(b)
tiles=[];roads=[];blocks=[];proof={};totals=collections.Counter()
def fp(f):
 data=f.read_bytes();proof[str(f.relative_to(db))]=hashlib.sha256(data).hexdigest();return data
with (cache/'blocks.jsonl').open('w') as outb,(cache/'roads.jsonl').open('w') as outr:
 for path in sorted(db.glob('*[0-9]_*[0-9].bin')):
  key=path.stem;tiles.append(key)
  tile=read(src/'seoul'/(key+'.json'))
  data=zlib.decompress(fp(path)[4:]);pos=50816
  def take(s):
   global pos
   v=struct.unpack_from('<'+s,data,pos);pos+=struct.calcsize('<'+s);return v
  count,=take('i');style=fp(db/'Styles'/path.name) if count else b''
  i=0
  for b in tile['buildings']+core[key]:
   tag=str(b['id'])
   if tag in ('w914963586-0','w64989671-0','r16474080-0'):continue
   old,kind,nr,nv,nt=take('fiiii');pos+=4*nr
   assert len(b['ring'])<=nv and math.dist(struct.unpack_from('<2f',data,pos),b['ring'][0])<.01
   pos+=8*nv+4*nt;v=change.get((key,i),{})
   levels=v.get('floors') or style[4*i];h=v.get('height',round(old,3))
   name=(b.get('name') or b.get('complex') or '').strip()
   row=[key,i,tag,h,kind,levels,int(b['heightKnown'] or bool(v)),name,b['type'],b['ring'],b.get('holes') or []]
   outb.write(json.dumps(row,separators=(',',':'),ensure_ascii=False)+'\n');i+=1
  assert i==count;totals['buildings']+=i
  rr=[r for r in tile['roads'] if len(r['points'])>=2];assert take('i')[0]==len(rr)
  for i,r in enumerate(rr):
   w,flags,n,nn=take('fiii')
   assert math.dist(r['points'][0],struct.unpack_from('<2f',data,pos))<.1
   pos+=nn*12
   ww,ll,ss=street.get((key,i),{}).get('new',[round(w,3),n,r.get('maxspeed') or 0])
   row=[key,i,r['id'],ww,ll,ss,flags,r['kind'],r['name'],r['points']]
   outr.write(json.dumps(row,separators=(',',':'),ensure_ascii=False)+'\n')
  totals['roads']+=len(rr)
assert len(tiles)==762
dump(cache/'tiles.json',tiles)
dump(out/'Inputs.json',dict(files=proof,totals=totals,source_files=read(root/'Reference/Survey/Audit.json')['inputs'],**{s:sig(cache/s) for s in ['sites.jsonl','turns.json']},registry=sig(sv/'buildings.jsonl'),network=sig(sv/'roads.jsonl')))
print(totals)
