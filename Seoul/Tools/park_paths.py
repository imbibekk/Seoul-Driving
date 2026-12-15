"""Select a straight, tree-lined stretch of a mapped path within each district.
Usage: python Tools/park_paths.py /path/to/seoul-drive
"""
import json,math,struct,sys,zlib
from pathlib import Path
import numpy as np
from shapely.geometry import Polygon,LineString
from shapely import STRtree,points
root=Path(__file__).resolve().parents[1]
db=root/'Content/Metro'
rings=(db/'districts.bin').read_bytes()
geom={};offset=0
for region in json.loads((root/'Reference/Metro/data.json').read_bytes())['districts']:
    size=struct.unpack_from('<i',rings,offset)[0];offset+=4
    geom[region['name']]=Polygon(np.frombuffer(rings,'<f4',count=size*2,offset=offset).reshape(size,2)).buffer(0)
    offset+=size*8
areas=[dict(name=line.split('|')[0]) for line in (db/'index.txt').read_text().splitlines()[:25]]
regions=[geom[a['name']] for a in areas]
assert offset==len(rings) and len(geom)==len(areas)==25
districts=STRtree(regions)
choices=[[] for d in areas]
def read_tile(src):
    data=json.loads((Path(sys.argv[1])/'public/data/seoul'/(src.stem+'.json')).read_bytes())
    parks=[a for a in data['areas'] if a['name'] and a['kind'] in ('forest','park','wood','garden')]
    if not parks:return
    shapes=[Polygon(a['ring'],a.get('holes',[])).buffer(0) for a in parks]
    index=STRtree(shapes)
    blob=zlib.decompress(src.read_bytes()[4:])
    _,x,y,num=struct.unpack_from('<Iiii',blob)
    if not num:return
    g=np.frombuffer(blob,dtype='<u2',offset=24+256*256*4,count=4*num).reshape(num,4)
    xy=g[:,:2]/32+[1000*x,1000*y]
    stems=STRtree(points(xy))
    for path in data['roads']:
        if path['kind'] not in ('path','footway','pedestrian','track') or path['bridge'] or path.get('layer',0)!=0:continue
        for a,b in zip(path['points'],path['points'][1:]):
            size=math.dist(a,b)
            if size<19:continue
            mid=LineString([a,b]).interpolate(.5,normalized=True)
            which=index.query(mid,predicate='within')
            if not len(which):continue
            near=stems.query(mid,predicate='dwithin',distance=37.)
            if len(near)<3:continue
            area=int(which[0]);park=parks[area]
            for dist in districts.query(mid,predicate='within'):
                for start,end in ((a,b),(b,a)):
                    vec=(np.array(end)-start)/size
                    first=np.array(mid.coords[0])-vec*7.5
                    line=LineString([first,first+vec*15])
                    if not shapes[area].covers(line) or not regions[dist].covers(line):continue
                    loc=xy[near]-first
                    ahead=loc@vec
                    lateral=loc@np.array([-vec[1],vec[0]])
                    if ((ahead>-4)&(ahead<18)&(abs(lateral)<2)).any():continue
                    left=np.sum((ahead>0)&(ahead<28)&(lateral>2)&(lateral<14))
                    right=np.sum((ahead>0)&(ahead<28)&(lateral< -2)&(lateral>-14))
                    score=min(4,min(left,right))*7+min(10,left+right)*2+min(75,size)*.24+min(len(near),38)*.64
                    choices[dist].append(dict(district=areas[dist]['name'],name=park['name'],area=park['id'],path=path['id'],tile=src.stem,kind=path['kind'],width=path['width'],segment=[start,end],origin=first.round(4).tolist(),heading=round(math.atan2(*vec[::-1]),9),stems=len(near),pine=int((g[near,3]>=32768).sum()),score=round(float(score),3)))
for f in sorted((root/'Content/Metro/Landscape').glob('*.bin')):read_tile(f)
sites=[]
for i,options in enumerate(choices):
    options.sort(key=lambda p:-p['score'])
    print(i,len(options),[(p['name'],p['tile'],p['pine']) for p in options[:2]])
    sites.append(options[:12])
dest=root/'Reference/Metro/Woodland'
(dest/'Paths.json').write_text(json.dumps(sites,ensure_ascii=False,indent=1)+'\n')
