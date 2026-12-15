"""Write the practice routes from the option set and the latest city collision pass."""
from pathlib import Path
import json,struct,sys,re
root=Path(__file__).resolve().parents[1];dest=root/'Reference/Bikes'
rows=json.loads((dest/'PairOptions.json').read_bytes())
pick={}
if len(sys.argv)>1:
 for d,a,b in re.findall(r'BIKE_LINK (\d+) (\d+) (\d+) ',Path(sys.argv[1]).read_text()):
  pick[int(d)]=(int(a),int(b))
 assert len(pick)==25
for i,li in enumerate(rows):
 if pick:
  j=next(j for j,q in enumerate(li) if (q['origin'],q['target'])==pick[i])
  li.insert(0,li.pop(j))
out=bytearray(struct.pack('<2i',0x424c4e31,len(rows)))
for li in rows:
 out.extend(struct.pack('<i',min(len(li),10)))
 for q in li[:10]:out.extend(struct.pack('<iiff',q['origin'],q['target'],*q['end']))
(root/'Content/Metro/bikelinks.bin').write_bytes(out)
(dest/'Pairs.json').write_text(json.dumps([li[0] for li in rows],indent=1)+'\n')
