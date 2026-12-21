"""Independent spatial counts for candidate walks, individual blocks and districts."""
from collections import Counter
import json
from pathlib import Path
import struct
import sys

import numpy as np
import shapely as g

from field_base import db, district, regions
from footway_source import OUTPUT, read_index
from footway_roads import Streets, size


def original():
    paths=[]
    with (db/'walknet.bin').open('rb') as f:
        magic,n=struct.unpack('<ii',f.read(8))
        assert magic==0x534c5731
        for i in range(n):
            m=struct.unpack('<i',f.read(4))[0]
            paths.append(g.LineString(np.frombuffer(f.read(abs(m)*8),dtype='<f4').reshape(-1,2)))
        assert f.read()==b''
    return np.array(paths)


def pair_index(cache):
    with np.load(cache/'pairs.npz') as z:
        return g.STRtree(g.polygons(z['rings']))


def by_district(indices,values=None):
    k=indices>=0
    return np.bincount(indices[k],weights=values[k] if values is not None else None,minlength=25)


def audit(cache,paths,report):
    roads=Streets(cache)
    pairs=pair_index(cache)
    signaled=report/'MedianReview.csv'
    # Count each legacy chain once. Its incident point, not the file's origin,
    # assigns the district. Require measurable longitudinal overlap.
    i,j=pairs.query(paths,predicate='intersects')
    parts=g.intersection(paths[i],pairs.geometries[j])
    use=g.length(parts)>.5
    i,j,parts=i[use],j[use],parts[use]
    a,first=np.unique(i,return_index=True)
    q=g.get_coordinates(g.centroid(parts[first]))
    districts=district(q)
    with np.load(cache/'pairs.npz') as z:
        near=z['left'][j[first]]
        far=z['right'][j[first]]
        tags=(roads.left[near]<0)|(roads.left[far]<0)
        islands=z['stops'][j[first]]|z['blue'][j[first]]
    with signaled.open('w',encoding='utf8') as f:
        f.write('legacy_id,district,east_m,south_m,osm_way_1,osm_way_2,explicit_no_inner_sidewalk,bus_corridor\n')
        for idx,d,(x,y),l,r,n,b in zip(a,districts,q,near,far,tags,islands):
            name=regions[d]['name'] if d>=0 else 'edge'
            f.write(f'{idx},{name},{x:.2f},{y:.2f},{roads.way[l]},{roads.way[r]},{int(n)},{int(b)}\n')
    print('Screened',len(paths),'candidate conflicts',len(a),'by district',by_district(districts),
          'no inner sidewalk tag',tags.sum(),'bus-associated',islands.sum(),flush=True)
    return dict(legacy=len(paths),candidates=len(a),count=by_district(districts).tolist(),
                outside=int((districts<0).sum()),tags=int(tags.sum()),bus=int(islands.sum()))


if __name__=='__main__':
    OUTPUT.mkdir(exist_ok=True,parents=True)
    out=audit(Path(sys.argv[1]),original(),OUTPUT)
    (OUTPUT/'Before.json').write_text(json.dumps(out,indent=2)+'\n')
