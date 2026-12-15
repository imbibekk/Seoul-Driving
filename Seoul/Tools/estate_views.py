"""Pick one photographed elevation in each district. Keep a sight line to its address."""
from pathlib import Path
from shapely.geometry import Polygon,Point,LineString
import shapely as sh
import json,sys,math,functools
root=Path(__file__).resolve().parents[1];ref=root/'Reference/Residences'
city=Path(sys.argv[1])/'public/data/seoul'
homes=json.loads((ref/'Blocks.json').read_bytes())
zones=json.loads((ref/'Census.json').read_bytes())['districts']
@functools.lru_cache(32)
def mapdata(x,y):
 f=city/f'{x}_{y}.json'
 if not f.is_file():return [],[]
 t=json.loads(f.read_bytes())
 towers=[Polygon(b['ring']) for b in t['buildings'] if b['height']>=14 and len(b['ring'])>=3]
 lanes=[LineString(r['points']) for r in t['roads'] if len(r['points'])>1 and r['width']>=4 and not r['bridge'] and r['kind'] not in ('track','path','footway','motorway','pedestrian','steps','cycleway')]
 return towers,lanes
@functools.lru_cache(32)
def local(x,y):
 towers=[];roads=[]
 for i in range(x-1,x+2):
  for j in range(y-1,y+2):
   a,b=mapdata(i,j);towers+=a;roads+=b
 return sh.STRtree(towers),sh.STRtree(roads)
views=[]
for d,z in enumerate(zones):
 choices=[]
 for b in homes:
  if b['d']!=d or not b['label'] or not b['number'].isdigit() or len(b['number'])<2 or not b['roofs'] or not 26<=b['height']<=90:continue
  for j,wall in enumerate(b['walls']):
   k,x,y,nx,ny,w=wall
   if not 7.1<w<21:continue
   cost=abs(b['height']-49)*.165+abs(w-13.8)*.38+max(0,len(b['label'])-7)*1.2+(.2 if b['known'] else 4)
   choices.append((cost,b,j))
 valid=[]
 for cost,b,j in sorted(choices,key=lambda a:a[0])[:36]:
  k,x,y,nx,ny,w=b['walls'][j];obstacles,roads=local(math.floor(x/1000),math.floor(y/1000))
  for angle in (.44,-.44,.26,-.26,.63,-.63,.08):
   for dist in (49,39,59):
    a=math.atan2(ny,nx)+angle
    cx=x+math.cos(a)*dist;cy=y+math.sin(a)*dist
    pt=Point(cx,cy)
    road=roads.nearest(pt)
    if road is None:continue
    drive=roads.geometries[road];gap=drive.distance(pt)
    if gap>=30:continue
    # Clear both corners of the painted elevation, not just its centre.
    left=(x+nx*1.47-ny*w*.43,y+ny*1.47+nx*w*.43)
    right=(x+nx*1.47+ny*w*.43,y+ny*1.47-nx*w*.43)
    sight=Polygon([left,right,(cx,cy)]).buffer(1.18)
    if len(obstacles.query(sight,predicate='intersects')):continue
    score=cost+gap*.22+abs(abs(angle)-.44)*12+abs(dist-49)*.081
    valid.append((score,dict(district=z['name'],district_id=d,sample=b,wall=j,at=[round(cx,3),round(cy,3)],yaw=round(math.degrees(a+math.pi)%360,4),gap=round(gap,2),distance=dist)))
 assert valid,z
 selected=min(valid,key=lambda q:q[0])[1];views.append(selected)
 print(z['name'],selected['sample']['label'],selected['sample']['number'],selected['gap'],flush=True)
(ref/'Visits.json').write_text(json.dumps(views,indent=2,ensure_ascii=False))
with (root/'Source/Seoul/Private/MetroEstateViews.inl').open('w') as f:
 for v in views:
  b=v['sample'];i,x,y,nx,ny,w=b['walls'][v['wall']]
  key=b['tile'].split('_')
  print(' {TEXT("%s  /  %s"),%d,%s,%s,%d,%d,P(%.3f,%.3f),P(%.3f,%.3f),%.2f},'%(v['district'],b['number'],v['district_id'],*key,b['index'],i,*v['at'],x,y,w),file=f)
