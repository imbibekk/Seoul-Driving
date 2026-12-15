"""Assign garment tints in rest-pose UV space so sleeves follow the gait.
All assets sample the original model textures. Hands and heads keep the source color.
"""
from PIL import Image,ImageDraw,ImageFilter
import numpy as np
colors={
 0:['913e35','3f624b','b99564','434e78'],
 1:['a6bc75','ae5153','5c669a','ba805c'],
 2:['975345','496b64','8e5c80','c79762'],
 3:['d33e1c','7a8d67','f69d32','56335d'],
 4:['9e6873','4b8c7b','697dc1','b6a371'],
 5:['37436a','614355','6a8b81','996439'],
 6:['918171','42727a','905442','364970'],
 7:['697490','955054','527468','bb8556']}
def build(root,meshes,objects,mats):
 looks={};walkers=[]
 for i,palette in colors.items():
  key='Local'+str(i)
  src=np.frombuffer(meshes[key][key],dtype='<f4').reshape(-1,3,5)
  assert src[:,:,3:].min()>=-.001 and src[:,:,3:].max()<=1.001
  H=src[:,:,2].max()
  x,y,z=src[:,:,:3].mean(1).T
  h=z/H
  lo=[.432,.445,.482,.459,.437,.297,.471,.474][i]
  hi=[.842,.839,.813,.776,.836,.794,.836,.798][i]
  p=np.minimum((h-lo)/.034,(hi-h)/.038).clip(0,1)
  if i not in (0,1,3,4,5):p*=np.where(abs(y)>.169,((h-.589)/.048).clip(0,1),1)
  if i in (0,1):p*=np.where(abs(y)>.166,((h-(.459 if i==0 else .44))/.02).clip(0,1),1)
  if i==3:
   # The turquoise shirt, sleeves and backpack end at different heights.
   # Classify each face by the original albedo sampled at its UV centroid.
   uv0=src[:,:,3:].mean(axis=1)
   with Image.open(root/'Content/Seoul/Data'/mats[key]['tex']) as img:
    swatch=np.array(img.convert('RGB'))
   tx,ty=np.clip(uv0,0.,.999999).T
   r,g,b=swatch[(ty*swatch.shape[0]).astype(int),(tx*swatch.shape[1]).astype(int)].astype(float).T
   p=((g>r*1.17)&(b>r*1.2)&(h>.371)&(h<.871)).astype(float)
  if i==5:p*=np.where(abs(y)>.172,((h-.473)/.03).clip(0,1),1)
  size=1024
  img=Image.new('RGB',(size,size))
  d=ImageDraw.Draw(img)
  covered=Image.new('L',img.size);dc=ImageDraw.Draw(covered)
  uv=(src[:,:,3:]*size).astype(int).reshape(-1,6)
  for tri,t in zip(uv,p):
   dc.polygon(tri.tolist(),255)
   if t<=0:continue
   c=round(255*float(t))
   d.polygon(tri.tolist(),(c,c,c))
  mask=key+'_Fabric_Masks.png'
  # Normalize by occupied texels. An ordinary blur blends black gutters
  # into the material on both sides of every UV seam.
  blur=ImageFilter.GaussianBlur(4.35)
  total=np.asarray(covered.filter(blur),dtype=np.float32)
  dye=np.asarray(img.getchannel(0).filter(blur),dtype=np.float32)
  normalized=np.clip(np.rint(255*dye/np.maximum(total,1)),0,255).astype('uint8')
  # Protect solid colours on chart fragments close to other body parts.
  base=np.asarray(img.getchannel(0),dtype=np.float32)
  limited=np.clip(normalized,base-20,base+20)
  normalized=np.where(np.asarray(covered)>0,limited,normalized).astype('uint8')
  img=Image.fromarray(normalized).convert('RGB')
  img.save(root/'Content/Seoul/Data'/mask)
  for k,tint in enumerate(palette,1):
   # Mix some luminance into very saturated tops while retaining fabric contrast.
   value=[.88,.86,.82,.89,.96,.81,.87,.88][i]
   gain=[1.16,1.06,1.19,1.86,4.9,1.49,1.48,1.51][i]
   mats[key+'_'+str(k)]={**mats[key],'cloth':dict(mask=mask,tint=tint,value=value,gain=gain)}
 seen=[0]*8
 for index,(name,*rest) in enumerate(objects):
  if not name.startswith(('Local','Stroll')):continue
  i=int(name[6] if name.startswith('Stroll') else name[5])
  variant=(seen[i]*3+i*2+1)%5
  seen[i]+=1
  key='Local'+str(i)+('_'+str(variant) if variant else '')
  looks[str(index)]=key
  if name.startswith('Stroll'):walkers.append(variant)
 (root/'Content/StreetData/outfits.csv').write_text(''.join(str(k)+'\n' for k in walkers))
 return looks
