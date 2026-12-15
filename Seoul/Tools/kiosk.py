"""Original bilingual graphic for the 1.01 m by 1.549 m Exit 9 kiosk.
The stored map uses metres east and south. Keep that aspect on the printed face.
"""
from PIL import Image,ImageDraw,ImageFont
import json
from pathlib import Path
def build(osm,destination):
 W=1536;H=round(W*1.549/1.01)
 ink='#14293a';white='#fffef8';red='#d73138';green='#169557'
 page=Image.new('RGB',(W,H),'#eeede5')
 paint=ImageDraw.Draw(page)
 unit=1.66
 def xy(p):
  return round(W/2+(p[0]-53)*unit),round(1104+(p[1]+4)*unit)
 def rect(x,y,w,h,c):paint.rectangle((x,y,x+w-1,y+h-1),fill=c)
 def circle(x,y,r,c):paint.ellipse((x-r,y-r,x+r,y+r),fill=c)
 def txt(x,y,t,size,c=ink,index=5,anchor='lm',halo=0):
  f=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',size,index=index)
  paint.text((x,y),t,anchor=anchor,font=f,fill=c,stroke_width=halo,stroke_fill=white)
 for outline,kind,color in [(osm['green'],'green','#9dcca0'),(osm['buildings'],'building','#c8c9c5')]:
  for path,*rest in outline:
   if len(path)<3:continue
   if kind=='building' and not any(-448<p[0]<545 and -537<p[1]<545 for p in path):continue
   paint.polygon([xy(q) for q in path],color)
 for p,w,name,one,ident,kind,bridge in sorted(osm['roads'],key=lambda a:a[1]):
  if len(p)<2 or not any(-520<x<600 and -620<y<630 for x,y in p):continue
  line=[xy(q) for q in p]
  color='#ffda88' if w>=14 else '#fff2c7' if w>=9 else white
  if kind in ('path','footway','pedestrian','cycleway'):color='#e9e6d7'
  paint.line(line,fill=color,width=max(2,round(unit*w)),joint='curve')
 for x,y,n,lines,*_ in osm['stops']:
  u,v=xy((x,y))
  if not lines:continue
  circle(u,v,12,white);circle(u,v,9,'#3575b6')
 # Short diagram of the two connecting platforms, with line colours for wayfinding.
 a,b,c=sorted([xy(p) for p in osm['stations'] if p[2]=='홍대입구'])
 for center,col,delta in ((a,green,(110,-102)),(b,'#1f9d9f',(105,89)),(c,'#2163b2',(110,90))):
  x,y=center;dx,dy=delta
  paint.line((x-dx,y-dy,x+dx,y+dy),fill=col,width=15)
  circle(x,y,16,white);circle(x,y,10,col)
 for x,y,t in [(-138,-238,'동교로'),(-252,107,'양화로'),(-51,183,'홍익로'),(244,246,'와우산로'),(385,-420,'신촌로'),(-142,294,'어울마당로')]:
  u,v=xy((x,y));txt(u,v,t,31,'#524d45',6,'mm',4)
 for key,node in osm['sites'].items():
  u,v=xy(node['point']);circle(u,v,12,white);circle(u,v,8,'#a75123')
  txt(u+17,v,node['name'],32,'#753313',6,'lm',4)
 u,v=xy((-4.65,-124.99))
 txt(u-110,v-42,'홍대입구역',52,ink,7,'rm',6)
 txt(u-110,v+8,'Hongik Univ.',36,ink,6,'rm',4)
 for p in osm['exits']:
  u,v=xy(p)
  if not 22<u<W-22 or not 259<v<1890:continue
  circle(u,v,24,white);circle(u,v,21,ink)
  txt(u,v,str(p[2]),35,'#ffd246',7,'mm')
  if p[2]==9:
   paint.line((u,v+27,u,v+55,u-84,v+55),red,6)
   paint.rounded_rectangle((u-321,v+31,u-55,v+89),13,red)
   txt(u-189,v+59,'현위치  You are here',28,white,6,'mm')
 rect(0,0,W,235,ink)
 rect(0,0,W,19,green)
 txt(46,98,'홍대입구역 주변 안내',82,white,7)
 txt(48,182,'Hongik Univ. Station     /     Neighborhood map',40,white,4)
 for x,label,tone in [(1035,'239',green),(1185,'K314','#1f9d9f'),(1335,'A03','#2163b2')]:
  circle(x,128,64,tone);txt(x,128,label,45,white,7,'mm')
 rect(1422,273,77,114,white);txt(1460,302,'N',32,ink,6,'mm')
 paint.polygon([(1460,327),(1441,370),(1460,361),(1480,370)],ink)
 rect(40,1798,248,84,white)
 for j in range(4):rect(67+round(25*j*unit),1853,42,12,ink if j%2==0 else '#99a8af')
 txt(67,1829,'0',25);txt(238,1829,'100 m',25,ink,5,'rm')
 rect(0,1910,W,H-1910,white)
 rect(0,1910,W,7,ink)
 for j,(title,en,color) in enumerate([('출입구','Exit',ink),('버스 정류장','Bus stop','#3575b6'),('주요 명소','Landmark','#a75123')]):
  x=85+j*493
  circle(x,2021,33,color)
  if not j:txt(x,2021,'9',48,'#ffd246',7,'mm')
  txt(x+58,1999,title,43,ink,6);txt(x+58,2051,en,34,'#455363',4)
 rect(43,2121,1450,3,'#bec5c8')
 txt(50,2198,'마포구    MAPO-GU',44,ink,7)
 txt(1483,2198,'서울특별시     SEOUL',42,ink,6,'rm')
 rect(0,H-93,W,93,ink)
 txt(51,H-47,'© OpenStreetMap contributors     •     ODbL',31,white,4)
 txt(1483,H-47,'openstreetmap.org/copyright',30,white,4,'rm')
 page.resize((1024,2048),Image.Resampling.LANCZOS).save(destination/'District.png')
if __name__=='__main__':
 root=Path(__file__).resolve().parents[1]
 build(json.loads((root/'Reference/hongdae.json').read_text()),root/'Content/Seoul/Data')
