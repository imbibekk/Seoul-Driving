"""Offline reader independent of Unreal. Pass --raw DIR to check the public input tables too."""
import argparse,collections,csv,datetime,hashlib,json,math,struct
from pathlib import Path
root=Path(__file__).resolve().parents[1];doc=root/'Reference/Pulse';db=root/'Content/Metro/Pulse'
def read(k):return json.loads((doc/(k+'.json')).read_bytes())
def raw(k):return (db/(k+'.bin')).read_bytes()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def clock(t):return datetime.datetime(2025,1,1)+datetime.timedelta(hours=t)
stations=read('Stations');st=raw('Station');sky=raw('Sky');traffic=raw('Traffic');sites=raw('Sites');events=read('Events')
assert struct.unpack_from('<2i',st)==(0x4d455431,len(stations))
assert len(st)==8+len(stations)*29212
places={}
def find(code,day,col):return struct.unpack_from('<HH',st,places[code]+day*80+col*4)
for i,s in enumerate(stations):
 off=8+i*29212;code,x,y=struct.unpack_from('<iff',st,off)
 assert code==s['code'] and math.dist([x,y],s['xy'])<.005
 places[code]=off+12
 assert all(v<65535 for (v,) in struct.iter_unpack('<H',st[off+12:off+29212]))
assert len(places)==269
assert find(2534,138,3)==(549,13209) and find(2534,138,13)==(10206,1474) and find(2534,137,3)==(169,1121)
assert sum(find(2534,d,3)[1] for d in range(365) if (d+2)%7<5)//261==12080
assert len(sky)==8760*84
for row in struct.iter_unpack('<9f24H',sky):
 assert all(math.isfinite(v) for v in row) and max(row[9:])<2000
assert math.isclose(struct.unpack_from('<f',sky,4289*84+8)[0],9.7,abs_tol=.01)
ag=raw('Agenda');assert len(ag)==4+24*len(events)
for e,(d,a,b,f,x,y) in zip(events,struct.iter_unpack('<iiii2f',ag[4:])):
 assert [d,a,b,f]==[e[k] for k in ('day','begin','end','type')] and math.dist([x,y],e['xy'])<.005
fest=[e for e in events if e['type']]
assert len(fest)==20 and fest[0]['day']==345 and fest[-1]['end']==1440
assert all(e['begin']==1050 and e['end']==(1440 if e['day']==364 else 1320 if (e['day']+2)%7 in (4,5) else 1290) for e in fest)
sig,n,k,ns=struct.unpack_from('<4i',traffic)
meta=read('Traffic')
assert sig==0x544f5031 and [n,k,ns]==[meta[q] for q in ('sensors','speed_profiles','speed_samples')]
assert len(traffic)==16+584*n+576*k+16*ns
assert all(0<=i<k for x,y,h,i in struct.iter_unpack('<3fi',traffic[16+584*n+576*k:]))
assert min(traffic[16+584*n:16+584*n+576*k])>0
assert '세종대로 · 종로구' in meta['speed_references']
p=16+584*n+meta['speed_references'].index('세종대로 · 종로구')*576+11*48
assert traffic[p+3]>traffic[p+8]>traffic[p+18]
sig,s,b,l,t,nd=struct.unpack_from('<6i',sites);refs=read('Sites')
assert sig==0x53544531 and [s,b,l,t,nd]==[refs[q] for q in ('signal_points','active_crossing_banks','surface_light_candidates','tree_dimensions','exits')]
assert len(sites)==24+8*s+12*b+8*l+20*t+12*nd+84
xz=(db.parent/'crossings.bin').read_bytes()
used=set();seen=set()
signals=set(struct.iter_unpack('<ff',sites[24:24+8*s]))
for bank,x,y in struct.iter_unpack('<iff',sites[24+8*s:24+8*s+12*b]):
 assert bank not in used and (x,y) in signals and (x,y) not in seen
 used.add(bank);seen.add((x,y))
 a,c,u,v,r,d,lo,hi,on=struct.unpack_from('<9f',xz,8+36*(bank//2))
 assert on>1.5 and ((y-c)*u-(x-a)*v)*(2*(bank%2)-1)>r+.14
for x,y,j in struct.iter_unpack('<ffi',sites[-84-12*nd:-84]):
 assert math.dist([x,y],stations[j]['xy'])<=260.005
bus=raw('Stops');records=read('Platforms')
assert len(bus)==4+24*len(records)
for p,(x,y,*flags) in zip(records,struct.iter_unpack('<2f4i',bus[4:])):
 assert flags==p[3:] and any(flags) and math.dist(p[1:3],[x,y])<.005
print('Validated',len(stations),'station-line records, 8760 KST hours,',len(events),'sessions,',len(records),'platforms,',b,'signal banks and',ns,'road samples')
if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('--raw',type=Path);args=parser.parse_args()
 if args.raw:
  folder=args.raw
  for name,expected in {**read('Year')['inputs'],**meta['inputs'],**refs['hashes']}.items():
   f=next((p for p in [folder/name,folder.parent/'place-audit'/name,db.parent/name] if p.is_file()),None)
   assert f and sha(f)==expected,name
  verified=0
  with (folder/'metro.csv').open(encoding='cp949') as file:
   for r in csv.reader(file):
    if not r[3].isdigit() or int(r[3]) not in places:continue
    day=(datetime.date.fromisoformat(r[1])-datetime.date(2025,1,1)).days
    side=['승차','하차'].index(r[5])
    assert list(map(int,r[6:]))==[find(int(r[3]),day,h)[side] for h in range(20)]
    verified+=20
  assert verified==269*365*40
  weather=json.load((folder/'weather2025.json').open())['hourly']
  for i in range(8760):
   assert clock(i).strftime('%Y-%m-%dT%H:00')==weather['time'][i]
   row=struct.unpack_from('<9f',sky,i*84)
   assert all(abs(weather[k][i]-row[j])<.0001 for j,k in enumerate(['temperature_2m','precipitation','rain','snowfall','cloud_cover','wind_speed_10m','wind_direction_10m']))
  print('All source hashes,',verified,'passenger counts and hourly weather values agree')
