"""Sign panels, punched metal and a series of original Seoul running posters."""
from PIL import Image, ImageDraw, ImageFont
import numpy as np
import math

def print148(dest):
 def text(im,line,box,c,index=15):
  f=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',236,index=index)
  a,b,x,y=f.getbbox(line)
  mask=Image.new('L',(x-a,y-b))
  ImageDraw.Draw(mask).text((-a,-b),line,font=f,fill=255)
  im.paste(c,box,mask.resize((box[2]-box[0],box[3]-box[1]),Image.Resampling.LANCZOS))
 atlas=Image.new('RGB',(2048,512),'#262931')
 text(atlas,'탑라인타워   TOPLINE TOWER',(21,17,1433,138),'#f3f4f0',6)
 text(atlas,'양화로 148',(1541,26,2021,123),'#c1e1ff',6)
 text(atlas,'밴스의원   6F    ·    케이트의원   7F',(36,202,1738,314),'#c7dff2',6)
 text(atlas,'P',(1830,174,1959,332),'#ffb17a')
 text(atlas,'아디다스 홍대 브랜드 센터      /      1F – 3F',(25,389,2001,485),'#faf9ed',6)
 atlas.save(dest/'SportType.png')
 m=Image.new('L',(1024,256))
 text(m,'adidas',(16,12,1008,244),255,16)
 m.convert('RGB').save(dest/'Letter148_Masks.png')
 y,x=np.indices((1024,512))
 dx=x%32-16
 dy=y%32-16
 gap=((dx*dx+dy*dy)<(8.2+2.5*np.cos(x*.0122)+1.1*np.sin(y*.0123))**2)&(x>22)&(x<490)&(y>17)&(y<1006)
 a=np.where(gap,0,255).astype('uint8')
 Image.fromarray(a).convert('RGB').save(dest/'Scarlet_Masks.png')
 grain=np.random.default_rng(148).normal(0,2,(1024,512))
 shade=.89+.08*np.sin(x*.013+y*.001)+.04*np.cos(y*.006)+grain*.004
 shade*=np.where(y<14,.68,1)*np.where(x<7,.63,1)
 shade+=np.where((y%32==6)&(abs(dx)<5)&(x>25)&(x<484),.14,0)
 Image.fromarray((shade[:,:,None]*[202,45,52]).clip(0,255).astype('uint8')).save(dest/'Scarlet.png')
 # The three poster palettes are offset in time together with NINE.
 for k,(c,d,e,hangul,word) in enumerate([
  ((14,20,79),(137,203,255),(255,83,23),'서울을 달리다','SEOUL'),
  ((21,45,40),(211,252,95),(12,154,169),'한강을 따라','RIVER'),
  ((71,14,79),(253,153,90),(196,49,129),'마포의 리듬','TEMPO')]):
  w,h=1560,2040
  y,x=np.indices((h,w),dtype='f')
  glow=np.exp(-(((y-1100)/960)**2+((x-990)/890)**2))[:,:,None]
  canvas=Image.fromarray((np.array(c)*(1-glow)+np.array(e)*glow).astype('uint8'))
  draw=ImageDraw.Draw(canvas)
  for j in range(210):
   v=j/209
   t=np.linspace(-1,1,280)
   a=t*4.1+.41*k+1.11*v
   xx=780+1130*t+np.sin(a)*(235+340*v)
   yy=1090-591*np.cos(a+.483)-428*v+137*np.sin(a*2.43)
   ink=np.array(c)*(.96-v*.82)+np.array(d)*(.18+.88*v)
   draw.line(list(zip(xx.tolist(),yy.tolist())),fill=tuple(ink.clip(0,255).astype(int)),width=11 if j%11<8 else 3)
  for j in range(6):
   draw.arc((-291-j*52,862-j*52,1840+j*52,3000+j*52),175,356,fill=d,width=4)
  text(canvas,word,(82,191,1476,508),'#fffcf4',16)
  text(canvas,hangul,(81,66,755,149),'#fffcf4',6)
  text(canvas,'0%d   /   03'%(k+1),(1169,72,1481,137),'#fffff6',6)
  text(canvas,'10K',(73,1544,1117,1840),'#fffbed',16)
  text(canvas,'HONGDAE    /    NIGHT RUN',(94,1901,1451,1973),'#fff6ee',5)
  arr=np.asarray(canvas).copy()
  arr[::4]=arr[::4]*.81
  Image.fromarray(arr).save(dest/('TrackAd%d.png'%k))
