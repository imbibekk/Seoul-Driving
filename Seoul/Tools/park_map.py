"""Clip local park outlines and path fragments for the 180 m trail inset."""
from pathlib import Path
import json,sys,zlib,struct,math
from shapely.geometry import Polygon,LineString,box
import numpy as np
root=Path(__file__).resolve().parents[1]
folder=root/'Reference/Metro/Woodland'
sites=json.loads((folder/'Selected.json').read_bytes())
racks=[s for s in json.loads((root/'Reference/Bikes/Stations.json').read_bytes())['stations'] if 'rack' in s]
for site in sites:
    closest=min(racks,key=lambda s:math.dist(site['origin'],s['rack']))
    site['bike']=dict(id=closest['id'],name=closest['name'],distance=round(math.dist(site['origin'],closest['rack'])))
    x,y=site['origin'];r=90
    view=box(x-r,y-r,x+r,y+r)
    local=dict(paths=[],park=[],trees=[],road=[],water=[])
    def points(g):
        return [[round(a-x,1),round(b-y,1)] for a,b in g.coords]
    def collect(g,key):
        if g.is_empty:return
        if g.geom_type=='Polygon':
            local[key].append([points(g.exterior)]+[points(c) for c in g.interiors])
        elif g.geom_type=='LineString':local[key].append(points(g))
        elif hasattr(g,'geoms'):
            for part in g.geoms:collect(part,key)
    for i in range(math.floor((x-r)/1000),math.floor((x+r)/1000)+1):
        for j in range(math.floor((y-r)/1000),math.floor((y+r)/1000)+1):
            k=f'{i}_{j}'
            src=Path(sys.argv[1])/'public/data/seoul'/(k+'.json')
            if not src.exists():continue
            data=json.loads(src.read_bytes())
            for a in data['areas']:
                if a['kind'] in ('park','garden','forest','wood','grass','water','scrub'):
                    collect(Polygon(a['ring'],a.get('holes',[])).buffer(0).intersection(view),'water' if a['kind']=='water' else 'park')
            for a in data['roads']:
                if len(a['points'])<2:continue
                collect(LineString(a['points']).intersection(view),'paths' if a['kind'] in ('footway','steps','pedestrian','track','path','cycleway') else 'road')
            f=root/'Content/Metro/Landscape'/(k+'.bin')
            if not f.exists():continue
            blob=zlib.decompress(f.read_bytes()[4:])
            num=struct.unpack_from('<i',blob,12)[0]
            stems=np.frombuffer(blob,dtype='<u2',offset=24+256*256*4,count=4*num).reshape(num,4)
            xy=stems[:,:2]/32+[1000*i-x,1000*j-y]
            use=np.max(abs(xy),axis=1)<r if num else []
            for (a,b),h,tag in zip(xy[use],stems[use,2],stems[use,3]):
                local['trees'].append([round(a,1),round(b,1),round(float(h)/3300,1),int(tag)>>15])
    site['map']=local
(folder/'Insets.json').write_text(json.dumps(sites,ensure_ascii=False,separators=(',',':')))
