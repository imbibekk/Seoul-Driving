"""Extract ordered stops on Seoul's three-digit lines from the OA-1095 workbook."""
import openpyxl,sys,json,math,hashlib,re,collections
import shapely as g
from pathlib import Path
import numpy as np
file=Path(sys.argv[1]);dest=Path(sys.argv[2]);dest.mkdir(exist_ok=True)
ref=Path(sys.argv[3])/'public/data/seoul/manifest.json'
m=json.loads(ref.read_bytes());geo=g.Polygon(m['boundary'][0]).buffer(0);g.prepare(geo)
groups=collections.defaultdict(list)
rows=list(openpyxl.load_workbook(file,read_only=True,data_only=True).active.values)
assert rows[0][:5]==('ROUTE_ID','노선명','순번','NODE_ID','ARS_ID')
for route,num,n,node,ars,name,x,y in rows[1:]:
 if not re.fullmatch('[1-9][0-9]{2}',str(num)) or not x or not y:continue
 p=((float(x)-126.977)*111320*math.cos(math.radians(37.574)),(37.574-float(y))*111320)
 groups[int(route)].append((int(n),int(num),int(node),str(ars).zfill(5),name,*p))
out=[];data={}
for route,stops in sorted(groups.items()):
 stops.sort()
 for i,(n,num,node,ars,name,x,y) in enumerate(stops):
  if not g.contains_xy(geo,x,y):continue
  data[str(node)]=[ars,name,round(x,3),round(y,3)]
  def direction(offset):
   if i+offset<0 or i+offset>=len(stops):return 0.,0.
   a,b=stops[i+offset][-2:];l=max(1.,math.hypot(a-x,b-y))
   return offset*(a-x)/l,offset*(b-y)/l
  u,v=direction(-1);a,b=direction(1)
  dx,dy=u+a,v+b
  if math.hypot(dx,dy)<.65:dx,dy=a,b
  out.append((route,num,n,node,x,y,dx,dy))
  if num==708 and (ars=='01118' or abs(x)<350 and abs(y)<800):print(num,n,ars,name,round(x),round(y))
print(len(rows)-1,'rows',len(groups),'lines',len(out),'in boundary',len(data),'nodes')
(dest/'stops.txt').write_text(''.join(' '.join(map(str,r))+'\n' for r in out))
(dest/'stops.json').write_text(json.dumps(data,ensure_ascii=False))
(dest/'source.json').write_text(json.dumps(dict(url='https://data.seoul.go.kr/dataList/OA-1095/F/1/datasetView.do',date='2026-11-02',file='서울시버스노선별정류소정보(20261102).xlsx',sha256=hashlib.sha256(file.read_bytes()).hexdigest(),rows=len(rows)-1,three_digit_routes=len(groups),stops=len(data),districts=m['districts']),ensure_ascii=False))
