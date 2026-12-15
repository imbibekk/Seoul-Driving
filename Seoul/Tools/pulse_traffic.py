"""Run with a folder containing TOPIS 2025 count1..12 and speed1..12.xlsx. Aggregate in KST; never fill a missing observation with zero."""
from pathlib import Path
import datetime,openpyxl as xl,numpy as np,sys,hashlib,json,collections,math,os,time,zipfile
folder=Path(sys.argv[1]);cache=folder/'traffic';cache.mkdir(exist_ok=True)
def tod(d):
 d=str(d)[:8]
 return (datetime.date(int(d[:4]),int(d[4:6]),int(d[6:]))-datetime.date(2025,1,1)).days
def xy(lat,lon):return [round((float(lon)-126.977)*111320*math.cos(math.radians(37.574)),2),round((37.574-float(lat))*111320,2)]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def one(mode,m):
 fn=folder/f'{mode}{m}.xlsx';dest=cache/f'{mode}{m}.json'
 if dest.exists() and json.load(dest.open())['sha']==sha(fn):return
 x=xl.load_workbook(fn,data_only=True,read_only=True)
 speed=mode=='speed';sheet=x.worksheets[0 if speed else 1]
 head=next(sheet.values);idx=head.index('링크아이디' if speed else '지점번호');start=head.index('~01시' if speed else '0시')
 sites={}
 if not speed:
  inf=next(x.worksheets[2].values);i=inf.index("위도");label=inf.index("지점명칭")
  for row in x.worksheets[2].iter_rows(min_row=2,values_only=True):
   try:u,v=xy(row[i],row[i+1])
   except (ValueError,TypeError):continue
   if abs(u)<30000 and abs(v)<24000:sites[row[0]]=[row[label],u,v]
 records={};nums=0
 for row in sheet.iter_rows(min_row=2,values_only=True):
  if not row[0] or not row[idx]:continue
  d=tod(row[0]);assert 0<=d<365
  vs=[a if isinstance(a,(float,int)) and (0<a<=160 if speed else 0<=a<=30000) else -1 for a in row[start:start+24]]
  if len(vs)!=24 or max(vs)<0:continue
  key=str(row[idx]);meta=[row[2],row[11],row[7]] if speed else sites.get(row[idx])
  if meta is None:continue
  if key not in records:records[key]=[meta,np.zeros((2,24)),np.zeros((2,24),dtype=int)]
  _,s,c=records[key];k=int((d+2)%7>=5)
  for h,v in enumerate(vs):
   if v>=0:s[k,h]+=v;c[k,h]+=1;nums+=1
 assert len(records)> (1500 if speed else 50)
 packed={k:[meta,s.round(3).tolist(),c.tolist()] for k,(meta,s,c) in records.items()}
 print(mode,m,len(records),nums,flush=True)
 dest.write_text(json.dumps(dict(sha=sha(fn),n=nums,rows=packed),ensure_ascii=False,separators=(',',':')))
for mode in ['count','speed']:
 for month in [12]+list(range(1,12)):
  one(mode,month)
