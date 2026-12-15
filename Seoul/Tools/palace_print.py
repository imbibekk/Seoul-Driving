"""Wayfinding, shop lettering, promotional panels and fictional product labels."""
W,H=2048,2048
im=Image.new('RGB',(W,H),'#192120');d=ImageDraw.Draw(im)
def sign156(key,x,y,w,h,bg):
 tile(key,x,y,w,h,bg)
 tiles[key]=((x+3)/W,(y+3)/H,(x+w-3)/W,(y+h-3)/H)
ink='#182225';mint='#bfd638'
sign156('store',0,0,2048,230,ink)
text('OLIVE',27,18,577,190,'white',5)
d.ellipse((675,20,842,210),fill=mint);d.ellipse((710,50,807,180),fill=ink)
d.ellipse((749,69,798,124),fill='#ff624b')
text('YOUNG',886,17,718,192,'white',5)
text('HONGDAE',1642,71,376,122)
sign156('door',0,230,1536,242,ink)
text('OLIVE',42,239,570,212);text('YOUNG',894,239,613,212)
d.ellipse((670,256,838,446),outline=mint,width=36)
d.ellipse((750,300,793,351),fill='#fe6964')
sign156('street156',1536,230,512,327,'#124391')
text('양화로   Yanghwa-ro',1551,249,480,73)
text('156',1551,320,480,215)
sign156('ten',0,472,779,184,'#eef0eb')
rect(6,476,95,175,'#754267');text('LG 팰리스빌딩',106,499,653,126,ink)
sign156('care',779,472,757,184,'#1c3038');text('피부과  의원   3F',795,480,718,162,'#d7ffff')
sign156('aimer',0,656,1080,204,'#323333');text('aimerfeel',20,668,1036,166,'#f37493',6)
sign156('lgc',1080,660,968,199,'#cbc7bd');text('LG  CNS',1104,673,918,166,'#462c38',7)
sign156('tax',1536,557,512,103,'#e84f45');text('TAX FREE',1552,565,480,84)
for j,(word,en) in enumerate([('스킨케어','SKIN CARE'),('클렌징','CLEANSING'),('바디케어','BODY'),('메이크업','MAKEUP'),('베스트','BEST'),('헤어케어','HAIR'),('결제','CHECKOUT'),('향수','FRAGRANCE')]):
 x=j%4*512;y=862+j//4*114
 sign156('range'+str(j),x,y,512,114,'#2c3234')
 text(word,x+13,y+14,218,84);text(en,x+239,y+22,260,71,'#eaf0d9',4)
for j,(word,bg,fg) in enumerate([('오늘의 특가','#ec483c','white'),('깨끗한 하루','#8ad3d3',ink),('봄의 수분','#efe1cb','#724740'),('오늘의 향기','#c7cde5',ink)]):
 x=j*512
 sign156('promo'+str(j),x,1090,512,760,bg)
 text('H O N G D A E',x+18,1124,476,49,fg,5)
 text(word,x+24,1209,464,111,fg,7)
 if j==0:
  text('30%',x+15,1347,482,249,'#fff173',8)
  text('OFF',x+41,1581,430,113)
 else:
  d.ellipse((x+93,1392,x+439,1738),fill=['','#d9faff','#f6b897','#efecff'][j])
  for k in range(3):
   a=x+94+116*k;b=1413+45*(k-1)**2
   d.rounded_rectangle((a,b,a+99,1708),14,fill=['#e9f0ee','#fffdf5','#f2e7d5'][k],outline='#b5aa9a',width=2)
   rect(a+24,b-44,50,44,fg)
   text('SEOUL',a+5,b+40,89,34,fg);rect(a+15,b+85,64,5,fg)
 text('O L I V E   Y O U N G',x+16,1757,480,58,fg,5)
for j,word in enumerate(['PURE','dew','Sunday','MILD','Seoul','밤','Rice','FRESH']):
 x=j*256
 sign156('box'+str(j),x,1850,256,198,['#fbfbed','#ffdbe2','#e0efe5','#d1b198','#d7dee9','#c9ceaf','#e7decf','#ffd7bb'][j])
 text(word,x+11,1872,234,65,ink,5)
 for t in range(3):rect(x+67,1966+t*14,122-t*13,5,'#796e65')
im.save(out/'Palace.png')
