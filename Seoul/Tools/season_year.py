from pathlib import Path
import json,hashlib,struct,math
root=Path(__file__).resolve().parents[1];src=root/'Reference/Seasons'
url='https://archive-api.open-meteo.com/v1/archive?latitude=37.4,37.4,37.4,37.4,37.4,37.4,37.5,37.5,37.5,37.5,37.5,37.5,37.6,37.6,37.6,37.6,37.6,37.6,37.7,37.7,37.7,37.7,37.7,37.7&longitude=126.7,126.8,126.9,127,127.1,127.2,126.7,126.8,126.9,127,127.1,127.2,126.7,126.8,126.9,127,127.1,127.2,126.7,126.8,126.9,127,127.1,127.2&start_date=2024-01-01&end_date=2024-12-31&hourly=snow_depth&models=era5_land&timezone=Asia%2FSeoul&cell_selection=nearest&elevation=nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan,nan'
read=lambda p:json.loads(p.read_bytes())
raw=src/'SnowDepth.json';grid=read(raw);assert len(grid)==24
base=read(root/'Reference/Weather/Seoul2024.json')['hourly']
cells=[];depth=[]
for i,cell in enumerate(grid):
 lat,lon=37.4+.1*(i//6),126.7+.1*(i%6)
 assert abs(cell['latitude']-lat)<.001 and abs(cell['longitude']-lon)<.001
 assert cell['utc_offset_seconds']==32400 and cell['hourly_units']['snow_depth']=='m'
 assert base['time']==cell['hourly']['time']
 v=cell['hourly']['snow_depth']
 assert len(v)==8784
 cells.append([round(lat,1),round(lon,1)])
 depth.append(v)
# Null southwest corner uses the closest available grid point.
missing=[]
for i,v in enumerate(depth):
 if None not in v:continue
 assert all(z is None for z in v)
 j=min((j for j,w in enumerate(depth) if None not in w),key=lambda j:math.hypot((cells[i][1]-cells[j][1])*.793,cells[i][0]-cells[j][0]))
 missing.append([i,j]);depth[i]=depth[j]
assert missing==[[0,1]]
bin=bytearray(struct.pack('<II',0x53454131,8784))
for row in zip(*depth):
 for m in row:
  assert 0<=m<=2 and abs(round(1000*m)-1000*m)<.01
  bin.extend(struct.pack('<H',round(1000*m)))
(root/'Content/Metro/depth.bin').write_bytes(bin)
data=read(src/'Avenues.json')
visits=[];body=[]
for title,i,code,english,rank in [
 ('Cherry bloom',2320,3,'Hangaram-ro',0),('Fringe trees',3133,4,'Daeheung-ro 4-gil',0),('Summer shade',4095,2,'Mokdongdong-ro',0),('Rain on leaves',5601,1,'Olympic-ro 4-gil',0),('Red maples',7192,9,'Myeongil-ro',0),('Gold ginkgo',7453,0,'Sowol-ro',0),('Snowfall',1236,5,'Dasan-ro',0),('Deep snow',1263,0,'Sowol-ro',0)]:
 r=[e for e in data['runs'] if e['code']==code][rank]
 visits.append(dict(title=title,index=i,time=base['time'][i],english=english,**r))
 x,y=r['point']
 body.append(' {%d,TEXT("%s"),TEXT("%s"),TEXT("%s"),P(%.3f,%.3f),%d},'%(i,title,english,r['district'],x,y,code))
(root/'Source/Seoul/Private/MetroVisits.inl').write_text('\n'.join(body)+'\n')
meta=dict(source='Open-Meteo historical weather API · ERA5-Land, hourly snow depth in metres',url=url,raw_sha256=hashlib.sha256(raw.read_bytes()).hexdigest(),packed_sha256=hashlib.sha256(bin).hexdigest(),hours=8784,grid=cells,substitutions=missing,method='Interpolate snow depth at the player across the 0.1 degree grid. 37.4 N 126.7 E is empty for the entire year and uses 37.4 N 126.8 E. Clamp at edges. Surface treatment, tire wear and bloom windows are illustrative.',visits=visits)
(src/'SeasonGuide.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2)+'\n')
print('24 cells, 8,784 hours, 8 drives')
