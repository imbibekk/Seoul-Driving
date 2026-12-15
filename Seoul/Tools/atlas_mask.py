"""Avoid inferred foliage on measured hardscape, fields and beside mapped trunks. 2 m occupancy, one bit per site."""
from atlas_lib import *
from PIL import Image,ImageDraw
# Fit the municipal map extent. Derive the mask directly from the clipped triangles, including sites crossing file boundaries.
size=23000
canvas=Image.new('1',(size,19000));stamp=ImageDraw.Draw(canvas)
mem={}
for t,d,tag,typ,p,area,shown,info,base,n in read(out/'Spaces.json'):
 if typ in ('bed','garden'):continue
 if t not in mem:mem[t]=np.fromfile(cache/(t+'.faces'),dtype=[('s','<i4'),('p','<6f')])['p']
 for face in (mem[t][base:base+n]*.5+np.array([12000,9000]*3)).astype(int).tolist():stamp.polygon(face,1)
for _,_,_,_,(x,y),*rest in read(out/'Trees.json')+read(out/'Furniture.json'):
 u=x*.5+12000;v=y*.5+9000;stamp.ellipse((u-1,v-1,u+1,v+1),1)
arr=np.asarray(canvas)
buf=bytearray(struct.pack('<2i',0x434c5231,len(tiles)))
for t in tiles:
 x,y=map(int,t.split('_'));i=x*500+12000;j=y*500+9000
 a=arr[j:j+500,i:i+500];assert a.shape==(500,500)
 buf+=struct.pack('<2i',x,y)+np.packbits(a,bitorder='little').tobytes()
(dest/'Clear.bin').write_bytes(buf)
print('mask',len(buf))
