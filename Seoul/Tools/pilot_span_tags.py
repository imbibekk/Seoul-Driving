"""Collect the original vertical attributes of building ways that may span a road."""
import argparse
import hashlib
import json
import math
from pathlib import Path

import osmium


FIELDS=('name','building','height','min_height','layer','building:min_level','building:levels','location')


def point(p):
    x=(p.lon-126.977)*111320.*math.cos(math.radians(37.574))
    return [round(x,3),round((37.574-p.lat)*111320.,3)]


def raised(tags):
    layer=tags.get('layer','')
    return layer.isdigit() and int(layer)>0 and tags.get('tunnel','no')=='no'


class Structures(osmium.SimpleHandler):
    def __init__(self):
        super().__init__()
        self.rows={}
        self.stations=[]
        self.rail=[]

    def node(self,item):
        if item.tags.get('railway')=='station' and item.tags.get('name') and item.location.valid():
            self.stations.append((item.id,item.tags.get('name'),point(item.location)))

    def way(self,item):
        if (item.tags.get('railway') in ('rail','subway','light_rail') and raised(item.tags)
                and item.tags.get('bridge') in ('yes','viaduct')
                and len(item.nodes)>=2 and all(n.location.valid() for n in item.nodes)):
            self.rail.append((item.id,int(item.tags['layer']),item.tags['bridge'],
                              [point(n.location) for n in item.nodes]))
        if (item.tags.get('building')!='bridge' and
                not (item.tags.get('building')=='train_station' and raised(item.tags)) and
                not (item.tags.get('building') and (item.tags.get('min_height') or item.tags.get('building:min_level')))):
            return
        self.rows[str(item.id)]={k:v for k,v in item.tags if k in FIELDS}


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('pbf',type=Path)
    p.add_argument('out',type=Path)
    a=p.parse_args()
    data=Structures()
    data.apply_file(str(a.pbf),locations=True,idx='flex_mem')
    with a.pbf.open('rb')as stream:
        identity=hashlib.file_digest(stream,'sha256').hexdigest()
    a.out.write_text(json.dumps(dict(osm_sha256=identity,ways=data.rows,stations=data.stations,rail=data.rail),ensure_ascii=False,sort_keys=True)+'\n')
    print(len(data.rows),'vertical building records')

