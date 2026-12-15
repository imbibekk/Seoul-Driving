# Project markings onto individual generated pavement triangles. A single
# road ribbon suspended between two terrain samples can float at a camber.
class Pavement:
 def __init__(self):
  src=[np.frombuffer(stream,'<f4').reshape(-1,3,5)[:,:,:3].copy() for name,parts in meshes.items() if name.startswith('Ground_') for stream in parts.values()]
  a=np.concatenate(src).astype('f8')
  a=a[(a[:,:,0].max(1)>-52)&(a[:,:,0].min(1)<83)&(a[:,:,1].min(1)<113)&(a[:,:,1].max(1)>-115)]
  normals=np.cross(a[:,1]-a[:,0],a[:,2]-a[:,0])
  ok=normals[:,2]>1e-6
  self.xyz=a[ok]
  self.normals=normals[ok]
  self.polys=sh.polygons(self.xyz[:,:,:2])
  self.index=sh.STRtree(self.polys)
 def z(self,k,x,y):
  a,b,c=self.xyz[k,0];u,v,w=self.normals[k]
  return c-((x-a)*u+(y-b)*v)/w
 def height(self,x,y):
  idx=self.index.query(sh.Point(x,y),predicate='intersects')
  return max(self.z(k,x,y) for k in idx)
 def decal(self,material,x,y,width,depth,ang,uv=(0,0,1,1)):
  u,v,U,V=uv;dx=cos(ang);dy=sin(ang)
  quad2=sh.Polygon([(x+dx*i*width-dy*j*depth,y+dy*i*width+dx*j*depth) for i,j in [(-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5)]])
  for k in sorted(self.index.query(quad2,predicate='intersects')):
   for poly in polys(self.polys[k].intersection(quad2)):
    if poly.area<1.e-6:continue
    contour=list(sh.orient_polygons(poly).exterior.coords)[:-1]
    points=[];tex=[]
    for px,py in contour:
     a,b=px-x,py-y
     points.append((px,py,self.z(k,px,py)+.0024))
     tex.append((u+(U-u)*(.5-(dx*a+dy*b)/width),v+(V-v)*(.5-(-dy*a+dx*b)/depth)))
    for i in range(1,len(points)-1):
     tri(material,points[0],points[i],points[i+1],[tex[0],tex[i],tex[i+1]])
 def line(self,m,x,y,X,Y,w):
  self.decal(m,(x+X)/2,(y+Y)/2,hypot(X-x,Y-y),w,math.atan2(Y-y,X-x))
pavement=Pavement()
