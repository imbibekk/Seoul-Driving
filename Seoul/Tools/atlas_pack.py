"""Compile one independently verifiable stream per game tile. Directions run east/south."""
from atlas_lib import *
choices=read(cache/'choice.json');glyphs=read(root/'Reference/Metro/Shopfronts.json')['glyphs']
picks=[0,2,3,0,0,1,0,1,1,1,6,1,6,0,0,1,3,0,0,9,5,3,3,3,4]
counts=[collections.Counter() for _ in regions]
def rows(k):return read(out/(k+'.json'))
cross=rows('Crosswalks');lanes=rows('RoadFinish');grounds=rows('Spaces');courts=rows('Courts')
# Inventory the prior, verified survey separately.
for source,key in [('Buildings','survey_buildings'),('Roads','survey_roads')]:
 for q in read(root/'Reference/Survey'/(source+'.json')):
  i=district(q['pos'])
  if i>=0:counts[i][key]+=1
# Every stop also gets a ground view and a verified road crossing in its own district.
start=[];tour=bytearray(struct.pack('<ii',0x41544731,25))
registered={(q[0],q[1]):q for q in rows('Heights')}
for i,site in enumerate(regions):
 rank,front,eye,area=choices[str(i)][picks[i]]
 t,index,d,tag,name,mid,vec,edge,width,h,fl,observed=front
 local=[q for q in courts if q[1]==i]
 assert local and d==i
 court=max(local,key=lambda q:((q[3]==3)*10+min(1.,q[6]/50)*12+min(2.,q[6]/q[7])-math.dist(mid,q[4])*.0005))
 mark=max((q for q in cross['rows'] if q[2]==i),key=lambda q:q[7]*.4+q[8]-math.dist(mid,q[5])*.0012-q[9])
 start.append(dict(registry=registered[t,index],district=site['name'],name=name,building=front,point=eye,area=area,court=court,crossing=mark))
 tour+=struct.pack('<3i17f',*map(int,t.split('_')),index,*eye,*mid,*vec,width,h,*court[4],*court[5],court[6],*mark[5],*mark[6])
 print(i,name,fl,h,len(local))
save(out/'Visits.json',start)
(dest/'Visits.bin').write_bytes(tour)
sections={t:[bytearray() for _ in range(9)] for t in tiles}
nums={t:[0]*9 for t in tiles}
def emit(t,k,fmt,*values):
 sections[t][k]+=struct.pack('<'+fmt,*values);nums[t][k]+=1
protected=set()
for palace in (db/'Courts').glob('*.bin'):
 data=palace.read_bytes();pos=8
 for _ in range(struct.unpack_from('<i',data,4)[0]):
  i,n=struct.unpack_from('<ii',data,pos)
  protected.add((palace.stem,i));pos+=32+n*40
 assert pos==len(data)
for t,i,d,rid,oid,new,floors,fit,old,at,use in rows('Heights'):
 counts[d]['confirmed_heights']+=1
 if (t,i) not in protected and abs(new-old)>.001:
  emit(t,0,'iff',i,old,new);counts[d]['refined_heights']+=1
for t,i,d,tag,body,roof,mat,p in rows('Materials'):
 emit(t,1,'4i',i,body,roof,{'glass':1,'brick':2,'stone':3,'concrete':4,'wood':5,'steel':6}.get(mat,0));counts[d]['finishes']+=1
for t,i,d,tag,kind,p,u,edge,w,gap in rows('Doors'):
 emit(t,2,'i5f',i,*p,*u,w);counts[d]['doors']+=1
for t,i,d,tag,name,p,u,j,length,h,fl,known in rows('Fronts'):
 codes=[glyphs.index(c) for c in name]
 emit(t,3,'i5fii'+'H'*len(codes),i,*p,*u,length,int(tag==start[d]['building'][3] and t==start[d]['building'][0]),len(codes),*codes)
 counts[d]['fronts']+=1
for t,i,d,way,surf,rgb,p,length in lanes['surfaces']:
 emit(t,4,'ii',i,rgb);counts[d]['paths']+=1
for t,i,d,way,p,u,mask,tag,lane in lanes['arrows']:
 emit(t,5,'4fi',*p,*u,mask);counts[d]['arrows']+=1
shapes={(r[0],r[1]):r for r in cross['rows']}
for t,i,d,uid,way,old,new,p,u,w in cross['positions']:
 q=shapes.get((t,i));counts[d]['crossings']+=1
 if q:counts[d]['boundaries']+=1
 centre,along,length,width=q[5:9] if q else (p,[-u[1],u[0]],w*2,3.12)
 emit(t,6,'i6f',i,*centre,*along,length,width)
for key in ['Trees','Furniture']:
 for t,d,tag,typ,p,u,source,info in rows(key):
  emit(t,7,'4fi',*p,*u,typ);counts[d][key.lower()]+=1
for t,d,tag,sport,p,u,length,width in courts:
 emit(t,8,'i6f',sport,*p,*u,length,width);counts[d]['lined_fields']+=1
for t,d,tag,typ,p,original,visible,info,startAt,n in grounds:
 counts[d]['spaces']+=1;counts[d][typ]+=1
files={}
for t in tiles:
 faces=(cache/(t+'.faces')).read_bytes();n=len(faces)//28;assert n*28==len(faces)
 buf=struct.pack('<11i',0x41544c31,*nums[t],n)+b''.join(sections[t])+faces
 f=dest/(t+'.bin');f.write_bytes(buf)
 files[t]=dict(sha256=hashlib.sha256(buf).hexdigest(),rows=nums[t]+[n])
total=sum(counts,collections.Counter())
stats=dict(districts=[dict(name=r['name'],**c) for r,c in zip(regions,counts)],totals=total,streams=files,visits=sha(dest/'Visits.bin'))
save(out/'Coverage.json',stats)
print(total)
