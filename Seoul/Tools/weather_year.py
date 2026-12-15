"""Compile local Korean civil time and the sun direction in the game's east/south frame."""
from datetime import datetime,timedelta,timezone
from math import pi,sin,cos,tan,atan2,asin,radians,degrees
from pathlib import Path
import hashlib,json,struct
base=Path(__file__).resolve().parents[1];src=base/'Reference/Weather'
url='https://archive-api.open-meteo.com/v1/archive?latitude=37.5665&longitude=126.978&start_date=2024-01-01&end_date=2024-12-31&hourly=temperature_2m,precipitation,rain,snowfall,cloud_cover,wind_speed_10m,wind_direction_10m&wind_speed_unit=ms&timezone=Asia%2FSeoul&models=era5'
raw=(src/'Seoul2024.json').read_bytes()
d=json.loads(raw);h=d['hourly']
assert d['utc_offset_seconds']==32400 and d['timezone']=='Asia/Seoul' and all(len(a)==8784 for a in h.values())
assert list(d['hourly_units'].values())==['iso8601','°C','mm','mm','cm','%','m/s','°']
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
start=datetime(2024,1,1,tzinfo=timezone(timedelta(hours=9)))
binary=bytearray(struct.pack('<II',0x534b5931,8784));events=[]
for i in range(8784):
 dt=start+timedelta(hours=i);assert dt.strftime('%Y-%m-%dT%H:00')==h['time'][i]
 a,b=solar(dt)
 vals=[h[k][i] for k in list(h)[1:]]+[a,b]
 binary.extend(struct.pack('<9f',*vals))
for title,s in [('Summer downpour','08-21T09'),('Winter snow','02-21T09'),('Spring evening','05-05T20'),('Clear afternoon','06-19T15'),('Rain after dark','09-20T22'),('January flurries','01-06T20'),('Autumn morning','10-03T08'),('First light','07-18T06')]:
 i=h['time'].index('2024-'+s+':00')
 events.append(dict(title=title,index=i,**{k:v[i] for k,v in h.items()}))
assert len(binary)==8+36*8784
(base/'Content/Metro/weather.bin').write_bytes(binary)
(base/'Source/Seoul/Private/MetroDays.inl').write_text(''.join(' {'+str(q['index'])+',TEXT("'+q['title']+'")},\n' for q in events))
report=dict(source='Open-Meteo Historical Weather API / ERA5',url=url,source_sha256=hashlib.sha256(raw).hexdigest(),data_sha256=hashlib.sha256(binary).hexdigest(),cell=[d['latitude'],d['longitude']],hours=8784,units=d['hourly_units'],events=events)
(src/'Guide.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
for ev in events:print(ev['index'],ev['time'],ev['rain'],ev['snowfall'],ev['cloud_cover'])
