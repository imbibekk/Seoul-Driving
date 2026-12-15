"""Original typesetting and iconography for the shops and public square."""
W=2048;H=4096
im=Image.new('RGB',(W,H),'#202126');d=ImageDraw.Draw(im)
shops=[
 ('crema','GOLDEN CREMA','COFFEE   &   DESSERT      2F','#191b1e','#ffe6a3'),
 ('brown','Coffee Brown','COFFEE  ROASTERS   •   2F','#f1d7a4','#442318'),
 ('green','innisfree','SKINCARE   +   BEAUTY','#3eaf87','#122f27'),
 ('eros','에 로 스','EROS     •     2F','#f4eee0','#be1837'),
 ('coffee','THE COFFEE BEAN','COFFEE    &    TEA    LEAF','#482149','#ffedd9'),
 ('studio','ETUDE','MAKEUP    STUDIO','#ef92af','#451335'),
 ('pop','POP MART','ART     TOY     GALLERY','#b21f30','#ffffff'),
 ('tea','HEYTEA     희차','SEOUL    HONGDAE','#efede4','#191e20'),
 ('pie','CHICAGO  PIZZA','시카고 피자    |    2층','#711d11','#ffdda5'),
 ('vinyl','레코드 상점','VINYL   •   TAPE   •   LIVE','#1e2731','#faeab5'),
 ('night','새벽','한식 주점    •    2층','#161a26','#f4ce9f'),
 ('photo','사진연구소','SELF   PHOTO   STUDIO','#2054bd','#ffffff'),
 ('street','홍대 패션거리','HONGDAE   FASHION   STREET','#293b51','#f4f7f8'),
 ('live','홍대 버스킹','HONGDAE    LIVE    •    R2','#b22132','#ffd996'),
 ('mart','ABC-MART','GRAND     STAGE','#ffd11a','#c01519'),
 ('store','GS25','CONVENIENCE   STORE','#08729b','#f1f5fb'),
 ('club','봄 노래연습장','KARAOKE    3F','#1e203f','#faabed'),
 ('music','뮤직홀','LIVE     MUSIC    CLUB','#222226','#f3bb69'),
 ('bake','오늘의 빵','FRESH   FROM   THE   OVEN','#f5dfb2','#462a16'),
 ('hotel','DUSTIN','GUESTHOUSE','#153333','#c7faed'),
 ('food','마포 분식','떡볶이    |    김밥    |    어묵','#d95833','#fff2df'),
 ('info','관광 안내','TOURIST    INFORMATION','#ca2834','#ffffff'),
 ('fashion','서울 편집숍','DESIGN   •   STREETWEAR','#e8e3d4','#1a1917'),
 ('kfc','K F C','CHICKEN   &   BURGERS','#af1a2b','#fff2d7')]
for idx,(key,main,sub,bg,fg) in enumerate(shops):
 x=idx%2*1024;y=idx//2*236
 label('mall_'+key,x,y,1024,236,bg)
 text(main,x+25,y+12,974,146,fg,7)
 text(sub,x+30,y+164,964,52,fg,4)
for idx,(key,words,bg,fg) in enumerate([
 ('food','분식','#ce3028','#fff7e7'),('eros','에로스','#fff5e7','#b51333'),('club','노래방','#15141f','#ff5cac'),('coffee','카페','#243033','#ffe69a'),('photo','사진관','#4060c7','#fafafa'),('music','라이브','#231a24','#fcebcf'),('mart','ABC','#ebbd14','#c52614'),('shop','옷가게','#eeecd9','#2d241f')]):
 x=idx*204;y=2832
 label('flag_'+key,x,y,204,722,bg)
 for m,s in enumerate(words):text(s,x+8,y+26+670*m/len(words),188,670/len(words),fg,7)
label('lane_num',1632,2832,416,722,'#b12437')
text('R2',1657,2854,366,237,'#fff1e4',8)
text('홍대',1660,3117,360,138)
text('레드로드',1650,3275,380,94)
text('RED  ROAD',1650,3399,380,115)
label('floor_strip',0,3554,2048,542,'#9d3536')
for k in [13,511]:rect(0,3554+k,2048,8,'#ecd8c2')
d.ellipse((74,3611,500,4037),outline='#f3e2ca',width=14)
text('R2',110,3664,350,303,'#f7e5c6',8)
text('홍대 레드로드',574,3592,1392,263,'#f6e9d9',8)
text('HONGDAE   RED   ROAD',580,3862,1380,176,'#f3dbbe',5)
im.save(out/'redroad.png')
