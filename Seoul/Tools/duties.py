"""Choose contiguous short driver duties from the installed passenger-service records."""
from pathlib import Path
import struct,zlib,numpy as np,json
root=Path(__file__).resolve().parents[1]
folder=root/'Content/Metro';ref=root/'Reference'/'Duties';ref.mkdir(exist_ok=True)
raw=zlib.decompress((folder/'transit.bin').read_bytes()[4:])
magic,count=struct.unpack_from('<2i',raw);assert magic==0x53425431 and count==4340
rows=[r.split('|') for r in (folder/'services.txt').read_text().splitlines()]
assert len(rows)==count
legs=[];addr=8
for i,r in enumerate(rows):
 n,m,a,b=struct.unpack_from('<iiff',raw,addr);addr+=16
 p=np.frombuffer(raw,dtype='<f4',count=n*2,offset=addr).reshape(-1,2).astype(float);addr+=8*n
 lamps=[struct.unpack_from('<fii',raw,addr+12*k) for k in range(m)];addr+=12*m
 s=np.r_[0,np.linalg.norm(np.diff(p,axis=0),axis=1).cumsum()]
 def at(t):return np.stack([np.interp(t,s,c) for c in p.T],axis=-1)
 def axis(t):
  d=at(t+1.65)-at(t-1.65);return d/np.linalg.norm(d)
 u=np.linspace(a,b,int((b-a)/3)+1);track=at(u);h=np.unwrap(np.arctan2(*(np.diff(track,axis=0).T[::-1])))
 turn=np.abs(np.diff(h))*180/np.pi
 legs.append(dict(idx=i,route=int(r[0]),line=int(r[1]),seq=int(r[2]),start=r[3],end=r[4],pickup=r[5],arrival=r[6],first=r[7],last=r[8],origin=int(r[9]),dest=int(r[10]),a=a,b=b,metres=round(b-a,2),lamps=[round(q-a,3) for q,g,k in lamps if a<q<b],startAxis=axis(a).tolist(),endAxis=axis(b).tolist(),track=track.round(3).tolist(),sharpest=float(turn.max()),bend=float(turn.sum())))
assert addr==len(raw)
areas=json.loads((root/'Reference'/'Cafes'/'Districts.json').read_bytes())['districts']
paired=[]
for l,r in zip(legs,legs[1:]):
 if l['route']==r['route'] and l['seq']+1==r['seq'] and l['end']==r['start'] and np.linalg.norm(np.subtract(l['track'][-1],r['track'][0]))<.276 and np.dot(l['endAxis'],r['startAxis'])>.995:paired.append([l,r])
from approaches import screen
clear=screen(folder,legs)
options=[]
for k,d in enumerate(areas):
 pool=[q for q in paired if q[0]['origin']==k]
 def score(q):
  turns=max(l['sharpest'] for l in q)
  length=sum(l['metres'] for l in q)
  signals=sum(len(l['lamps']) for l in q)
  return abs(length-545)+max(0,turns-6)*89+abs(sum(l['bend'] for l in q)-34)*1.4+abs(signals-1)*53+sum(max(0,181-l['metres'])*3 for l in q)+sum(130 for l in q for s in l['lamps'] if s<20 or abs(s-l['metres'])<22)
 pool.sort(key=score)
 print(k,d['name'],len(pool),[(l['idx'],l['line'],round(l['metres']),round(l['sharpest'],2),len(l['lamps'])) for l in pool[0]] if pool else '-')
 shortlist=pool[:10]
 known={tuple(q['start'] for q in pair) for pair in shortlist}
 for pair in pool[10:]:
  key=tuple(q['start'] for q in pair)
  if key in known or not all(q['idx'] in clear for q in pair):continue
  shortlist.append(pair);known.add(key)
  if len(shortlist)==22:break
 print(k,'clear choices',len(shortlist)-10)
 options.append(shortlist)
(ref/'Options.json').write_text(json.dumps(options,separators=(',',':'),ensure_ascii=False)+'\n')
settings=json.loads((ref/'Selection.json').read_bytes())
chosen=[choices[j] for choices,j in zip(options,settings,strict=True)]
(ref/'Shifts.json').write_text(json.dumps([dict(name=area['name'],legs=pair) for pair,area in zip(chosen,areas)],separators=(',',':'),ensure_ascii=False)+'\n')
(root/'Source/Seoul/Private/DutyLines.inl').write_text(','.join(str(l['idx']) for l,r in chosen)+'\n')
(root/'Source/Seoul/Private/DutyVariants.inl').write_text(',\n'.join('{'+','.join(str(q[0]['idx']) for q in pool)+'}' for pool in options)+'\n')
