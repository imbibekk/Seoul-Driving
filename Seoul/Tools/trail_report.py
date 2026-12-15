"""Count eligible generated walkway segments with the same masks as MetroTimber.
Run in the project directory with numpy. Counts are in-game estimates and may
include tile margins, ramps, and overlapping ways.
"""
import json,math,struct,zlib,sys
from pathlib import Path
import numpy as np
d=Path('Content/Metro')
dem=np.frombuffer((d/'world.bin').read_bytes(),'<f4')[-841*721:].reshape(721,841)
han=(d/'han.bin').read_bytes()
off=32+8*struct.unpack_from('<i',han,24)[0]+15*4
size,packed=struct.unpack_from('<ii',han,off)
assert size==119000000
river=zlib.decompress(han[off+8:off+8+packed])
courts=json.loads('['+Path('Source/Seoul/Private/MetroPalaceGround.inl').read_text().strip().replace('{','[').replace('}',']').rstrip(',')+']')
def court(x,y):
 if abs(x-5871)<17 and abs(y+1725)<17:return True
 for _,_,_,levels,cx,cy,u,v,a,b,_,_ in courts:
  dx=x-cx;dy=y-cy
  if max(abs(dx),abs(dy))>95:continue
  if abs(dx*u+dy*v)<a+6 and -b-4<dy*u-dx*v<(16 if levels==0 else 76 if levels==2 else 41):return True
 return False
def channel(x,y):
 i=math.floor((x+16000)/2);j=math.floor((y+5000)/2)
 return 0<=i<17000 and 0<=j<7000 and river[i+17000*j]
def z(x,y):
 x=min(839.99999,max(0.,(x+21000)/50));y=min(719.99999,max(0.,(y+16500)/50))
 i=int(x);j=int(y);x-=i;y-=j
 return (1-y)*((1-x)*float(dem[j,i])+x*float(dem[j,i+1]))+y*((1-x)*float(dem[j+1,i])+x*float(dem[j+1,i+1]))
def segments(f):
 raw=zlib.decompress(f.read_bytes()[4:])
 off=50816
 def count():
  nonlocal off
  m=struct.unpack_from('<i',raw,off)[0];off+=4;return m
 for _ in range(count()):
  _,_,k,n,r=struct.unpack_from('<fiiii',raw,off);off+=20+4*k+n*8+4*r
 for _ in range(count()):
  w,k,_,n=struct.unpack_from('<fiii',raw,off);off+=16
  if k&1 and 1.56<=w<=3.25:
   a,b,_=struct.unpack_from('<3f',raw,off)
   for j in range(1,n):
    c,e,_=struct.unpack_from('<3f',raw,off+12*j)
    length=math.hypot(c-a,e-b)
    if length>=13:yield a,b,c,e,length
    a,b=c,e
  off+=12*n
lines=[]
def measure(f):
 tx,ty=map(int,f.stem.split('_'));mask=zlib.decompress((d/'Ground'/f.name).read_bytes()[4:])
 def land(x,y):
  i=min(999,max(0,int(x-1000*tx)));j=min(999,max(0,int(y-1000*ty)))
  k=4*((j+12)*1024+i+12)
  return 2 if mask[k+1] else 1 if mask[k+2] else 0
 for a,b,c,e,length in segments(d/f.name):
  x=(a+c)*.5;y=(b+e)*.5
  if land(x,y)!=1:continue
  u=(c-a)/length;v=(e-b)/length
  across=.5*(z(x-v,y+u)-z(x+v,y-u))
  if abs(across)<.125 or court(x,y):continue
  if land(a+2*u,b+2*v)!=1 or land(c-2*u,e-2*v)!=1:continue
  if any(channel(a+n*u,b+n*v) or land(a+n*u,b+n*v)==2 for n in range(0,math.ceil(length),4)):continue
  lines.append([round(v,1) for v in (a,b,c,e)])
  yield length
tiles={}
files=sorted((d/'Landscape').glob('*.bin'))
for f in files:
 values=list(measure(f))
 if values:tiles[f.stem]=dict(segments=len(values),metres=round(sum(values),4),panels=sum(math.ceil(v/1.66) for v in values))
report=dict(scope='Modelled walkway candidates from game geometry, including tile margins and ramps. Overlapping ways are counted separately.',tiles_checked=len(files),tiles_with_segments=len(tiles),**{k:round(sum(t[k] for t in tiles.values()),3) for k in ('metres','panels','segments')})
print(report)
report['tiles']=tiles
Path('Reference/Metro/Woodland/Trails.json').write_text(json.dumps(report,indent=2)+'\n')

# Optional output for the interactive relief map. Use local metres with positive y south.
if len(sys.argv)>1:
 assert len(lines)==report['segments']
 Path(sys.argv[1]).write_text('const timberWays='+json.dumps(lines,separators=(',',':')))
