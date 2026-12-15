"""Build a two-metre navigation field for a fictional boat from the city tiles.
The data describes this game only. No real depth or navigation information."""
from pathlib import Path
import zlib,struct,math,json,tempfile,subprocess,sys
import numpy as np
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parents[1];db=root/'Content/Metro';ref=root/'Reference/Metro'
# Bounding box of the main river in the supplied extract, north-up.
X=-16000;Y=-5000;pitch=2;W=17000;H=7000
def xy(x,y):return ((x-X)/pitch,(y-Y)/pitch)
def level(x):
 return np.interp(x,[-16000,-13000,-9900,1600,4750,9000,18000],[-40.1,-40.,-39.2,-38.95,-37.0,-35.3,-35.])
def build(staging):
 world=(db/'world.bin').read_bytes()
 dem=np.frombuffer(world,'<f4',offset=len(world)-841*721*4).reshape(721,841)
 x0,y0,step,_,_=struct.unpack_from('<5i',world,len(world)-841*721*4-20)
 def ground(x,y):
  a=(x-x0)/step;b=(y-y0)/step;i=int(a);j=int(b);a-=i;b-=j
  return (1-b)*((1-a)*float(dem[j,i])+a*float(dem[j,i+1]))+b*((1-a)*float(dem[j+1,i])+a*float(dem[j+1,i+1]))
 field=np.zeros((H,W),'u1')
 obstacles=Image.new('L',(W,H),0);draw=ImageDraw.Draw(obstacles)
 def circle(x,y,r,k):
  a,b=xy(x,y);d=r/pitch;draw.ellipse((a-d,b-d,a+d,b+d),fill=k)
 def test(x,y):
  a,b=map(int,xy(x,y));return 0<=a<W and 0<=b<H and field[b,a]
 water=[];segments=[];pillars=[];spans=[]
 for file in sorted(db.glob('*[0-9]_*[0-9].bin')):
  tx,ty=map(int,file.stem.split('_'));u,v=tx*1000,ty*1000
  if not (X<=u<18000 and Y<=v<9000):continue
  raw=zlib.decompress(file.read_bytes()[4:])
  if not (np.frombuffer(raw,'u1',count=10000,offset=40816)==2).any():continue
  m=np.frombuffer(zlib.decompress((db/'Ground'/file.name).read_bytes()[4:]),'u1').reshape(1024,1024,4)[12:-12,12:-12]
  a,b=map(int,xy(u,v))
  valid=(m[:,:,1]==255)&(m[:,:,0]>20)
  field[b:b+500,a:a+500]=valid.reshape(500,2,500,2).all((1,3))
  water.append(file.stem)
  pos=50816
  def get(fmt):
   nonlocal pos
   t=struct.unpack_from('<'+fmt,raw,pos);pos+=struct.calcsize('<'+fmt);return t
  for _ in range(get('i')[0]):
   h,k,n,verts,tri=get('fiiii');pos+=n*4+verts*8+tri*4
  for _ in range(get('i')[0]):
   w,flags,lanes,n=get('fiii')
   points=np.frombuffer(raw,'<f4',count=n*3,offset=pos).reshape(-1,3);pos+=12*n
   distance=0.
   for (ax,ay,za),(bx,by,zb) in zip(points.tolist(),points.tolist()[1:]):
    length=math.hypot(bx-ax,by-ay)
    if length<=.08:continue
    if flags&2:
     if flags&4 and w>=5.5:
      nextP=(int(distance/41.)+1)*41.-distance
      while nextP<=length:
       t=nextP/length;x=ax+(bx-ax)*t;y=ay+(by-ay)*t
       if za+(zb-za)*t-ground(x,y)>3.02:
        pillars.append((x,y,math.hypot(w*.217,1.24)))
        spans.append((tx,ty,x,y,za+(zb-za)*t,-(by-ay)/length,(bx-ax)/length,w))
       nextP+=41.
     segments.append((ax,ay,za,bx,by,zb,w,2))
    elif not flags&1:segments.append((ax,ay,za,bx,by,zb,w,1))
    distance+=length
  n=get('i')[0]
  for x,y,k in np.frombuffer(raw,'<f4',count=n*3,offset=pos).reshape(-1,3).tolist():
   if test(x,y):circle(x,y,3,4)
 clearances=[];riverposts=[]
 with (db/'han_piers.bin').open('wb') as file:
  for span in spans:
   if test(span[2],span[3]):file.write(struct.pack('<2i6f',*span))
 for ax,ay,za,bx,by,zb,w,kind in segments:
  if kind==1:
   if any(test(x,y) for x,y in [(ax,ay),(bx,by),((ax+bx)*.5,(ay+by)*.5)]):draw.line([xy(ax,ay),xy(bx,by)],fill=2,width=max(1,math.ceil((w+2)/pitch)))
   continue
  h=min(za-ground(ax,ay),zb-ground(bx,by))
  if test((ax+bx)*.5,(ay+by)*.5):clearances.append([ax,ay,bx,by,w,h])
  if h<4.85 or min(za-level(ax),zb-level(bx))<5.45:draw.line([xy(ax,ay),xy(bx,by)],fill=3,width=max(1,math.ceil((w+2)/pitch)))
 for x,y,r in pillars:
  circle(x,y,r+1,5)
  if test(x,y):riverposts.append([x,y,r])
 for rail in json.loads((ref/'Rail.json').read_bytes())['corridors']:
  coords=np.array(rail['track_xyz']);arc=np.r_[0,np.linalg.norm(np.diff(coords[:,:2],axis=0),axis=1).cumsum()]
  def at(j):return np.array([np.interp(j,arc,c) for c in coords.T])
  for t,a,b in rail['piers']:
   q=at(t);d=at(t+5)-at(t-5);v=d[[1,0]]*[-1,1]/np.linalg.norm(d)
   for off in set([a,b]):
    x,y=q[:2]+off*v;circle(x,y,2.5,6)
    if test(x,y):riverposts.append([x,y,1.5])
 # Restrict playable water to the mapped municipal boundary.
 idx=4+762*20
 idx+=4+struct.unpack_from('<i',world,idx)[0]*24
 n=struct.unpack_from('<i',world,idx)[0]
 poly=np.frombuffer(world,'<f4',count=n*2,offset=idx+4).reshape(-1,2)
 boundary=Image.new('L',(W,H),0)
 ImageDraw.Draw(boundary).polygon([xy(x,y) for x,y in poly.tolist()],fill=1)
 field*=np.asarray(boundary)
 field.tofile(staging/'wet')
 mask=np.asarray(obstacles);mask.tofile(staging/'mask')
 print('wet tiles',len(water),'bridge posts',len(riverposts),'area before clearance',field.sum()*4e-6,'bridge sections',len(clearances))
 print('height above water',np.percentile(np.array(clearances)[:,-1],[0,10,25,50,90,100]))
 (staging/'bridge.json').write_text(json.dumps(dict(tiles=water,piers=riverposts,deck=clearances)))
def compile_route(stage):
 import shapely as g
 field=np.memmap(stage/'clear','u1',mode='r',shape=(H,W))
 def margin(p):
  a,b=np.floor((p-[X,Y])/pitch).astype(int).T
  return field[b,a]
 def sample(p,step):
  arc=np.r_[0,np.linalg.norm(np.diff(p,axis=0),axis=1).cumsum()]
  return np.stack([np.interp(np.linspace(0,arc[-1],math.ceil(arc[-1]/step)+1),arc,t) for t in p.T],axis=1)
 raw=np.fromfile(stage/'path','i4');starts=[];path=[]
 while len(raw):
  n=raw[0];q=raw[1:n+1];raw=raw[n+1:]
  p=np.array([q%W*2+X+1,q//W*2+Y+1]).T
  starts.append(p[0]);path.extend(p[:-1])
 starts.append(p[-1]);path.append(p[-1]);path=np.array(path)
 def smooth(p,r):
  kernel=np.exp(-.5*(np.arange(-r*3,r*3+1)/r)**2)
  return np.stack([np.convolve(np.pad(col,r*3,mode='reflect',reflect_type='odd'),kernel/kernel.sum(),'valid') for col in p.T],axis=1)
 # Preserve the sampled clearance in bridge passages, then smooth more widely in open water.
 base=sample(path,1.5)
 for radius in [40,24,12,6,3,2,1]:
  fitted=smooth(base,radius);dist=np.linalg.norm(fitted-base,axis=1)
  free=margin(fitted)
  ok=(free>=np.minimum(36,margin(base)))&(dist<np.maximum(2.,margin(base)*.36))
  w=np.pad(ok.astype(float),radius,mode='edge')
  u=np.convolve(w,np.ones(2*radius+1)/(2*radius+1),'valid')
  proposal=base+(fitted-base)*u[:,None]
  for spread in [50,20,8,3,1]:
   danger=margin(proposal)<14
   if not danger.any():break
   risk=np.maximum(0.,1.-abs(np.arange(-spread,spread+1)/spread))
   weight=np.minimum(1.,np.convolve(danger,risk,'same'))
   proposal+=weight[:,None]*(base-proposal)
  base=proposal
 result=sample(base,2.0)
 detail=sample(result,.25)
 print('clearance samples',np.percentile(margin(detail),[0,1,50,100])*.5,'zero',sum(margin(detail)==0),flush=True)
 if (margin(detail)==0).any():
  np.save(stage/'danger.npy',detail[margin(detail)==0])
  raise ValueError('Route hit navigation boundary')
 points=g.LineString(result);marks=[points.project(g.Point(p)) for p in starts]
 labels=['West reach','Gangseo','Gayang','Mangwon','Dangsan','Mapo','Hangang Bridge','Banpo','Dongho','Seoul Forest','Cheongdam','Jamsil','Gwangnaru','Godeok','East reach']
 assert len(marks)==len(labels)
 rawdata=json.loads((stage/'bridge.json').read_text())
 # A 10 m grid shapes the river near shore. Keep enough flat water for the moving camera.
 from PIL import ImageFilter
 m=np.pad((field>0).reshape(H//5,5,W//5,5).any((1,3)),((0,1),(0,1)))
 arr=Image.fromarray((m*255).astype('u1')).filter(ImageFilter.MaxFilter(3))
 edge=np.maximum(np.array(arr),np.array(arr.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(.74))))
 meta=dict(description='Fictional cruise course, game coordinates only. No connection to surveyed water depth or real vessel routes.',field=[X,Y,pitch,W,H],wet_area_km2=round(np.count_nonzero(field)*pitch*pitch*1e-6,4),supports=len(rawdata['piers']),water_tiles=len(rawdata['tiles']),km=round(points.length/1000,4),starts=[dict(label=label,s=round(d,3),p=[round(n,3) for n in points.interpolate(d).coords[0]]) for label,d in zip(labels,marks)],path=result.round(3).tolist())
 (ref/'Han.json').write_text(json.dumps(meta,separators=(',',':')))
 data=bytearray(struct.pack('<8i',0x48414e32,X,Y,pitch,W,H,len(result),len(marks)))
 data+=result.astype('<f4').tobytes()+np.array(marks,dtype='<f4').tobytes()
 for a in [field,edge]:
  b=zlib.compress(a,5)
  data+=struct.pack('<ii',a.nbytes,len(b))+b
 (db/'han.bin').write_bytes(data)
 print('Open channel',meta['km'],'km',meta['wet_area_km2'],'square km',len(data),'bytes')
if __name__=='__main__':
 with tempfile.TemporaryDirectory() as tmp:
  stage=Path(sys.argv[1] if len(sys.argv)>1 else tmp).resolve();stage.mkdir(exist_ok=True)
  if '--fit' not in sys.argv:
   build(stage)
   subprocess.run(['clang++','-std=c++20','-O3',str(root/'Tools/han_route.cpp'),'-o',stage/'search'],check=True)
   subprocess.run([stage/'search'],cwd=stage,check=True)
  compile_route(stage)
