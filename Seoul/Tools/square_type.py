"""Typeset a new original panorama and permanent stone inscriptions for the square."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import math,random
root=Path(__file__).resolve().parents[1];d=root/'Content/Seoul/Data'
def text(canvas,pos,word,size,color,weight=7,anchor='mm'):
 font=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',size,index=weight)
 canvas.text(pos,word,font=font,anchor=anchor,fill=color)
w,h=2048,1024
im=Image.new('RGB',(w,h));c=ImageDraw.Draw(im)
rng=random.Random(176)
for y in range(h):
 f=(y/h)**.9
 c.line((0,y,w,y),tuple(round(a*(1-f)+b*f) for a,b in zip((14,49,87),(254,160,113))))
c.ellipse((1223,202,1627,606),'#ffe6b0')
for i,color in enumerate(['#b08186','#82657e','#5b5977','#2a485e','#132d4c','#091f35']):
 pts=[(0,h)]
 for x in range(-4,w+6,4):
  y=515+77*i+math.sin(.004*x+2.7*i)*90+math.cos(.018*x-i)*17+math.sin(.038*x+3*i)*9+rng.random()*12
  pts.append((x,y))
 pts.append((w,h));c.polygon(pts,color)
 for x in range(0,len(pts)-3,3):
  X,Y=pts[x+1]
  if i>=3:
   for r in range(5):
    a=X+rng.uniform(-14,14);j=rng.uniform(8,46)
    c.polygon([(a-4,Y+8),(a,Y-j),(a+5,Y+8)],color)
for px in (454,1468):
 text(c,(px,316),'서 울',201,'#fff6de',6)
 text(c,(px,475),'G W A N G H W A M U N',32,'#fff3da',6)
for i in range(13):
 x=838+rng.uniform(-125,218);y=158+rng.uniform(0,120)
 c.line([(x-11,y-5),(x,y),(x+10,y-7)],'#f5cead',3)
im.save(d/'GwangSky.png')
a=Image.new('RGB',(2048,2048),'#393a38');c=ImageDraw.Draw(a)
for i,(s,sub) in enumerate([('세 종 대 왕','KING SEJONG'),('충무공 이순신','ADMIRAL YI SUN-SIN'),('광화문광장','GWANGHWAMUN SQUARE'),('감사의 정원','GARDEN OF GRATITUDE'),('대한민국역사박물관','NATIONAL MUSEUM OF KOREAN CONTEMPORARY HISTORY'),('광화문','Gwanghwamun   ⑤   9'),('세종문화회관','SEJONG CENTER'),('세종이야기','THE STORY OF KING SEJONG')]):
 y=i*256
 c.rectangle((0,y,2047,y+255),fill='#393a38' if i!=5 else '#452e73')
 text(c,(1024,y+94),s,158,'#f2dcb1' if i not in (4,5,6) else '#ffffff')
 text(c,(1024,y+208),sub,40,'#e8e2ce',5)
a.save(d/'GwangText.png')
