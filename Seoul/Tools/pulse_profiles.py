"""Bind traffic count profiles and segment speeds to the 2025 game city. Caches are from pulse_traffic and survey_sources."""
from pathlib import Path
import math,sys,json,collections,struct
import shapely as g
import numpy as np
src=Path(sys.argv[1]);geo=Path(sys.argv[2]);root=Path(__file__).resolve().parents[1]
out=root/'Reference/Pulse';db=root/'Content/Metro/Pulse'
stats={};digests={};volumes={};speeds={};meta={};sites={};prefixes=collections.defaultdict(collections.Counter)
for kind,table in [('count',volumes),('speed',speeds)]:
 total=0
 for m in range(1,13):
  data=json.load((src/'traffic'/f'{kind}{m}.json').open())
  digests[kind+str(m)+'.xlsx']=data['sha'];total+=data['n']
  for k,(q,s,c) in data['rows'].items():
   if kind=='count':
    if k in sites and math.dist(q[1:],sites[k][1:])>400:continue
    sites[k]=q
   else:
    if k in meta and q[0]!=meta[k][0]:continue
    meta[k]=q;prefixes[k[:3]][q[1]]+=1
   if k not in table:table[k]=np.zeros((2,12,48))
   table[k][:,m-1,:]=np.array([s,c]).reshape(2,48)
 stats[kind+'_valid_observations']=total
def profile(a):
 s,c=a.sum(axis=1)
 return s/np.maximum(c,1)
def smooth(a):
 s,c=a
 return (s+profile(a)*5)/(c+5)
pooled=collections.defaultdict(lambda:np.zeros((2,12,48)))
for k,a in speeds.items():pooled[meta[k][0],meta[k][1]]+=a
profiles=[];index={};segments=[];exact=0
for line in (geo/'roads.jsonl').open():
 i,(code,lanes,name,limit,typ,use,date),geom=json.loads(line)
 if limit<20 or not lanes or not code:continue
 p=g.from_wkb(geom)
 if p.length<12:continue
 if code in meta and name==meta[code][0] and .65<float(meta[code][2])/p.length<1.5:
  label=code;arr=speeds[code];exact+=1
 elif code[:3] in prefixes:
  district=prefixes[code[:3]].most_common(1)[0][0]
  if (name,district) not in pooled:continue
  label=name+' · '+district;arr=pooled[name,district]
 else:continue
 if label not in index:
  values=smooth(arr)
  if profile(arr).min()<=0:continue
  index[label]=len(profiles);profiles.append([label,np.clip(np.rint(values*2),1,254).astype('u1')])
 idx=index[label]
 for j in range(int(p.length//55)+1):
  t=min(p.length,(j+.5)*p.length/(int(p.length//55)+1));q=p.interpolate(t);r=p.interpolate(t+.5)
  segments.append((q.x,q.y,math.atan2(r.y-q.y,r.x-q.x),idx))
stations=[]
for k,a in volumes.items():
 if profile(a).min()<=0:continue
 name,x,y=sites[k]
 ratio=smooth(a)/max(np.percentile(profile(a),94),1)
 stations.append([k,name,x,y,np.clip(np.rint(ratio*150),0,255).astype('u1')])
assert len(stations)>=110 and len(profiles)>800
with (db/'Traffic.bin').open('wb') as f:
 f.write(struct.pack('<4i',0x544f5031,len(stations),len(profiles),len(segments)))
 for k,name,x,y,ratio in stations:f.write(struct.pack('<ff',x,y)+ratio.tobytes())
 for k,values in profiles:f.write(values.tobytes())
 for seg in segments:f.write(struct.pack('<3fi',*seg))
stats.update(sensors=len(stations),speed_profiles=len(profiles),speed_samples=len(segments),id_and_name=exact,volume_references=[s[:4] for s in stations],speed_references=[p[0] for p in profiles],inputs=digests)
(out/'Traffic.json').write_text(json.dumps(stats,ensure_ascii=False,indent=1))
print(list(stats.items())[:6])
for k,v in profiles:
 if '세종대로' in k:print(k,v[11,[3,8,18,32,42]]/2)
