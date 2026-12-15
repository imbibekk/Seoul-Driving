"""Original lettering and lighting textures for the western Yanghwa-ro blocks."""
from PIL import Image, ImageDraw, ImageFont
from functools import lru_cache
import numpy as np

def hotel_graphics(dest):
 atlas=Image.new('RGB',(2048,2048),'#111720')
 brush=ImageDraw.Draw(atlas)
 @lru_cache(maxsize=96)
 def font(n,bold):
  return ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',n,index=bold)
 rects={}
 def label(k,x,y,w,h,msg,bg,fg,b=5):
  rects[k]=((x+2)/2048,(y+2)/2048,(x+w-2)/2048,(y+h-2)/2048)
  brush.rectangle((x,y,x+w-1,y+h-1),fill=bg)
  n=h
  while n>8:
   f=font(n,b)
   l,t,r,z=brush.textbbox((0,0),msg,font=f)
   if r-l<w*.94 and z-t<h*.81:break
   n-=2
  brush.text((x+(w-r-l)*.5,y+(h-z-t)*.5),msg,font=f,fill=fg)
 label('L',0,0,1280,176,'L7   H O T E L S','#091018','#ffde86')
 label('M',0,176,1280,146,'Mercure  앰배서더  H O T E L','#14111d','#eed9fc',4)
 label('144',0,322,640,162,'144   양화로   Yanghwa-ro','#183897','white')
 label('141',640,322,640,162,'141   양화로   Yanghwa-ro','#183897','white')
 label('entrance',0,484,1280,152,'MERCURE    |    서울 홍대      ↑    4F','#10171b','#ffe5bb')
 label('goods',0,636,1280,175,'STUDIO   144    /    서울편집숍','#171a21','#fff9de')
 label('arts',0,811,1280,163,'GALLERY     H O N G D A E    02','#13151c','#f9ede0',3)
 label('salon',0,974,1280,148,'헤어살롱     ·     HAIR   STUDIO','#151619','#f2ead6')
 label('clinic',0,1122,1280,152,'피부과 의원    +    C L I N I C','#1e2333','#b8ebfd')
 label('cube',0,1274,1280,142,'H – C U B E    |    140   양화로','#191b22','#e8f6ff',5)
 label('coffee',0,1416,1280,191,'로스터리   /   COFFEE  &  BAGEL','#192544','#f8f5ea',7)
 label('sport',0,1607,1280,193,'STREET       DIVISION','#26312a','#fffad9',6)
 label('deli',0,1800,1280,180,'BRUNCH  CLUB     |     브런치','#58271c','#ffe1a2')
 # Side-wall coffee promotion. The cup, beans and lettering are newly drawn.
 label('coffeead',1280,0,768,1088,'','#24482f','white')
 label('_a',1308,61,712,136,'로스터리 홍대','#24482f','#fbeb93')
 label('_b',1308,201,712,99,'S E O U L    R O A S T E R S','#24482f','#fffbe7')
 brush.ellipse((1362,307,1964,890),fill='#ecbc45')
 brush.ellipse((1660,474,1926,706),outline='#e0d4bd',width=44)
 brush.polygon([(1440,490),(1820,490),(1780,801),(1512,801)],fill='#fff6db')
 brush.ellipse((1440,405,1820,550),fill='#fff7e9')
 brush.ellipse((1455,425,1806,532),fill='#472219',outline='#cd7134',width=10)
 brush.ellipse((1496,453,1786,496),outline='#e9b968',width=5)
 brush.ellipse((1566,566,1730,730),fill='#245333')
 label('_c',1308,909,712,120,'원두의  깊은  향','#24482f','#fffbe5')
 for i,c in enumerate('Mercure앰배서더HOTEL'):
  label('m'+str(i),1280+i%4*192,1088+i//4*192,192,192,c,'#150e23','#edc4ff' if i<7 or i>=11 else '#fff6ed',6)
 label('dir',0,1980,448,68,'◀  호텔 입구    LOBBY  4F','#1f2333','#eee9ff',6)
 label('food',448,1980,960,68,'R E S T A U R A N T       •       B A R','#292631','#f4dfbf',4)
 label('shop',1408,1980,624,68,'◀    패션     FASHION    1F','#192731','#fff3eb',5)
 atlas.save(dest/'YanghwaHotel.png')
 # Diffuse, softly backlit drapery. Vary the open slit position, ceiling glow
 # and lower room silhouette across 16 tiles without external photographs.
 rng=np.random.default_rng(141)
 cloth=np.zeros((1024,1024,3),np.uint8)
 y,x=np.mgrid[:256,:256]/255.
 for i in range(16):
  wave=(x+.005*np.sin(8*y+i)+.008*y*y)*(10+i%5)
  folds=.63+.12*np.cos(6.283*wave)+.058*np.cos(12.566*wave)
  a=rng.uniform(.15,.7);b=a+rng.uniform(.05,.29)
  gap=(a<x)&(x<b)
  falloff=np.maximum(.025,1.-y*.62)
  sky=(folds+.055*rng.normal(size=x.shape))*falloff
  sky[gap]=(.52+.43*np.exp(-((y-.12)*4)**2))[gap]
  sky[y>.76+(.04*i%1)*.3]*=.26
  sky[(x>.39)&(x<.7)&(y>.62)&(i%4==1)]*=.34
  sky[y<.055]=.14
  warm=[(254,198,127),(255,220,175),(187,218,249),(255,232,200)][i%4]
  cloth[256*(i//4):256*(1+i//4),256*(i%4):256*(1+i%4)]=np.clip(sky[:,:,None]*warm,0,255)
 Image.fromarray(cloth).save(dest/'SuiteLights.jpg',quality=95,subsampling=0)
 return rects
