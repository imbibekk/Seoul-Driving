"""Independent, typeset LED campaigns. Shared UV layout across three frames."""
import math
W=H=2048
for k in range(3):
 im=Image.new('RGB',(W,H),'#17202b');d=ImageDraw.Draw(im)
 # H1. Make the colour field travel from periwinkle to tangerine.
 a,b,c=[((49,31,111),(255,130,173),(253,72,31)),((19,13,45),(101,80,244),(55,205,255)),((110,19,21),(250,81,35),(252,212,45))][k]
 for r in range(1664):
  f=(r/1663)**.8
  d.line((0,r,1023,r),fill=tuple(int(p*(1-f)+q*f) for p,q in zip(a,b)))
 for i in range(36):
  p=i/35;w=464-i*11;h=375-260*p
  x=512+238*math.sin(4*p+k*2);y=619+213*math.cos(4*p+k*2)
  d.ellipse((x-w,y-h,x+w,y+h),outline=tuple(int(247+(e-247)*p) for e in c),width=6)
 rect(0,1270,1024,394,c)
 text(['잔향','파도','여름'][k],47,89,425,227)
 text('LIVE    /    0'+str(k+1),645,100,305,84)
 text(['ECHO','TIDE','HEAT'][k],63,915,898,382)
 text('홍대   사운드   페스티벌',61,1332,902,95)
 text('S E O U L    •    L I V E    S E S S I O N S',52,1479,920,61,'white',4)
 tiles['H1']=(.002,.002,.498,.8105)
 # Vega. Vinyl sleeve with a separate aspect ratio and staggered playback.
 bg,fg=[('#1855a5','#b3fb47'),('#e44523','#fff6db'),('#9555aa','#fdc5fb')][k]
 rect(1024,0,1024,1166,bg)
 for r in range(425,124,-5):
  col=26+int(9*math.cos(r*.38))
  d.ellipse((1650-r,550-r,1650+r,550+r),fill=(col,col+1,col+7))
 for r in range(144,425,6):
  for q in (104,284):d.arc((1650-r,550-r,1650+r,550+r),q+31*k,q+31*k+25,fill='#515158',width=2)
 d.ellipse((1510,410,1790,690),fill=fg);d.ellipse((1638,538,1662,562),fill='#202430')
 text('밤의',1076,34,446,222,fg)
 text('레코드',1070,251,481,192,fg)
 text(['B SIDE','A SIDE','REPLAY'][k],1065,756,934,302,fg)
 text('H O N G D A E     R E C O R D     C L U B',1065,1042,932,72,'white',4)
 tiles['Vega']=(.502,.002,.998,.567)
 # Permanent shop copy.
 rect(1024,1166,1024,188,'#f9f4ec');text('STAND OIL',1050,1188,972,142,'#4d3d39',2)
 rect(1024,1354,1024,150,'#007c6d');text('하나은행',1308,1374,461,113);text('홍대입구역',1048,1383,205,65);text('Hana Bank',1049,1443,201,43);text('외환  ·  2F',1835,1397,190,76)
 text('피부과의원    4F     치과의원    5F     한의원    3F',1048,1523,976,92,'#f5ead8')
 tiles.update(coffee=(.502,.571,.998,.659),hana=(.502,.663,.998,.733),clinic=(.502,.739,.998,.795))
 im.save(out/('Media%d.png'%k))
