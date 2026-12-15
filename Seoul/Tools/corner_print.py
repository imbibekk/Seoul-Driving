"""Original lettering and surface tiles for the side street."""
from PIL import Image,ImageFont,ImageDraw
from math import cos,sin,pi
import random
def build(dest):
 rng=random.Random(25)
 sheet=Image.new('RGB',(2048,2048),'#19161a')
 regions={}
 def tile(k,x,y,w,h,paper,*lines,frame=None):
  im=Image.new('RGB',(w,h),paper)
  d=ImageDraw.Draw(im)
  if frame:
   for i in [4,9]:d.rectangle((i,i,w-1-i,h-1-i),outline=frame,width=2)
  for msg,ink,cy,bw,bh in lines:
   thai=any(3584<=ord(c)<3712 for c in msg)
   file='ThonburiUI' if thai else 'AppleSDGothicNeo'
   font=ImageFont.truetype('/System/Library/Fonts/'+file+'.ttc',182,index=1 if thai else 7)
   l,t,r,b=font.getbbox(msg)
   a=Image.new('L',(r-l,b-t))
   ImageDraw.Draw(a).text((-l,-t),msg,font=font,fill=255)
   if thai:a=Image.open(dest.parents[2]/"Reference/CornerThai.png").convert("L");a=a.crop(a.getbbox())
   a=a.resize((int(bw*w),int(bh*h)),Image.Resampling.LANCZOS)
   im.paste(ink,((w-a.width)//2,int(cy*h-a.height/2),(w-a.width)//2+a.width,int(cy*h-a.height/2)+a.height),a)
  sheet.paste(im,(x,y))
  regions[k]=tuple(v/2048 for v in (x+2,y+2,x+w-2,y+h-2))
 white='#fff6dc';gold='#f8cb6c';red='#d43521';navy='#10254d';ink='#291414';blue='#2468ac'
 tile('thai',0,0,1408,232,'#1c1515',('แซ่บอีหลี',white,.42,.61,.66),('쌥 이 리     •     THAI  KITCHEN',gold,.865,.49,.122))
 tile('eel',0,232,1024,302,'#2867a8',('국내산 숯불구이',white,.245,.46,.163),('민물장어  직판장',gold,.635,.89,.42),frame=white)
 tile('door',0,534,768,196,'#ffdf93',('쌥 이 리',ink,.5,.57,.56),frame='#996a2a')
 tile('window',768,534,640,196,'#f0d37e',('국내산',ink,.23,.32,.19),('민 물 장 어',navy,.635,.82,.433))
 tile('study',1024,232,384,302,white,('스터디룸',navy,.37,.83,.28),('3 F',red,.72,.51,.23))
 tile('pole',1408,0,224,792,white,('쌥',ink,.239,.68,.166),('이',ink,.493,.68,.174),('리',ink,.731,.68,.157),('THAI',red,.916,.66,.046),frame='#b28d44')
 tile('fish',1632,0,208,792,blue,*[(k,white,.17+i*.22,.68,.165) for i,k in enumerate('민물장어')],frame=white)
 tile('pink',1840,0,208,792,'#d08441',*[(k,ink,.124+i*.172,.7,.146) for i,k in enumerate('스터디룸')],('3F',white,.864,.67,.1))
 tile('addr',0,730,650,198,'#193f84',('월드컵북로2길',white,.269,.81,.262),('Woldeukeopbuk-ro 2-gil',white,.564,.83,.147),('←   25    •    29   →',white,.816,.71,.163),frame=white)
 tile('cinema',650,730,680,196,'#221f23',('CGV   홍대     8F', '#ff4528',.51,.853,.576))
 tile('bank',0,928,998,208,'#007675',('하나은행    2F   →',white,.499,.88,.61))
 tile('bank2',998,928,332,208,'#007675',('ATM',white,.5,.79,.53))
 tile('cu',1330,792,718,240,'#f9fff0',('CU','#64308e',.46,.312,.603),('24  HOURS','#638e2c',.869,.38,.128))
 tile('store',1330,1032,718,168,'#244990',('삼 오 통 신',white,.49,.82,.62))
 tile('book',0,1136,840,244,'#efe6bb',('스터디라운지   3F',ink,.32,.76,.295),('STUDY     •     WORK     •     MEETING',navy,.72,.815,.127),frame='#ad8848')
 tile('cgv',840,1136,476,210,'#271e24',('P    주차장   →',white,.5,.81,.44),frame='#ff482c')
 tile('corner',1316,1200,732,184,'#fff6df',('Hongdae    K',ink,.486,.713,.65))
 tile('ad',0,1380,292,660,'#b63119',('오늘의',white,.154,.714,.095),('영화',gold,.312,.754,.144),('NOW',white,.552,.823,.131),('SHOWING',white,.676,.82,.075),('8F',gold,.87,.419,.116),frame=gold)
 tile('poster',292,1380,328,660,'#dfc1a0',('가을',ink,.162,.711,.149),('한정',ink,.341,.727,.151),('SEOUL',ink,.61,.799,.076),('EDIT',red,.765,.773,.155),frame=ink)
 tile('fine',620,1380,264,660,'#14346b',('2F',white,.144,.639,.117),('외',white,.342,.455,.129),('환',white,.543,.484,.123),('환전',gold,.82,.746,.056),frame=white)
 tile('no',884,1380,304,660,'#fffefd',('주차',red,.209,.786,.171),('금지',red,.45,.786,.171),('출입구',navy,.768,.793,.102),frame=red)
 # Architectural finishes. Edges of repeating patterns meet at the UV boundary.
 d=ImageDraw.Draw(sheet)
 for j in range(5):
  for i in range(8):
   l=1188+64*i;t=1384+100*j
   c=rng.randint(171,220)
   d.rectangle((l+2,t+2,l+62,t+98),fill=(c,c-5,c-11),outline='#8d847b',width=2)
 regions['tile']=(1188/2048,1384/2048,1700/2048,1884/2048)
 for j in range(16):
  for i in range(6):
   x=1700+i*58;y=1384+j*41
   c=rng.randrange(105,160)
   d.rectangle((x+2,y+2,x+57,y+40),fill=(c,c*2//3,c//3),outline='#795238')
 regions['wood']=(1700/2048,1384/2048,1,1)
 for i in range(4):
  x=1252+128*i;y=1966
  d.rectangle((x-64,1884,x+63,2047),fill='#562e1a')
  for r in (70,48,33):
   d.line([(x+round(cos(a*pi/12)*r*.84),y+round(sin(a*pi/12)*r)) for a in range(0,25,3)],fill=gold,width=4)
  for j in range(8):
   a=j*pi/4
   cx=x+36*cos(a);cy=y+36*sin(a)
   d.ellipse((cx-7,cy-7,cx+7,cy+7),fill=gold)
 regions['brocade']=(1188/2048,1884/2048,1700/2048,1)
 sheet.save(dest/'Corner25.png')
 return regions
