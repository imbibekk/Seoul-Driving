"""Audit all 26 journeys, archive the in-game frames and build a local, offline route viewer."""
from pathlib import Path
from PIL import Image,ImageStat
import json,math,re,sys,gzip,hashlib,shutil
base=Path(__file__).resolve().parents[1]
ref=base/'Reference'
source=base/'Source/Seoul/Private'
log=Path(sys.argv[1]).read_text(errors='replace')
out=Path(sys.argv[2])
assert not re.search(r'RIDER_FAILED|Fatal error|Assertion failed|Ensure condition failed',log)
finish=re.search(r'CURB_END 26 fixtures (\d+) red (\d+) (.+)',log)
assert finish and min(map(int,finish.groups()[:2]))>0
folder=Path(finish[3].strip())
assert 'RIDER_MANUAL ' in log and 'RED_ROAD ' in log
assert re.search(r'RIDER_MANUAL [\d.]+ 96.00',log)
places=json.loads((ref/'Cafes/Places.json').read_text())
assert len(places)==len(set(p['district'] for p in places))==25
sites=(source/'CoffeePlaces.inl').read_text().splitlines()
for i,p in enumerate(places):
 assert p['number']==i+1 and p['label'] in sites[i]
 assert abs(math.dist(p['at'],p['source']['position'])-p['offset_m'])<.002
 assert p['source']['floor'] in (0,1) and p['tile']==sites[i].split('{')[1].split(', ')[0]+'_'+sites[i].split(', ')[1]
with gzip.open(ref/'Real/Records.jsonl.gz','rt') as f:
 block=next(json.loads(line) for line in f if line.startswith('["-6_2",230,'))
assert block[10]==533604 and block[12:14]==['잔다리로','32'] and block[3]==28.9
places.append(dict(district='Mapo-gu · Hongdae',label='무신사 개러지',tile='-6_2',block=230,at=[-5050.025,2502.725]))
field=json.loads((ref/'Streets/Field.json').read_text())
points=field['nodes']
assert len({n[0] for n in points})==len(points) and len(field['red_road'])==5
cpp=(source/'StreetSurvey.inl').read_text().splitlines()[2:2+len(points)]
for row,(_,kind,x,y) in zip(cpp,points):
 assert row.strip()=='{%s,%s,%s},'%(x,y,kind)
rides=(source/'CurbRoutes.inl').read_text().splitlines()
trips=re.findall(r'RIDER_OK (\d+) ([\d.]+) ([\d.]+) (\d+) stores (\d+)',log)
assert len(rides)==len(trips)==26 and sorted(int(t[0]) for t in trips)==list(range(26))
out.mkdir(parents=True,exist_ok=True)
files={}
def capture(name):
 f=folder/name
 with Image.open(f) as im:
  assert im.size==(1440,810)
  region=im.crop((430,160,1010,600)).convert('L')
  assert ImageStat.Stat(region).stddev[0]>3 and region.getextrema()[1]>35,name
 files[name]=hashlib.sha256(f.read_bytes()).hexdigest()
 shutil.copyfile(f,out/name)
maps=json.loads((ref/'Streets/Rides.json').read_text())
assert len(maps)==26
entries=[]
for index,metres,seconds,stars,stores in trips:
 i=int(index)
 p=places[i]
 length=float(rides[i].split('}')[0].split(',')[-1])
 assert p['label'] in rides[i] and abs(length-float(metres))<.06
 route=maps[i]
 assert abs(length-route['metres'])<.08
 assert abs(sum(math.dist(a,b) for a,b in zip(route['points'],route['points'][1:]))-length)<.12
 assert route['roads'] and math.dist(p['at'],route['points'][-1])<40
 assert int(stores)>0 and 1<=int(stars)<=3 and 0<float(seconds)<290
 shots=['Intro','Road','Street']+(['Stairs'] if i==25 else [])+['Counter']
 for pose in shots:capture(f'Run_{i:02d}_{pose}.png')
 entries.append(dict(id=i,shop=p['label'],district=p['district'],tile=p['tile'],block=p['block'],offset=p.get('offset_m'),
                     metres=length,seconds=float(seconds),stars=int(stars),views=shots))
capture('RedRoad.png')
assert len(set(files.values()))==len(files)==106
import wave,struct
levels={}
for name in ['Road','Stairs','Counter']:
 data=(folder/(name+'.pcm')).read_bytes()
 assert len(data)==192000
 peak=max(abs(i[0]) for i in struct.iter_unpack('<h',data))
 assert peak>15
 levels[name]=peak
 with wave.open(str(out/(name+'.wav')),'wb') as f:
  f.setparams((2,2,24000,0,'NONE','not compressed'))
  f.writeframes(data)
report=dict(audio_peak=levels,routes=entries,total_m=round(sum(r['metres'] for r in entries),2),osm_candidates=len(points),
            red_road=list(field['red_road']),sha256=files)
(out/'Summary.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
template=(base/'Tools/shift.html').read_text()
(out/'index.html').write_text(template.replace('__MAPS__',json.dumps(maps,separators=(',',':'))).replace('__JOBS__',json.dumps(entries,ensure_ascii=False).replace('<','\\u003c')))
print('RIDER_CHECK_OK',len(entries),report['total_m'],len(files),out)
