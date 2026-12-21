"""Tile the registered markings and sidewalk evidence on a shared 1 m grid.
Both sides of a tile seam must agree over the entire 12 m apron.
"""
from collections import defaultdict
from pathlib import Path
import json
import struct
import sys
import zlib

import numpy as np
import shapely as g

from footway_source import TILES, OUTPUT, read_index, polygons
from footway_space import WalkSpace
from footway_roads import tiles
from footway_paving import groups


def stamp(tree,bounds,x,y):
    mask=np.zeros((1024,1024),dtype=bool)
    shapes=tree.geometries[tree.query(bounds)]
    if not len(shapes):
        return mask
    limits=g.bounds(shapes)
    limits[:,[0,1]]=np.floor(limits[:,[0,1]])
    limits[:,[2,3]]=np.ceil(limits[:,[2,3]])+1
    limits=np.clip(limits-[x,y,x,y],0,1024).astype(int)
    gx=np.arange(1024,dtype='f8')+x+.5
    gy=np.arange(1024,dtype='f8')+y+.5
    for shape,(a,b,c,d) in zip(shapes,limits):
        if c>a and d>b:
            mask[b:d,a:c] |= g.contains_xy(shape,gx[None,a:c],gy[b:d,None])
    return mask


def build(cache,source):
    space=WalkSpace(cache,False)
    negative=np.r_[space.pairs.geometries,space.denied.geometries,space.islands]
    # Extend half a texel so filtering cannot bleed brick across the road edge.
    blocked=g.STRtree(g.buffer(negative,.74,quad_segs=1,join_style='bevel'))
    bands=groups(source/'OA-22240-4.xlsx',space,cache)
    asphalt,_=read_index(cache/'reservation.npz')
    traffic=g.STRtree(g.buffer(polygons(asphalt),.56,quad_segs=1))
    dividers=json.loads((cache/'dividers.json').read_bytes())
    outlines=defaultdict(list)
    for key,pin,reg,x,y,ux,uy,length,width,*extra in json.loads((cache/'zebras.json').read_bytes()):
        outlines[key].append((pin,x,y,ux,uy,length,width))
    repairs=json.loads((cache/'repairs.json').read_bytes())
    withheld=0
    for key,pin,reg,street,method,id_,x,y,ux,uy,length,width,pair in repairs:
        withheld+=int(method=='unresolved')
        outlines[key].append((pin,x,y,ux,uy,length,width))
    for markers in outlines.values():
        assert len(markers)==len(set(row[0] for row in markers))
    dest=TILES/'Surface'
    dest.mkdir(parents=True,exist_ok=True)
    counts={}
    for i,tile in enumerate(tiles()):
        key=tile.stem
        x,y=[int(t)*1000-12 for t in key.split('_')]
        bounds=g.box(x,y,x+1024,y+1024)
        def band(tree):
            return stamp(tree,bounds,x,y)
        mapped,shared,granite,listed,sajik,ornament,confirmed=map(band,bands)
        # A road name alone never creates a sidewalk. For a shared-access
        # link require corroboration by the 2025 administrative inventory.
        negative=band(blocked)&~confirmed
        grey=band(traffic)&~confirmed
        solid=((granite&(mapped|shared))|sajik)&~negative
        paving=(mapped|(shared&listed)|ornament)&~negative&~solid
        negative&=~grey
        planes=[negative,paving,solid,grey]
        marks=outlines.pop(key,[])
        lines=dividers.pop(key,[])
        counts[key]=[int(v[12:1012,12:1012].sum()) for v in planes]+[len(marks),len(lines)]
        raw=struct.pack('<Iii',0x46535732,len(marks),len(lines))
        raw+=b''.join(struct.pack('<i6f',*m) for m in marks)
        raw+=b''.join(struct.pack('<4fi',*m) for m in lines)
        raw+=b''.join(np.packbits(field,bitorder='little').tobytes() for field in planes)
        (dest/(key+'.bin')).write_bytes(struct.pack('<I',len(raw))+zlib.compress(raw,6))
        if i%150==0:
            print(i,key,counts[key],flush=True)
    assert not outlines and not dividers
    fields='masked_cells path_cells granite_cells asphalt_cells replaced_marks strokes'.split()
    result=dict(tiles=len(counts),fields=fields,counts=counts)
    result.update(zip(fields,map(int,np.array(list(counts.values())).sum(axis=0))))
    result.update(withheld=withheld,painted=result['replaced_marks']-withheld)
    (OUTPUT/'Surface.json').write_text(json.dumps(result,separators=(',',':'))+'\n')
    print('Total',len(counts),[result[k] for k in fields])


if __name__=='__main__':
    folder=Path(sys.argv[1])
    build(folder,Path(sys.argv[2]) if len(sys.argv)>2 else folder)
