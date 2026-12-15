"""Typeset fictional registration numbers for the player and every vehicle."""
from PIL import Image, ImageDraw, ImageFont
def plates(mats,objects,mat,folder):
 fontpath='/System/Library/Fonts/AppleSDGothicNeo.ttc'
 for i,name in enumerate([x[0] for x in objects if x[0].startswith(('Car','Bus'))]+['CarPaint']):
  transit=name in ('CarTaxi','Bus')
  base='#ebb339' if transit else '#e4e4de'
  number=(7319*i+2569)%10000
  lead=('서울 74사' if name=='Bus' else '서울 32바') if transit else str((137+27*i)%780+103)+' '+['가','마','우','오','서','도','나'][i%7]
  msg=f'{lead} {number:04d}' if i!=20 else '327 가 0724'
  im=Image.new('RGB',(512,128),base)
  d=ImageDraw.Draw(im)
  d.rounded_rectangle((3,3,508,124),radius=12,outline='#65635a',width=4)
  if not transit:
   d.rounded_rectangle((6,5,32,122),radius=5,fill='#284674')
   d.ellipse((10,25,28,43),fill='#d4dcea')
  for y in [26,94]:d.ellipse((486,y,494,y+8),fill='#696967')
  f=ImageFont.truetype(fontpath,105,index=7)
  a,b,c,h=f.getbbox(msg);letters=Image.new('RGB',(c-a,h-b),base)
  ImageDraw.Draw(letters).text((-a,-b),msg,fill='#18212b',font=f)
  im.paste(letters.resize((428,86),Image.Resampling.LANCZOS),(46,20))
  if name=='Bus':
   im=Image.new('RGB',(512,256),base);d=ImageDraw.Draw(im)
   d.rounded_rectangle((4,4,507,251),radius=14,outline='#85581b',width=6)
   for x in [35,477]:d.ellipse((x-8,34,x+8,50),fill='#76521f')
   d.text((256,54),'서울 74',fill='#422808',anchor='mm',font=ImageFont.truetype(fontpath,82,index=7))
   d.text((256,164),f'사 {number:04d}',fill='#22191a',anchor='mm',font=ImageFont.truetype(fontpath,148,index=7))
  slot='Plate%02d'%i
  im.save(folder/(slot+'.png'))
  mat(slot,'ffffff',.46,.04,.065,slot+'.png')
 im=Image.new('RGB',(512,128),'#e5e3d0')
 d=ImageDraw.Draw(im)
 d.rounded_rectangle((9,11,502,116),radius=21,outline='#315251',width=7)
 d.text((256,69),'서울   TAXI',fill='#1a4141',anchor='mm',font=ImageFont.truetype(fontpath,78,index=8))
 im.save(folder/'TaxiSign.png')
 mat('TaxiSign','ffffff',.41,.07,1.91,'TaxiSign.png')
