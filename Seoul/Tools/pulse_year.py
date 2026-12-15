"""2025 KST time slices for Metro. Input directory contains OA-12921, OA-23041 and two Open-Meteo archives."""
import math,sys,struct,json,csv,datetime as dt,hashlib,re,collections
from pathlib import Path
import numpy as np
from math import pi,sin,cos,tan,atan2,asin,radians,degrees
from datetime import timezone
root=Path(__file__).resolve().parents[1];src=Path(sys.argv[1]);ref=Path(sys.argv[2])/'public/data'
out=root/'Reference/Pulse';db=root/'Content/Metro/Pulse';db.mkdir(exist_ok=True)
def csvrows(f):
 with (src/f).open(encoding='cp949',errors='replace') as file:
  r=csv.reader(file);next(r);yield from r
def hashfile(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def put(name,data):(out/name).write_text(json.dumps(data,ensure_ascii=False,indent=1)+'\n')
def xy(lo,la):return [round((float(lo)-126.977)*111320*math.cos(math.radians(37.574)),2),round((37.574-float(la))*111320,2)]
def day(s):return (dt.date.fromisoformat(s[:10])-dt.date(2025,1,1)).days
def solar(dt):
 # Solar equations from the supplied live-seoul.ts, adapted to precompute the entire KST year.
 u=dt.astimezone(timezone.utc)
 t=(u.timestamp()/86400.+2440587.5-2451545)/36525.
 L=(280.46646+t*(36000.76983+t*.0003032))%360
 M=radians(357.52911+t*(35999.05029-.0001537*t))
 e=.016708634-t*(.000042037+.0000001267*t)
 C=sin(M)*(1.914602-t*(.004817+.000014*t))+sin(2*M)*(.019993-.000101*t)+sin(3*M)*.000289
 omega=radians(125.04-1934.136*t);lam=radians(L+C-.00569-.00478*sin(omega))
 eps=radians(23+(26+(21.448-t*(46.815+t*(.00059-t*.001813)))/60)/60+.00256*cos(omega))
 dec=asin(sin(eps)*sin(lam));y=tan(eps/2)**2;p=radians(L)
 eq=4*degrees(y*sin(2*p)-2*e*sin(M)+4*e*y*sin(M)*cos(2*p)-.5*y*y*sin(4*p)-1.25*e*e*sin(2*M))
 angle=radians((u.hour*60+eq+4*126.978)%1440/4-180)
 lat=radians(37.5665)
 alt=asin(sin(lat)*sin(dec)+cos(lat)*cos(dec)*cos(angle))
 az=(degrees(atan2(sin(angle),cos(angle)*sin(lat)-tan(dec)*cos(lat)))+180)%360
 return degrees(alt),az
base=dt.datetime(2025,1,1,tzinfo=dt.timezone(dt.timedelta(hours=9)))
w=json.load((src/'weather2025.json').open());grid=json.load((src/'snow2025.json').open())
assert len(grid)==24 and w['utc_offset_seconds']==32400 and w['hourly_units']['wind_speed_10m']=='m/s'
h=w['hourly'];assert len(h['time'])==8760
depth=[];fix=[]
for i,r in enumerate(grid):
 assert r['hourly']['time']==h['time'] and abs(r['latitude']-(37.4+.1*(i//6)))<.001 and abs(r['longitude']-(126.7+.1*(i%6)))<.001
 v=r['hourly']['snow_depth'];depth.append(v)
for i,v in enumerate(depth):
 if None in v:
  assert all(x is None for x in v)
  j=min([k for k,t in enumerate(depth) if None not in t],key=lambda k:math.hypot((k%6-i%6)*.793,k//6-i//6))
  assert i==0;depth[i]=depth[j];fix.append([i,j])
with (db/'Sky.bin').open('wb') as f:
 for i in range(8760):
  t=base+dt.timedelta(hours=i);assert h['time'][i]==t.strftime('%Y-%m-%dT%H:00')
  vals=[h[k][i] for k in ('temperature_2m','precipitation','rain','snowfall','cloud_cover','wind_speed_10m','wind_direction_10m')]
  f.write(struct.pack('<9f24H',*vals,*solar(t),*[round(x[i]*1000) for x in depth]))
lines=json.load((ref/'seoul-subway.json').open())['lines']
station={};excluded=set()
for p in csvrows('metro.csv'):
 if not p[3].isdigit() or not p[2]:continue
 code=int(p[3]);line=p[2][0];name=p[4].split('(')[0]
 if code==409:name='불암산'
 key={'서울역':'서울','자양':'뚝섬유원지'}.get(name,name)
 pt=lines[line]['stations'][key]
 if not(-19000<pt[0]<19000 and -15000<pt[1]<17000):excluded.add(code);continue
 if code not in station:station[code]=[name,line,pt,np.full((365,20,2),65535,dtype='<u2')]
 a=station[code][3];d=day(p[1]);j=['승차','하차'].index(p[5])
 assert 0<=d<365 and (a[d,:,j]==65535).all() and station[code][0]==name
 a[d,:,j]=list(map(int,p[6:26]))
manifest=[]
with (db/'Station.bin').open('wb') as f:
 f.write(struct.pack('<ii',0x4d455431,len(station)))
 for code,(name,line,pt,a) in sorted(station.items()):
  missing=int((a==65535).sum())
  assert (a[a!=65535]<65535).all()
  manifest.append(dict(code=code,name=name,line=line,xy=pt,missing=missing))
  f.write(struct.pack('<iff',code,*pt));f.write(a.tobytes())
put('Stations.json',manifest)
print('Stations',len(manifest),len(excluded),'missing bins',sum(r['missing'] for r in manifest))
events=[];seen=set()
for row in csvrows('OA-23041.csv'):
 if len(row)!=25 or not row[17].startswith('2025-') or not row[20] or not row[21]:continue
 title=row[3].strip();at=row[5].strip();time=row[24].strip()
 try:d=day(row[17]);e=day(row[18]);x,y=xy(row[20],row[21])
 except ValueError:continue
 if abs(x)>18500 or abs(y)>16300 or '온라인' in at or '일대' in at:continue
 if title=='2025 서울라이트 광화문':
  # City event calendar. Separate Friday/Saturday closing time. Use plaza footprint as catchment, not the map pin.
  for t in range(d,min(e,364)+1):
   events.append(dict(day=t,begin=1050,end=1440 if t==364 else 1320 if (t+2)%7 in (4,5) else 1290,xy=[-16,121],type=1,title=title,venue=at))
  continue
 match=re.fullmatch(r'(\d\d?):(\d\d)\s*[~-]\s*(\d\d?):(\d\d)',time)
 if not match or d!=e:continue
 a,b,c,l=map(int,match.groups());begin=a*60+b;end=c*60+l
 if b>=60 or l>=60 or not (0<=begin<end<=1440):continue
 if (x,y,d,begin) in seen:continue
 seen.add((x,y,d,begin));events.append(dict(day=d,begin=begin,end=end,xy=[x,y],type=0,title=title,venue=at))
events.sort(key=lambda r:r['day'])
assert sum(e['type'] for e in events)==20
with (db/'Agenda.bin').open('wb') as f:
 f.write(struct.pack('<i',len(events)))
 for e in events:f.write(struct.pack('<iiii2f',e['day'],e['begin'],e['end'],e['type'],*e['xy']))
put('Events.json',events)
put('Year.json',dict(inputs={p.name:hashfile(p) for p in [src/'weather2025.json',src/'snow2025.json',src/'metro.csv',src/'OA-23041.csv',ref/'seoul-subway.json']},missingSnowCells=fix,excludedStations=sorted(excluded),events=len(events)))
print('Scheduled sessions',len(events),'weather',len(h['time']))
