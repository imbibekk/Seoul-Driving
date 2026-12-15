"""Render the in-game road atlas from the same projection as the tile compiler."""
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import sys,json
root=Path(__file__).resolve().parents[1]
m=json.loads((Path(sys.argv[1])/'public/data/seoul/manifest.json').read_text())
size=2048
xy=lambda p:((p[0]+20000)*size/40000,(p[1]+19000)*size/40000)
im=Image.new('RGB',(size,size),'#0b1825');d=ImageDraw.Draw(im)
for x in range(0,size,128):
 d.line((x,0,x,size),'#122131');d.line((0,x,size,x),'#122131')
for i,r in enumerate(m['districts']):d.polygon(list(map(xy,r['ring'])),['#233750','#243c55','#233850'][i%3])
for r in m['areas']:
 if r['kind']!='water':d.polygon(list(map(xy,r['ring'])),'#1c4546')
for r in m['roads']:d.line(list(map(xy,r['points'])),'#405973',2)
for r in m['areas']:
 if r['kind']=='water':d.polygon(list(map(xy,r['ring'])),'#13819e')
for r in m['roads']:
 if r['kind'] in ('motorway','trunk') or r['bridge']:d.line(list(map(xy,r['points'])),'#7095a5',2)
for r in m['districts']:d.line(list(map(xy,r['ring'])),'#6e859c',2)
d.line(list(map(xy,m['boundary'][0])),'#9fb8c8',4)
f=ImageFont.truetype('/System/Library/Fonts/Supplemental/Arial Bold.ttf',36)
offsets={'Jongno':(-110,-90),'Jung':(34,57),'Gangnam':(120,45),'Seocho':(-15,61),'Mapo':(-82,56),'Seodaemun':(-95,-62),'Seongbuk':(-88,-55),'Dongdaemun':(45,58),'Songpa':(89,62),'Yeongdeungpo':(-142,73),'Yangcheon':(-89,50),'Dongjak':(16,57),'Yongsan':(52,51)}
for l in (root/'Content/Metro/index.txt').read_text().splitlines()[:25]:
 n,x,y,_=l.split('|');n=n.removesuffix('-gu')
 a,b=xy((float(x),float(y)));u,v=offsets.get(n,(0,-56))
 d.line((a,b,a+.63*u,b+.63*v),'#bef8ec',2)
 d.ellipse((a-15,b-15,a+15,b+15),'#101e2f',outline='#75f4d9',width=4)
 d.ellipse((a-6,b-6,a+6,b+6),'#75f4d9')
 d.text((a+u,b+v),n,font=f,anchor='mm',fill='#f2fafc',stroke_width=5,stroke_fill='#132637')
im.save(root/'Reference/Metro/SeoulAtlas.png')
im.resize((600,600)).save(sys.argv[2])
