"""Original typesetting for the street windows. All offers are fictitious."""
from PIL import Image,ImageDraw,ImageFont
def eland_print(dest):
 atlas=Image.new('RGB',(2048,2048),'#131619')
 regions={}
 def card(key,x,y,w,h,bg,*lines,flute=False):
  im=Image.new('RGB',(w,h),bg)
  draw=ImageDraw.Draw(im)
  if flute:
   for i in range(0,w,6):draw.line((i,0,i,h),fill='#cac7c2')
  for line,cy,rw,rh,ink,weight in lines:
   f=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',256,index=16 if weight==8 else weight)
   l,t,r,b=f.getbbox(line)
   mask=Image.new('L',(r-l,b-t))
   ImageDraw.Draw(mask).text((-l,-t),line,font=f,fill=255)
   mask=mask.resize((round(w*rw),round(h*rh)),Image.Resampling.LANCZOS)
   im.paste(ink,((w-mask.width)//2,round(h*cy-mask.height/2),(w-mask.width)//2+mask.width,round(h*cy-mask.height/2)+mask.height),mask)
  atlas.paste(im,(x,y))
  regions[key]=tuple(v/2048 for v in (x+2,y+2,x+w-2,y+h-2))
 cream='#fffaf1';black='#131418';red='#c40923'
 card('sp',0,0,1536,430,'#f4f2eb',('SPAO',.5,.71,.62,'#9a0014',8),flute=True)
 card('sh',0,430,1536,430,'#f4f2eb',('SHOOPEN',.5,.85,.54,black,8),flute=True)
 card('low',0,860,1536,224,black,('SHOOPEN',.5,.91,.74,cream,8))
 card('one',1536,0,512,512,black,('1',.397,.316,.56,cream,7),('출입구   EXIT',.835,.61,.093,cream,6))
 card('rail',1536,512,512,832,'#1c2329',('홍대입구',.334,.88,.125,cream,7),('Hongik Univ.',.47,.83,.072,cream,6),('弘大入口',.586,.62,.077,cream,4),('지하철   Subway',.782,.73,.057,'#fff2b2',6),('↓',.91,.11,.08,cream,6))
 card('offer',0,1084,440,856,'#cd1117',('슈펜   홍대점',.08,.76,.036,cream,6),('SALE',.27,.87,.23,cream,8),('UP TO',.463,.46,.044,'#fff973',7),('50%',.646,.88,.214,'#fff973',8),('시즌 오프',.887,.65,.058,cream,8))
 card('new',440,1084,440,856,'#ffcf19',('NEW',.182,.84,.171,black,8),('IN',.39,.47,.174,black,8),('가을 신상품',.58,.79,.073,black,7),('스니커즈',.7,.48,.034,black,6),('₩ 39,900',.856,.81,.065,black,8))
 card('price',880,1084,440,194,cream,('₩ 29,900',.52,.79,.41,black,8))
 card('train',880,1278,440,142,black,('지하철   Subway',.5,.89,.46,cream,7))
 card('cg',880,1420,440,142,black,('CGV   ↑   8F',.5,.78,.49,'#ff5b3a',8))
 card('strip',880,1562,1152,118,red,('SHOOPEN      |      슈펜 홍대점      |      SHOOPEN',.5,.88,.46,cream,7))
 card('notice',1320,1084,212,380,cream,('안내',.145,.66,.135,red,8),('이용 시',.385,.64,.076,black,6),('손잡이를',.517,.78,.08,black,6),('잡으세요',.66,.78,.08,black,6),('▼',.867,.23,.09,red,7))
 card('dirs',880,1680,1152,220,black,('↓    2    경의중앙선    공항철도',.5,.9,.52,cream,7))
 card('floor',1536,1344,512,192,black,('153    양화로',.5,.88,.55,cream,7))
 atlas.save(dest/'ElandStreet.png')
 return regions
