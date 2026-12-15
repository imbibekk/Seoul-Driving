from pathlib import Path
import hashlib,struct,datetime,json,math
root=Path(__file__).resolve().parents[1]
folder=root/'Reference/Weather'
d=json.loads((folder/'Guide.json').read_text())
raw=(folder/'Seoul2024.json').read_bytes()
h=json.loads(raw)['hourly']
hashed=lambda buf:hashlib.sha256(buf).hexdigest()
assert hashed(raw)==d['source_sha256']
a=(root/'Content/Metro/weather.bin').read_bytes()
assert len(a)==8+8784*36 and hashed(a)==d['data_sha256']
fields='temperature_2m precipitation rain snowfall cloud_cover wind_speed_10m wind_direction_10m'.split()
for i in range(8784):
 stamp=datetime.datetime(2024,1,1)+datetime.timedelta(hours=i)
 assert h['time'][i]==stamp.isoformat(timespec='minutes')
 row=struct.unpack_from('<9f',a,8+36*i)
 for f,x in zip(fields,row):assert abs(h[f][i]-x)<.0001
for e in d['events']:assert e['time']==h['time'][e['index']]
walk=(root/'Content/Metro/rainwalk.bin').read_bytes()
assert struct.unpack_from('<II',walk)==(0x554d4231,3)
offset=8
for model in [0,1,5]:
 k,m,n,g,stride=struct.unpack_from('<4if',walk,offset)
 assert k==model and g==33
 offset+=20+8*m+6*n+9*m*g
 for j in range(g):
  x,y,z=struct.unpack_from('<3f',walk,offset);offset+=12
  assert 0<x<.7 and 0<y<.47 and .78<z<1.5,(x,y,z)
assert offset==len(walk)
print('8,784 hours verified against source, eight highlights and 99 grip samples')
