"""Join by Seoul crossing management number before making spatial comparisons."""
from atlas_lib import *
import csv,openpyxl,pyproj
src=Path(sys.argv[2])
a=src/'OA-22906/crosswalks-gu.csv';b=src/'OA-23081/crosswalks.xlsx'
tr=pyproj.Transformer.from_crs(5186,4326,always_xy=True)
sx=111320*math.cos(math.radians(37.574))
def coord(x,y):return [(float(x)-126.977)*sx,(37.574-float(y))*111320]
ws=openpyxl.load_workbook(b,read_only=True,data_only=True).active
sites={id:(gu,controlled,coord(*tr.transform(float(x),float(y)))) for _,gu,id,_,_,controlled,_,x,y in ws.iter_rows(min_row=2,values_only=True) if id and x and y}
xref={}
with a.open(encoding='cp949') as f:
 for r in csv.DictReader(f):
  k=r['횡단보도관리번호']
  if k not in sites or sites[k][0]!=r['시군구명']:continue
  try:pt=coord(r['경도'],r['위도'])
  except ValueError:continue
  if math.dist(pt,sites[k][2])<15 and (r['보행등유무']=='Y')==(sites[k][1]=='유'):
   xref[k]=[xy(pt),xy(sites[k][2])]
print(len(xref),np.median([np.subtract(i,j) for i,j in xref.values()],axis=0))
save(cache/'xref.json',xref)
save(out/'Registers.json',{p.name:sha(p) for p in (a,b)})
