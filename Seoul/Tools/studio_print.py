"""Billboard art with original, offline rendered product geometry."""
from PIL import Image,ImageFont,ImageDraw
def prints151(root):
 path=root/'Content/Seoul/Data'
 photo=Image.open(root/'Reference/Studio151.jpg').convert('RGB')
 art=Image.new('RGB',(2048,2048))
 art.paste(photo.resize((2048,2048),Image.Resampling.LANCZOS))
 def label(dest,msg,y,w,h,ink,weight=2):
  f=ImageFont.truetype('/System/Library/Fonts/AppleSDGothicNeo.ttc',256,index=weight)
  l,t,r,b=f.getbbox(msg)
  mask=Image.new('L',(r-l,b-t));ImageDraw.Draw(mask).text((-l,-t),msg,font=f,fill=255)
  dest.paste(ink,((dest.width-w)//2,y,(dest.width-w)//2+w,y+h),mask.resize((w,h),Image.Resampling.LANCZOS))
 label(art,'STAND OIL',56,1712,205,'#863c61')
 label(art,'S E O U L     /     1 5 1       Y A N G H W A - R O',309,853,36,'#803c5a')
 art.save(path/'Petal151.jpg',quality=97,subsampling=0)
 book=Image.new('RGB',(1024,1024))
 regions={}
 for i,(bg,ink,sub) in enumerate([('#e9eaf8','#2d3855','A U T U M N'),('#884662','#f8ebca','C O L O U R'),('#d5d876','#271323','P L U M'),('#f1bbca','#5a1a28','S E O U L')]):
  tile=Image.new('RGB',(512,512),bg)
  label(tile,'SEOUL   EDIT',34,450,91,ink,6);label(tile,sub,138,215,25,ink)
  b=ImageDraw.Draw(tile)
  for j in range(10):
   x=254+j*12
   b.ellipse((x-200,198+j*4,x+88,486-j*5),outline=ink,width=4)
  x=i%2*512;y=i//2*512;book.paste(tile,(x,y));regions[i]=((x+3)/1024,(y+3)/1024,(x+509)/1024,(y+509)/1024)
 book.save(path/'Zine151.png')
 return regions
