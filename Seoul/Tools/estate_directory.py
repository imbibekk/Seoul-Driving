"""Create stable game codes for the labelled residences in the district polygons."""
from pathlib import Path
from shapely.geometry import Point,Polygon
from shapely.ops import nearest_points
import json,sys,struct
root=Path(__file__).resolve().parents[1]
folder=root/'Reference/Residences'
visits=json.loads((folder/'Visits.json').read_bytes())
data=json.loads((folder/'Blocks.json').read_bytes())
border=Polygon(json.loads((Path(sys.argv[1])/'public/data/seoul/manifest.json').read_bytes())['boundary'][0]).buffer(0)
inner=border.buffer(-2)
import shapely
shapely.prepare(inner)
homes=sorted((b for b in data if b['d']>=0 and b['walls']),key=lambda b:(b['d'],b['label'],b['number'],b['id'],b['tile'],b['index']))
codes={};directory=[]
stream=bytearray(struct.pack('<II',0x41445031,len(homes)))
for code,b in enumerate(homes,10001):
 wall=b['walls'][0]
 p=Point(wall[1]+wall[3]*1.4,wall[2]+wall[4]*1.4)
 pin=p if inner.contains(p) else nearest_points(p,inner)[1]
 assert border.contains(pin)
 stream+=struct.pack('<ffi',pin.x,pin.y,b['d'])
 row=[b['d'],b['label'],b['number'],b['id'],b['year'] or 0,round(b['height'],2),round(wall[1],2),round(wall[2],2)]
 directory.append(row);codes[b['tile'],b['index']]=code
for v in visits:
 b=v['sample'];v['code']=codes[b['tile'],b['index']]
(root/'Content/Metro/address.bin').write_bytes(stream)
(folder/'Directory.json').write_text(json.dumps(directory,ensure_ascii=False,separators=(',',':')))
with (root/'Source/Seoul/Private/MetroAddressList.inl').open('w') as f:
 print('  '+','.join(str(v['code']) for v in visits),file=f)
print(len(homes),'building codes',[(v['district'],v['code']) for v in visits if v['district_id'] in [6,12,21,22]])
