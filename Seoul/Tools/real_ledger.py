"""Join city OA-22424 to source parcels and the built game, without using nearest-neighbour address transfer."""
from atlas_lib import *
import csv,gzip
work=Path(sys.argv[2]);src=work/'ledger.csv';proof=root/'Reference/Real'
def number(v):
 try:return float(v)
 except ValueError:return 0
def code(s):return re.sub(r'\s+','',s)
def roof(a,b):
 # Tiled slab outweighs the generic concrete code. Avoid inferring pitch from a bare concrete or steel description.
 if a=='기와' or re.search('기와|와즙|와지붕|너와|洋瓦|瓦葺',b):return 1
 if a=='슬레이트' or re.search('슬레이트|스레트|슬레트',b):return 2
 if re.search('경사|박공|모임지붕|물매|勾配',b):return 3
 if re.search('평스라|평슬라|평스래|평슬래|평지붕|평옥|평면|평탄',b):return 4
 if a=='(철근)콘크리트':return 5
 if re.search('판넬|패널|징크|철판|함석|칼라강판',b):return 6
 return 0
registry=collections.defaultdict(list)
groups=collections.Counter()
with src.open(encoding='cp949',errors='replace',newline='') as f:
 reader=csv.reader(f);hdr=next(reader)
 assert hdr[9]=='새주소도로코드명' and hdr[29]=='지붕코드명' and hdr[36]=='높이' and hdr[52]=='사용승인일자'
 for j,r in enumerate(reader,1):
  if len(r)!=len(hdr) or not r[4].isdigit() or r[3] not in ('대지','산'):continue
  key=code(r[1]+r[2]),r[3]=='산',int(r[4]),int(r[5] or '0')
  name=code(r[9]) if r[11]=='지상' and r[12].isdigit() and int(r[12]) and '�' not in r[9] else ''
  nr=(r[12]+('-'+r[13] if number(r[13]) else '')) if name else ''
  reg=(j,r[14],r[27],r[25],r[52],round(number(r[22]),2),number(r[36]),code(r[17]),int(number(r[34])),int(number(r[35])),name,nr,roof(r[29],r[30]),r[29],r[30],r[18])
  registry[key].append(reg)
  groups[r[-1][:10]]+=1
print('Register',j,groups.most_common(3));assert j>500000 and len(r)==len(hdr)
owners=collections.Counter();links=collections.Counter()
for line in (work/'links').open():
 r=json.loads(line);owners[r[8]]+=1;links[r[0],r[1]]+=1
matches={};used=collections.Counter()
for i,s in enumerate((work/'survey').open()):
 if owners[i]!=1:continue
 oid,pnu,place,lot,use,material,date,gross,h,dong,fl,under=json.loads(s)
 if len(pnu)!=19 or not pnu.isdigit() or pnu[10] not in '12':continue
 key=code(place),pnu[10]=='2',int(pnu[11:15]),int(pnu[15:19])
 cand=[]
 for c in registry.get(key,()):
  row,serial,u,m,d,a,height,label,f,b,name,nr,roofid,cat,detail,main=c
  if (use and u and use!=u) or (material and m and material!=m) or (date and d and d!=date):continue
  if fl and f and fl!=f or h and height and abs(h-height)>.06 or under and b and under!=b:continue
  if dong and label and code(dong)!=label:continue
  if gross and a and abs(gross-a)>.11:continue
  area=gross>0 and a>0 and abs(gross-a)<=.11
  dated=bool(date and date==d and fl and fl==f and use==u and material==m)
  if not (area or dated):continue
  if not area and len(registry[key])>1 and not (dong and code(dong)==label):continue
  cand.append([row,serial,name,nr,roofid,cat,detail,f,height,main=='주건축물',1 if area else 2,d,material])
 if len(cand)==1:
  used[cand[0][0]]+=1;matches[i]=cand[0]
del registry
cc=collections.Counter()
with gzip.open(proof/'Records.jsonl.gz','wt',encoding='utf8',compresslevel=5) as o:
 for s in (work/'links').open():
  r=json.loads(s);c=matches.get(r[8])
  if not c or used[c[0]]!=1 or links[r[0],r[1]]!=1:continue
  cc[c[4]]+=1
  o.write(json.dumps(r+c,ensure_ascii=False,separators=(',',':'))+'\n')
print('Unique',sum(cc.values()),cc)
save(proof/'Source.json',dict(**read(work/'raw.json'),source='https://data.seoul.go.kr/dataList/OA-22424/S/1/datasetView.do',sha256=sha(src),records=j,dates=groups,geometry_candidates=sum(owners.values()),matched=sum(cc.values()),headers=hdr))
