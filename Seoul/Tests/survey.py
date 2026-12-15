"""Check every old value at its compiled byte address and export the revised near-field geometry as WGS84 GeoJSON."""
from pathlib import Path
import json,struct,zlib,hashlib,math,sys,collections
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';ref=root/'Reference/Survey'
read=lambda k:json.loads((ref/(k+'.json')).read_bytes())
stats=read('Audit');patch=(db/'Survey/Corrections.bin').read_bytes()
assert hashlib.sha256(patch).hexdigest()==stats['corrections']
code,towers,count=struct.unpack_from('<3i',patch)
assert code==0x53565231
offset=12+towers*20;diff={};fields=0
for i in range(count):
 f,n=struct.unpack_from('<32si',patch,offset);offset+=36;f=f.strip(b'\0').decode()
 contents=(db/f).read_bytes();assert hashlib.sha256(contents).hexdigest()==stats['original_files'][f]
 if f.startswith('Landscape/') or f=='lanes.bin' or '/' not in f and f!='world.bin':contents=zlib.decompress(contents[4:])
 data=bytearray(contents)
 for j in range(n):
  p,l,a,b=struct.unpack_from('<ii4s4s',patch,offset);offset+=16
  assert l in (1,4) and data[p:p+l]==a[:l] and b!=a
  data[p:p+l]=b[:l];fields+=1
 diff[f]=data
assert offset==len(patch) and fields==stats['counts']['fields']
bld={(r['tile'],r['index']):r for r in read('Buildings')};road={(r['tile'],r['index']):r for r in read('Roads')}
features=[];changed=collections.Counter();sx=111320*math.cos(37.574*math.pi/180)
def coords(seq):return [[round(126.977+x/sx,8),round(37.574-y/111320,8)] for x,y,*_ in seq]
def feature(k,points,record):
 q={i:v for i,v in record.items() if i not in ('pos','tags','links','why','old','new')}
 q.update(layer='Building' if k=='Polygon' else 'Road')
 if k=='LineString':
  for prefix in ('old','new'):
   for j,key in enumerate(['width_m','lanes','game_limit_kmh']):q[prefix+'_'+key]=record[prefix][j]
  q['evidence']=' / '.join(record['why']);q['links']=[m[0] for m in record['links']]
 features.append(dict(type='Feature',properties=q,geometry=dict(type=k,coordinates=points)))
for key in sorted({m for m,n in list(bld)+list(road)}):
 f=key+'.bin';data=diff[f] if f in diff else zlib.decompress((db/f).read_bytes()[4:])
 pos=50816
 def take(fmt):
  global pos
  values=struct.unpack_from('<'+fmt,data,pos);pos+=struct.calcsize('<'+fmt);return values
 for j in range(take('i')[0]):
  h,kind,nr,nv,ni=take('fiiii')
  if (key,j) in bld:
   m=bld[key,j];assert abs(m['height']-h)<.005 and min(m['overlap'])>=.72
   if m['floors']:
    st='Styles/'+f
    assert (diff[st] if st in diff else (db/st).read_bytes())[4*j]==m['floors']
   rings=[];first=0
   for end in struct.unpack_from('<%di'%nr,data,pos):
    ring=coords(struct.iter_unpack('<2f',data[pos+4*nr+first*8:pos+4*nr+end*8]))
    rings.append(ring+[ring[0]]);first=end
   feature('Polygon',rings,m);changed[m['method']]+=1
  pos+=nr*4+nv*8+ni*4
 b='Boulevard/'+f;paint=diff[b] if b in diff else (db/b).read_bytes();p=8
 for i in range(take('i')[0]):
  w,flag,n,c=take('fiii');limit,parts=struct.unpack_from('<ii',paint,p+8);p+=16+parts*8
  if (key,i) in road:
   r=road[key,i];assert abs(w-r['new'][0])<.01 and [n,limit]==r['new'][1:] and not flag&3
   feature('LineString',coords(struct.iter_unpack('<3f',data[pos:pos+12*c])),r)
   for j,item in enumerate(['width','lanes','limit']):changed[item]+=int(r['new'][j]!=r['old'][j])
  pos+=12*c
assert len(features)==len(bld)+len(road)
assert len({m['record'] for m in bld.values()})==len(bld)
print('Verified',len(features),'mapped features and',fields,'field edits',changed)
print('Central window',sum(m['district_core'] for m in bld.values()),sum(abs(r['pos'][0])<650 and abs(r['pos'][1])<850 for r in road.values()))
if len(sys.argv)>1:
 Path(sys.argv[1]).write_text(json.dumps(dict(type='FeatureCollection',features=features),ensure_ascii=False,separators=(',',':')))
