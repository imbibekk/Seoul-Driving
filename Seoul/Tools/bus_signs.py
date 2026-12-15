"""Pack service LED labels in first-appearance order. Keep all source names in services.txt."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
base=Path(__file__).resolve().parents[1]/'Content'
screen=Image.new('RGB',(4096,4096),'#070f11')
stops={};routes={}
def ink(s,x,y,w,h,size,c):
 f=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',size*3,6)
 l,t,r,b=f.getbbox(s)
 a=Image.new('RGB',(r-l,b-t),'#070f11'); ImageDraw.Draw(a).text((-l,-t),s,c,font=f)
 screen.paste(a.resize((min(w,a.width//3),h),Image.Resampling.LANCZOS),(x,y))
for row in (base/'Metro/services.txt').read_text().splitlines():
 fields=row.split('|')
 routes.setdefault(fields[1],len(routes))
 for j in range(2):
  key=fields[3+j]
  if key in stops:continue
  n=len(stops);stops[key]=n
  name=fields[7+j].split('.')[0][:11]
  ink(name,256*(n%16)+5,n//16*24+3,246,18,22,'#7cffa1')
assert len(stops)<=2576 and len(routes)<=168
for line,i in routes.items():ink(line,96*(i%42)+5,3864+(i//42)*56+6,86,44,59,'#ffba45')
screen.save(base/'Seoul/Data/ServiceLED.png')
