"""Run with Python 3, NumPy and Pillow. No graphics hardware needed to audit probe tiles."""
from pathlib import Path
import sys, json, hashlib, struct, zlib, wave, re, shutil
import numpy as np
root=Path(__file__).resolve().parents[1]
def digest(buf):return hashlib.sha256(buf).hexdigest()
db=root/'Content/Metro'
field=json.loads((root/'Reference/Light/Transfer.json').read_text())
files=field['tiles']
assert len(files)==762 and set(files)=={q.stem for q in db.glob('*[0-9]_*[0-9].bin')}
edges={};count=0;delta=0;bad=0;total=0
for name,(sha,lo,hi,mean,flux) in files.items():
 data=(db/'Light'/(name+'.bin')).read_bytes()
 assert digest(data)==sha and struct.unpack('<I',data[:4])[0]==524288
 a=np.frombuffer(zlib.decompress(data[4:]),dtype='u1').reshape(2,256,256,4)
 sky=a[0,:,:,3]
 assert 0<lo==sky.min()<=sky.max()==hi and abs(sky.mean()/255-mean)<.000006 and int(a[1].sum())==flux
 x,y=map(int,name.split('_'))
 edges[x,y]=[np.take(a,ix,axis=ax) for ax in [2,1] for ix in [[2,3],[252,253]]]
for (x,y),e in edges.items():
 for i,k in [(0,(x+1,y)),(2,(x,y+1))]:
  if k not in edges:continue
  diff=np.abs(e[i+1].astype('i2')-edges[k][i]);delta=max(delta,int(diff.max()));bad+=int((diff>3).sum());total+=diff.size;count+=1
print('Tiles',len(files),'joins',count,'max channel difference',delta,'more than 3 codes',bad,'/',total,flush=True)
assert delta==0
if len(sys.argv)<2:sys.exit()
from PIL import Image
log=Path(sys.argv[1]).read_text(errors='ignore')
assert not re.search(r'STUDY_FAILED|LIGHT_MISSING|Failed to compile Material|Fatal error:|CITY_DATA_ERROR|CITY_TILE_BAD',log)
directory=Path(re.search(r'STUDY_OK 130 \d+ (.*)',log)[1].strip())
rows=re.findall(r'STUDY_FRAME (\d+) (\d+) (\d+) ([\d.-]+) ([\d.-]+) (\d+) (\d+) (\d+) (\d+)',log)
assert len(rows)==130
sky=np.fromfile(db/'Pulse/Sky.bin','<f4').reshape(8760,-1)
def metrics(a,b):
 diff=np.abs(a.astype('f4')-b)
 return dict(mean=round(float(diff.mean()),4),fraction=round(float((diff.max(2)>32).mean()),6))
dest=Path(sys.argv[2]) if len(sys.argv)>2 else root/'Saved'/'LightResults'
dest.mkdir(exist_ok=True,parents=True)
results=dict(tiles=len(files),joins=count,max_code_difference=delta,channels_over_3=bad,channels=total,sites=[])
for district in range(26):
 r=[rec for rec in rows if int(rec[0])==district]
 assert [int(q[2]) for q in r]==[2967,2967,2971,4196,2973]
 assert len({(q[3],q[4]) for q in r})==1
 captures=[];sha={}
 for i,row in enumerate(r):
  assert int(row[-2])>0 and (i<3 or int(row[6])>=1)
  f=directory/f'Study_{district:02d}_{i}.png'
  with Image.open(f) as im:
   assert im.size==(1440,810),im.size
   a=np.asarray(im.convert('RGB'))
  assert a.std()>8 and a.max()>80
  captures.append(a);sha[f.name]=digest(f.read_bytes());shutil.copyfile(f,dest/f.name)
 assert len(set(list(sha.values())[1:]))==4
 change=metrics(captures[0],captures[1])
 pcm=(directory/f'Study_{district:02d}_3.png.pcm').read_bytes()
 samples=np.frombuffer(pcm,dtype='<i2').astype(float).reshape(-1,2)
 assert samples.shape==(35840,2) and np.abs(samples).mean()>1 and (np.abs(samples)>=32767).mean()<.001
 audio=dest/f'Audio_{district:02d}.wav'
 with wave.open(str(audio),'wb') as w:
  w.setnchannels(2);w.setsampwidth(2);w.setframerate(24000);w.writeframes(pcm)
 sha[audio.name]=digest(audio.read_bytes())
 site=dict(id=district,x=float(r[0][3]),y=float(r[0][4]),scraps=int(r[1][5]),shadow_lamps=int(r[3][6]),detail_refresh=change,audio_lr_rms=round(float(np.mean((samples[:,0]-samples[:,1])**2)**.5),2),hashes=sha)
 results['sites'].append(site)
 print(district,site['scraps'],change,site['audio_lr_rms'])
(dest/'Results.json').write_text(json.dumps(results,indent=2)+'\n')
assert sum(s['audio_lr_rms']>1 for s in results['sites'])>=20
assert all(s['detail_refresh']['mean']<4 and s['detail_refresh']['fraction']<.035 for s in results['sites'])
print('LIGHT_CHECKS_OK')
