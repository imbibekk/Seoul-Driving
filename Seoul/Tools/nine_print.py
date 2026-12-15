"""Original graphics for the east side of 152 and 152-6 Yanghwa-ro."""
from PIL import Image, ImageFont, ImageDraw
import numpy as np

def nine_print(dest):
 sheet=Image.new('RGB',(2048,2048),'#222426')
 areas={}
 def ink(im,line,box,col='#faf9f6',idx=16):
  font=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',260,index=idx)
  a,b,c,d=font.getbbox(line)
  txt=Image.new('L',(c-a,d-b))
  ImageDraw.Draw(txt).text((-a,-b),line,font=font,fill=255)
  mask=txt.resize((box[2]-box[0],box[3]-box[1]),Image.Resampling.LANCZOS)
  im.paste(col,box,mask)
 def card(key,x,y,w,h,bg,*rows):
  im=Image.new('RGB',(w,h),bg)
  for row in rows:ink(im,*row)
  sheet.paste(im,(x,y))
  areas[key]=tuple(q/2048 for q in (x+2,y+2,x+w-2,y+h-2))
 card('gs',0,0,2048,300,'#1c1d1f',('ABC-MART',(32,40,1421,263)),('GRAND',(1482,44,2001,136)),('STAGE',(1482,163,2001,253)))
 card('folder',0,300,996,419,'#ebe9e0')
 dr=ImageDraw.Draw(sheet)
 dr.ellipse((16,307,980,711),'#0e1116')
 ink(sheet,'FOLDER',(137,410,854,604))
 card('sub',998,300,1050,174,'#343637',('HIGHLIGHT',(29,27,1020,151)))
 card('dir',998,474,1050,245,'#312f2e',('연세이비인후과의원',(25,30,1025,161),'#e0ce9e',7),('YONSEI    ENT    CLINIC       /       3F',(121,180,941,219),'#f1ebe3',5))
 card('nav',0,720,876,184,'#2e3035',('홍대점    HONGDAE',(24,32,846,144),'#faf8ef',6))
 card('address',876,720,474,184,'#174887',('양화로',(29,21,237,92)),('Yanghwa-ro',(25,114,237,153),'#f1f1f1',6),('152',(259,28,448,152)))
 card('info',1350,720,698,184,'#151718',('대화빌딩    2 – 8F',(27,39,672,151)))
 for k,(key,bg,text,hi) in enumerate([('sport','#c84025','TRACK','#fbf1d4'),('club','#22242a','CITY','#ebff46'),('night','#384da0','NIGHT','#ffcfa0')]):
  im=Image.new('RGB',(672,1120),bg)
  d=ImageDraw.Draw(im)
  for i in range(22):
   p=i*9
   d.arc((37-p,311+p,646+p,886-p),194+k*37,459+k*37,fill=hi,width=4)
  ink(im,'SEOUL     /     0'+str(k+1),(42,38,637,104),hi)
  ink(im,text,(37,174,630,364),hi)
  ink(im,['러닝','시티','나이트'][k],(37,778,511,939),hi)
  ink(im,'H O N G D A E',(39,1009,630,1063),hi,6)
  sheet.paste(im,(k*680,910));areas[key]=( (k*680+3)/2048,913/2048,(k*680+668)/2048,2027/2048)
 sheet.save(dest/'NineStreet.png')
 # Three layered mountain prints share the same display address.
 for i,(top,low,base) in enumerate([((30,27,68),(255,158,75),(113,27,69)),((24,50,116),(102,232,229),(15,62,97)),((73,20,37),(252,181,152),(38,23,57))]):
  w,h=1056,1440
  r=np.random.default_rng(152+i)
  y,x=np.indices((h,w))
  t=(y/853.).clip(0,1)[:,:,None]
  art=top*(1-t)+low*t
  cx=[626,318,579][i]
  sun=(x-cx)**2+(y-675)**2
  art+=np.exp(-sun[:,:,None]/115000)*[68,31,3]
  art[sun<154**2]=[254,240,189]
  for j in range(8):
   path=652+85*j+97*np.sin(x[0]*.006+2.3*j+i)+41*np.sin(x[0]*.017+j)
   for n,scale in [(26,20),(98,9),(321,3)]:
    path+=np.interp(x[0],np.linspace(0,w,n),r.normal(0,scale,n))
   art[y>=path]=np.array(base)*(.38+j*.093)+np.array(low)*(.77-.104*j)
  art+=r.normal(0,3.2,(h,w,1))
  art[::3]*=.85
  poster=Image.fromarray(art.clip(0,255).astype('u1'))
  ink(poster,['서울의 저녁','한강의 아침','마포의 밤'][i],(110,184,944,332),'#fff6ec',6)
  ink(poster,['AFTERGLOW','DAYBREAK','NIGHTFALL'][i],(278,385,778,447),'#fceae5',3)
  ink(poster,'홍대    /    풍경전       0'+str(i+1),(292,1277,765,1338),'#f8e9d1',4)
  poster.save(dest/('NineAd%d.png'%i))
 return areas
