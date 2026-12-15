"""Pick dispersed routes for Shift + I and inspection views. Each has a label on its named street and a registered pitched roof."""
from atlas_lib import *
work=Path(sys.argv[2]);picked=[];best=read(work/'views.json')
for d,area in enumerate(regions):
 rows=best[str(d)];chosen=[]
 while rows and len(chosen)<12:
  def score(q):
   _,t,i,p,u,h,mid,name,nr,roof,w,gap=q
   rank=min(gap,5)*1.45+(roof==1)*2+min(w,10)*.48-abs(6.4-h)*.79+q[0]*.11
   return rank+min([math.dist(p,a[3])*.007 for a in chosen]+[22.])-5*sum(name==a[7] for a in chosen)
  top=max(rows,key=score);chosen.append(top)
  rows=[r for r in rows if math.dist(r[3],top[3])>170]
 print(area['name'],len(chosen))
 assert len(chosen)>0
 for j,item in enumerate(chosen):picked.append([d,j]+item)
items=sorted(picked,key=lambda a:(a[1],a[0]))
result=root/'Reference/Real/Starts.json'
if result.exists():
 passed={(t,i) for t,i,_,_ in read(result)['passed']}
 items=[r for r in items if (r[3],r[4]) in passed]
 assert len(items)==len(passed)
buf=bytearray(struct.pack('<2i',0x574c4b32,len(items)))
for d,j,_,t,i,p,u,h,mid,name,nr,roof,w,gap in items:
 buf+=struct.pack('<4i9f',d,*map(int,t.split('_')),i,*p,*u,*mid,h,w,gap)
(db/'LocalWalks.bin').write_bytes(buf)
save(root/'Reference/Real/Walks.json',items)
