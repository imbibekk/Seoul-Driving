"""Compare the published code list to the wall records and lookup data consumed by the Mac app."""
import json,struct,hashlib,math
from collections import Counter
from pathlib import Path
root=Path(__file__).resolve().parents[1]
ref=root/'Reference/Residences'
metro=root/'Content/Metro'
read=lambda f:json.loads((ref/f).read_bytes())
rows=read('Directory.json')
blocks=sorted((b for b in read('Blocks.json') if b['walls'] and b['d']>=0),key=lambda b:(b['d'],b['label'],b['number'],b['id'],b['tile'],b['index']))
raw=(metro/'address.bin').read_bytes()
assert struct.unpack_from('<II',raw)==(0x41445031,len(rows))
assert len(raw)==8+12*len(rows) and len(rows)==len(blocks)==55034
counts=Counter();offsets=[];streets=set(p.stem for p in metro.glob('*_*.bin'))
for index,(b,r,p) in enumerate(zip(blocks,rows,struct.iter_unpack('<ffi',raw[8:]))):
 w=b['walls'][0]
 x,y,d=p
 assert r==[b['d'],b['label'],b['number'],b['id'],b['year'] or 0,round(b['height'],2),round(w[1],2),round(w[2],2)],index
 assert r[0]==d and 0<=d<25 and (r[1] or r[2])
 assert f'{math.floor(x/1000)}_{math.floor(y/1000)}' in streets,index
 counts[d]+=1
 offsets.append(math.hypot(x-w[1],y-w[2]))
assert [counts[i] for i in range(25)]==[d['count'] for d in read('Census.json')['districts']]
codes=list(map(int,(root/'Source/Seoul/Private/MetroAddressList.inl').read_text().strip().split(',')))
assert len(codes)==25
for d,v in enumerate(read('Visits.json')):
 b=blocks[codes[d]-10001]
 assert b['d']==d and (b['tile'],b['index'])==(v['sample']['tile'],v['sample']['index'])
assert max(offsets)<1.41
print(json.dumps(dict(records=len(rows),directory_sha256=hashlib.sha256((ref/'Directory.json').read_bytes()).hexdigest(),stream_sha256=hashlib.sha256(raw).hexdigest(),districts=len(counts),examples=codes,max_wall_offset_m=round(max(offsets),3),over_two_metres=sum(o>2 for o in offsets)),indent=2))
