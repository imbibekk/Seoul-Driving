"""Author tangent normals and packed glTF masks from the embedded Mint textures.
Map changes are deterministic and never modify the source models or their albedo.
"""
import io
import numpy as np
from PIL import Image,ImageFilter,ImageDraw

def surfaces(folder,name,doc,view,primitive,car):
 material=doc['materials'][0]
 def image(slot):
  idx=doc['textures'][slot['index']]['source']
  return Image.open(io.BytesIO(view(doc['images'][idx]['bufferView']))).convert('RGB')
 pbr=material['pbrMetallicRoughness']
 albedo=image(pbr['baseColorTexture'])
 packed=image(pbr['metallicRoughnessTexture'])
 normal=image(material['normalTexture'])
 assert albedo.size==packed.size==normal.size==(2048,2048)
 occ,rough,metal=np.asarray(packed,dtype=np.float32).transpose(2,0,1)/255.
 nx,ny,nz=np.asarray(normal,dtype=np.float32).transpose(2,0,1)/127.5-1.
 if car:
  # Keep a specular clear surface on wet panels. Leave diffuse trim rough.
  dull=np.clip((rough-.61)*3.5,0,1)
  rough=np.clip(.048+.245*rough+.41*dull,.095,.68)
  metal=np.clip(metal*1.58,0,.85)
  nx*=.83
  ny*=.83
 else:
  # Approximate garment coverage in the undeformed atlas. Suppress weave
  # around hands, faces, shoes and hair. Feather the edge at UV seams.
  coverage=Image.new('L',(1024,1024))
  pen=ImageDraw.Draw(coverage)
  x,y,z=primitive[:,:,:3].mean(1).T
  h=z/primitive[:,:,2].max()
  garment=(h>.071)&(h<.837)&((abs(y)<.175)|(h>.54)|(h<.348))
  for tri in (primitive[garment,:,3:]*1024).astype(int).reshape(-1,6):
   pen.polygon(tri.tolist(),255)
  weave=np.asarray(coverage.filter(ImageFilter.GaussianBlur(1.5)).resize(albedo.size),dtype=np.float32)/255
  # Lift highlight contrast in the smoother parts of the face and cap.
  rough=np.clip(.56*rough+.103+.145*weave,.32,.86)
  metal=np.maximum(metal-.025,0)
  gray=albedo.convert('L')
  micro=(np.asarray(gray,dtype=np.float32)-np.asarray(gray.filter(ImageFilter.GaussianBlur(1.6)),dtype=np.float32))/255.
  v,u=np.indices((48,48),dtype=np.float32)
  knit=np.sin(u*np.pi/2+.9*np.cos(v*np.pi/3))*np.cos(v*np.pi/2)
  fiber=np.tile(knit,(43,43))[:2048,:2048]
  height=np.clip(micro,-.13,.13)*(.96+weave*.95)+.036*weave*fiber
  dy,dx=np.gradient(height)
  # glTF stores V down the image. Tangent-space +Y in a GL normal
  # is toward the top. The Unreal importer flips G once.
  nx=nx*1.21-dx
  ny=ny*1.21+dy
  rough+=.023*weave*fiber
 length=np.sqrt(nx*nx+ny*ny+nz*nz).clip(.001,None)
 def save(filename,a,b,c):
  values=np.stack((a,b,c),axis=2)
  pixels=np.rint(values.clip(0,1)*255).astype('uint8')
  Image.fromarray(pixels).save(folder/filename,quality=94,subsampling=0)
  return filename
 return dict(normal=save(name+'_nor_gl.jpg',.5+.5*nx/length,.5+.5*ny/length,.5+.5*nz/length),
             packed=save(name+'_Surface_Masks.jpg',occ,rough,metal))
