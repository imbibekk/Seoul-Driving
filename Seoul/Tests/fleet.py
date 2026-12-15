"""Validate the in-game source stream. Run from the Unreal project root."""
from pathlib import Path
from struct import iter_unpack
import hashlib,json,math
root=Path('Reference/Fleet')
doc=json.loads((root/'Engine.json').read_text())
data=(root/'Hongdae.bin').read_bytes()
assert hashlib.sha256(data).hexdigest()==doc['sha256']
assert len(doc['groups'])==9
offset=0
for name,rows in doc['groups'].items():
 assert (Path('Content/Seoul/Meshes')/('SM_'+name+'.uasset')).stat().st_size>1000
 labels={m for m,_,_ in rows}
 assert len(labels)==len(rows)
 if 'Rim' not in name:assert {'FleetCoat','Diode','BrakeLens','LED','Plate20','FleetGlass'}<=labels
 if 'Delivery' in name and 'Rim' not in name:assert 'FleetLettering' in labels
 pts=[]
 for m,start,n in rows:
  assert start==offset and n>0
  assert (Path('Content/Seoul/Materials')/('M_'+m+'.uasset')).exists()
  pts.extend(iter_unpack('<5f',data[start:start+60*n]))
  offset+=60*n
 assert len(pts)==doc['triangles'][name]*3 and all(math.isfinite(x) for p in pts for x in p)
 if 'Park' in name:
  _,L,w,ax,r,tr,h=next(row for row in doc['specs'] if name.endswith(row[0]))
  assert max(abs(p[0]) for p in pts)<=2.4 and max(abs(p[1]) for p in pts)<=1.076
  assert abs(min(p[2] for p in pts))<.0001 and max(p[2] for p in pts)<2.52
  for f in [-1,1]:
   for side in [-1,1]:assert any(abs(p[0]-f*ax)<.002 and abs(p[1]-side*tr)<.002 and abs(p[2])<.0001 for p in pts)
assert offset==len(data)
print('Validated nine meshes, four tire contacts per parked model, body limits and material slots')
