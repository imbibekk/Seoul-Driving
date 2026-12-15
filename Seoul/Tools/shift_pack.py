from pathlib import Path
import struct,json,math
base=Path(__file__).resolve().parents[1]
ref=base/'Reference/Metro'
jobs=json.loads((ref/'Shift.json').read_bytes())
abc=json.loads((ref/'Shopfronts.json').read_bytes())['glyphs']
assert len(jobs)==75 and all(j['district']==i//3 for i,j in enumerate(jobs))
raw=bytearray(struct.pack('<ii',0x53514631,len(jobs)))
for j in jobs:
 for key in ('source','target'):
  s=j[key];name=s['name'];assert 1<=len(name)<=14
  raw+=struct.pack('<5fii',*s['p'],*s['axis'],s['width'],s['kind'],len(name))
  raw+=struct.pack('<'+'i'*len(name),*[abc.index(c) for c in name])
 path=j['path'];raw+=struct.pack('<ii',len(path),len(j['zebras']))
 for p in path:raw+=struct.pack('<ff',*p)
 for k,q,kind in j['zebras']:
  assert math.dist(q,[(x+y)*.5 for x,y in zip(path[k],path[k+1])])<.02
  raw+=struct.pack('<iff',k,*q)
(db:=base/'Content/Metro/shift.bin').write_bytes(raw)
print(len(raw),len(jobs),sum(len(j['zebras']) for j in jobs))
