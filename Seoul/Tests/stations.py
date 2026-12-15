from pathlib import Path
import json,struct,hashlib,math,openpyxl
import numpy as np
base=Path(__file__).resolve().parents[1];ref=base/'Reference/Bikes'
src=ref/'Stations-202606.xlsx';report=json.loads((ref/'Stations.json').read_bytes())
assert hashlib.sha256(src.read_bytes()).hexdigest()==report['sha256']
stations=report['stations'];rows=list(openpyxl.load_workbook(src,data_only=True,read_only=True).active.values)[5:]
assert len(stations)==len(rows)==2789
raw=(base/'Content/Metro/stations.bin').read_bytes()
magic,n,*jump=struct.unpack_from('<27i',raw)
assert magic==0x42494b31 and len(raw)==108+40*n and n==2788
cache=list(struct.iter_unpack('<4i6f',raw[108:]))
taken=0
for rec,row in zip(stations,rows):
 assert rec['id']==row[0] and rec['name']==row[1].strip() and rec['gu']==row[2]
 assert [rec['lat'],rec['lon']]==list(row[4:6]) and rec['capacity']==int(row[8] or row[7] or 0)
 if 'rack' not in rec:assert rec['id']==5100;continue
 code,district,size,count,x,y,a,b,u,v=cache[taken];taken+=1
 assert [code,district,size,count]==[rec[k] for k in ['id','district','slots','capacity']]
 assert math.dist((x,y),rec['rack'])<.002 and math.dist((a,b),rec['start'])<.002
 assert abs(math.hypot(u,v)-1)<.00001 and abs(math.hypot(a-x,b-y)-1.94)<.003
 assert abs(rec['shift_m']-math.dist(rec['xy'],(x,y)))<.003 and rec['shift_m']<=44
assert taken==n and len(set(r[0] for r in cache))==n
for i,j in enumerate(jump):
 assert cache[j][1]==i and cache[j][0]==report['featured'][i]
assets=json.loads((ref/'Engine.json').read_bytes())
assert hashlib.sha256((ref/'Hongdae.bin').read_bytes()).hexdigest()==assets['sha256']
assert len(assets['groups'])==9
for label in assets['groups']:
 assert (base/'Content/Seoul/Meshes'/('SM_'+label+'.uasset')).stat().st_size>1024
clip=(base/'Content/StreetData/pedal.bin').read_bytes()
_,verts,faces,frames,stride=struct.unpack_from('<4if',clip)
pose=np.frombuffer(clip,'<i2',3*verts*frames,20+8*verts+6*faces).reshape(frames,verts,3)/12000.
assert np.array_equal(pose[0],pose[-1]) and max(abs(np.diff(pose,axis=0)).ravel())<.09
assert np.ptp(pose[:,:,2].min(1))>.10
print(n,'mapped racks,',len(rows),'records,',len(jump),'districts,',verts,'vertices per pose,',faces,'faces')
for name in ['pedal','balance']:
 data=(base/f'Content/StreetData/{name}.bin').read_bytes()
 assert data[:20+verts*8+faces*6]==clip[:20+verts*8+faces*6]
 lookup=np.frombuffer(data,'<i2',verts*3*33,20+verts*8+faces*6).reshape(33,verts,3)/12000.
 assert np.array_equal(lookup[0],lookup[-1])
 if name=='balance':assert np.max(abs(lookup[:,:,2].min(1)))<.01
links=(base/'Content/Metro/bikelinks.bin').read_bytes();ptr=8
assert struct.unpack_from('<2i',links)==(0x424c4e31,25)
byID={r[0]:r for r in cache}
for i,q in enumerate(json.loads((ref/'Pairs.json').read_bytes())):
 length=struct.unpack_from('<i',links,ptr)[0]
 a,b,x,y=struct.unpack_from('<2i2f',links,ptr+4)
 assert (a,b)==(q['origin'],q['target']) and byID[a][1]==i and a!=b
 assert math.dist(byID[b][4:6],(x,y))<7 and abs(math.dist(byID[a][6:8],(x,y))-q['length'])<.01
 ptr+=4+length*16
assert ptr==len(links)
print('Practice courses and idle foot contact passed')
