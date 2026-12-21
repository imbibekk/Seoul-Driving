"""Read Seoul's walking network, registered road paint and OSM street tags.
Coordinates are metres east and south in the existing game projection.
The source snapshots are inputs at build time only.
"""
import csv
from collections import Counter
import io
import json
from pathlib import Path
import sys
import zipfile

import numpy as np
import shapely as g
import pyproj

from field_base import book, district, earth, project, sha, shape_reader, ref, db

OUTPUT = ref/'Footways'
TILES = db/'Footways'
NO = {'no', 'private', 'restricted', 'permit', 'customers', 'military', 'delivery',
      'destination', 'agricultural', 'forestry', 'employees', 'residents'}
CARRIAGE = {'motorway', 'trunk', 'motorway_link', 'trunk_link', 'raceway'}
# The walking link register is separate from the T-GIS crossing register.
CITY, SHARED, SIDEWALK, OSM_PATH, TAG = 1, 2, 3, 4, 5
CROSS, OSM_CROSS, FORBIDDEN, WALL, PLATFORM = 6, 7, 8, 9, 10


def write_index(path, features, **columns):
    """Flat offsets instead of Python objects, so loading never needs unpickling."""
    xy, ids = g.get_coordinates(features, return_index=True)
    starts = np.flatnonzero(np.r_[True, np.diff(ids) != 0])
    assert len(starts) == len(features)
    np.savez(path, xy=xy.astype('<f4'), starts=starts.astype('<i4'), **columns)


def read_index(path):
    with np.load(path, allow_pickle=False) as z:
        xy, starts = z['xy'], z['starts']
        sizes = np.diff(np.r_[starts, len(xy)])
        geom = g.linestrings(xy, indices=np.repeat(np.arange(len(sizes)), sizes))
        return geom, {k:z[k] for k in z.files if k not in ('xy','starts')}


def municipal(source, cache):
    data = source/'OA-21208.csv'
    codebook = source/'OA-21208-1.xlsx'
    # Read the permission bits from the accompanying workbook. Mixed traffic
    # links establish access only. They do not on their own imply two sidewalks.
    codes = {str(code):meaning for row in book(codebook,6)
             for code,meaning in [[i for i in row if i is not None][:2]]}
    assert len(codes)==16 and all(('보행자' in v)==k.startswith('1') for k,v in codes.items())
    nodes = {}
    links, codes_used, attrs = [], Counter(), []
    with data.open(encoding='cp949',newline='') as f:
        reader=csv.reader(f)
        headers=next(reader)
        assert headers[14:22] == ['고가도로','지하철네트워크','교량','터널','육교','횡단보도','공원,녹지','건물내']
        for r in reader:
            assert len(r)==23
            if r[0]=='NODE':
                key=int(r[2])
                if key in nodes:
                    raise ValueError('Duplicate node')
                nodes[key]=r[1]
            else:
                assert r[0]=='LINK' and r[6] in codes
                perm=r[6]
                codes_used[perm]+=1
                flags=sum(1<<k for k,v in enumerate(r[14:22]) if v=='1')
                assert all(v in ('0','1') for v in r[14:22])
                attrs.append((int(r[5]), int(r[7]), int(r[8]), int(perm,2), flags))
                links.append(r[4])
    ids, a, b, modes, flags = np.array(attrs,dtype='i8').T
    assert len(set(ids))==len(ids)
    origins = {k:i for i,k in enumerate(nodes)}
    pos = earth(g.get_coordinates(g.from_wkt(list(nodes.values()))))
    lines = g.transform(g.from_wkt(links),earth)
    i = np.array([origins.get(n,-1) for n in a])
    j = np.array([origins.get(n,-1) for n in b])
    # A few links terminate outside the published node set or have a
    # mismatched endpoint. Exclude the entire link in either case.
    x = g.get_coordinates(g.get_point(lines,0))
    y = g.get_coordinates(g.get_point(lines,-1))
    error = np.maximum(np.linalg.norm(x-pos[i],axis=1),np.linalg.norm(y-pos[j],axis=1))
    geometry = (i>=0)&(j>=0)&(a!=b)&(error<=.85)&(g.length(lines)>.35)
    # OA-21208's headings conflict with OA-21209. The arterial links
    # coincide by ID and full WKT but appear in the last flag column, not
    # the column labelled 횡단보도. Never turn another flag into a sidewalk.
    with (source/'OA-21209.csv').open(encoding='cp949',newline='') as f:
        arterial={int(r[5]):r[4] for r in csv.reader(f) if r[0]=='LINK' and r[4] and r[6].startswith('1')}
    crossing=np.array([arterial.get(int(key))==wkt for key,wkt in zip(ids,links)])
    surface = (flags==0)|(crossing&(flags==128))
    assert crossing.sum()>10000 and not (crossing&(flags==0)).any()
    kind = np.where(crossing, CROSS, np.where((modes&4)>0, SHARED, CITY))
    kind[(modes&8)==0] = FORBIDDEN
    valid = geometry & surface
    counts=Counter(int(v) for v in kind[valid])
    write_index(cache/'city.npz',lines[valid],ids=ids[valid],source=kind[valid],a=a[valid],b=b[valid],modes=modes[valid])
    summary=dict(nodes=len(nodes),links=len(lines),permissions=dict(codes_used),
                 arterial_links=len(arterial),matching_crossing_links=int(crossing.sum()),
                 crossing_flag_32=int((crossing&((flags&32)>0)).sum()),
                 crossing_flag_128=int((crossing&((flags&128)>0)).sum()),missing_endpoints=int(((i<0)|(j<0)).sum()),
                 rejected_geometry=int((~geometry).sum()),grade_or_interior=int((geometry&~surface).sum()),
                 walk_only_or_cycle=counts[CITY],shared=counts[SHARED],crossing=counts[CROSS],forbidden=counts[FORBIDDEN])
    print('OA-21208',summary,flush=True)
    return summary


def ground(t):
    for k in ('bridge','tunnel','indoor','construction'):
        if t.get(k,'no') not in ('no','false','0'):
            return False
    return t.get('layer','0')=='0' and t.get('level','0') in ('0','0.0','ground')


def osm_layers(cache):
    meta=json.loads((cache/'footways-osm.json').read_bytes())
    edges,ids,kinds,bs,trees,areas=[],[],[],[],[],[]
    road_tags={}
    for row in (cache/'footways.jsonl').open(encoding='utf8'):
        key,t,v=json.loads(row)
        h=t.get('highway')
        if not ground(t):
            continue
        if key<0:
            if t.get('natural')=='tree':
                trees.append(v[0])
            elif h=='bus_stop' or t.get('public_transport')=='platform':
                bs.append(v[0])
            continue
        if len(v)<2:
            continue
        direct=t.get('foot','')
        blocked=(direct in NO or (direct not in ('yes','permissive','designated','official') and t.get('access') in NO))
        if h:
            def side(which):
                value=t.get('sidewalk:'+which,t.get('sidewalk:both',t.get('sidewalk','')))
                if value in ('no','none','false','neither') or value in ('left','right') and value!=which:
                    return -1
                if value in ('yes','both',which):
                    return 1
                # 'separate' means use the way mapped separately.
                return 2 if value=='separate' else 0
            if h in CARRIAGE or blocked or side('left') or side('right'):
                # Retain endpoints in order to detect a reversal between a clipped
                # game piece and an OSM way before applying left/right tags.
                road_tags[key]=[side('left'),side('right'),int(blocked or h in CARRIAGE),v]
        crossing=t.get('footway')=='crossing' or t.get('crossing') not in (None,'no')
        if h in ('footway','pedestrian','path','corridor','steps','bridleway') or (
                h=='cycleway' and direct in ('yes','designated','permissive','official')):
            if covered_area(t,v) and not blocked:
                areas.append([key,1,v])
                continue
            if blocked:
                k=FORBIDDEN
            elif crossing:
                k=OSM_CROSS
            elif h in ('steps','corridor','bridleway'):
                continue
            elif t.get('footway')=='sidewalk':
                k=SIDEWALK
            else:
                k=OSM_PATH
        elif t.get('barrier') in ('wall','fence','retaining_wall','hedge','guard_rail',
                                   'jersey_barrier','city_wall','handrail','ditch','chain'):
            k=WALL
        elif (t.get('public_transport')=='platform' or h=='platform') and not t.get('railway'):
            k=PLATFORM
            if v[0]==v[-1]:
                areas.append([key,2,v])
        elif t.get('railway') in ('light_rail','rail','tram','narrow_gauge'):
            k=WALL
        elif (t.get('area:highway') in ('traffic_island','road','pedestrian','footway','sidewalk') or
              t.get('landuse') in ('grass','flowerbed') or t.get('natural') in ('wood','water','scrub')):
            if v[0]==v[-1]:
                areas.append([key,1 if t.get('area:highway') in ('footway','sidewalk','pedestrian') and not blocked else 3,v])
            continue
        else:
            continue
        edges.append(g.LineString(v))
        ids.append(key)
        kinds.append(k)
    write_index(cache/'osm.npz',edges,ids=np.array(ids),source=np.array(kinds))
    (cache/'ways.json').write_text(json.dumps(road_tags,separators=(',',':')))
    (cache/'areas.json').write_text(json.dumps(areas,separators=(',',':')))
    np.savez(cache/'sites.npz',stops=np.array(bs),trees=np.array(trees))
    print('OSM',Counter(kinds),len(road_tags),len(areas),len(bs),flush=True)
    return dict(snapshot=meta['as_of'],sha256=meta['sha256'],file=meta['source'],mapped_sidewalks=kinds.count(SIDEWALK),
                paths=kinds.count(OSM_PATH),crossing_ways=kinds.count(OSM_CROSS),road_tags=len(road_tags))


def covered_area(t,v):
    return t.get('area')=='yes' and len(v)>=4 and v[0]==v[-1]


def polygons(lines):
    xy,ids=g.get_coordinates(lines,return_index=True)
    return g.polygons(g.linearrings(xy,indices=ids))


def traffic_gis(source, official, cache):
    """Preserve projected outlines. A stale crosswalk must also match today's ID and location."""
    register = [r for r in book(official/'OA-23081-1.xlsx') if r[2] and r[7] and r[8]]
    positions=project([r[7:9] for r in register])
    keyed={r[2]: (r[4],r[5]=='유',p) for r,p in zip(register,positions)}
    from footway_register import districts
    extra,trace=districts(source,cache,keyed)
    central=set(keyed)
    keyed.update(extra)
    summary={'OA-22906':trace}
    for base,archive in [('A004_A','OA-15554-10.zip'),('A005_A','OA-15533-11.zip')]:
        crossing=base=='A004_A'
        z=zipfile.ZipFile(source/archive)
        if crossing:
            z=zipfile.ZipFile(io.BytesIO(z.read(next(k for k in z.namelist() if k.startswith(base)))))
        assert pyproj.CRS.from_wkt(z.read(base+'.prj').decode()).to_epsg()==5186
        reader=shape_reader(z,base)
        ids,features,styles,signals=[],[],[],[]
        for idx,feature in enumerate(reader.iterShapeRecords()):
            r=feature.record
            if (r.STAT_CDE,r.VIEW_CDE,r.EVE_CDE)!=('001','002','001'):
                continue
            if len(feature.shape.parts)!=1 or len(feature.shape.points)<4:
                continue
            if crossing:
                if r.MGRNU not in keyed:
                    continue
                category,signal,xy=keyed[r.MGRNU]
                styles.append(str(category))
                signals.append(signal)
            else:
                styles.append(r.A005_KND_C)
                signals.append(False)
            ids.append(r.MGRNU)
            features.append(g.LineString(feature.shape.points))
        projected=g.transform(np.array(features),project)
        rings=polygons(projected)
        ok = g.is_valid(rings)&(g.area(rings)>.32)
        offsets=np.zeros(len(rings))
        if crossing:
            targets=np.array([keyed[k][2] for k in ids])
            offsets=np.linalg.norm(g.get_coordinates(g.centroid(rings))-targets,axis=1)
            ok &= (offsets<=2.75)&(g.area(rings)>5)&(g.area(rings)<=800)
        # Process the current T-GIS shapes first. Additional records require
        # the same management number in the March district register.
        main=np.array([k in central for k in ids],dtype=bool) if crossing else np.ones(len(ids),bool)
        order=np.r_[np.flatnonzero(ok&main),np.flatnonzero(ok&~main)]
        write_index(cache/(base+'.npz'),projected[order],ids=np.array(ids)[order],style=np.array(styles)[order],
                    signal=np.array(signals)[order],gap=offsets[order])
        summary[base]=dict(original=len(reader),matched=int(ok.sum()))
        if crossing:
            summary[base].update(central=int((main&ok).sum()),district_only=int((~main&ok).sum()))
        print(base,summary[base],flush=True)
    return summary


def source(source, official, cache):
    cache.mkdir(exist_ok=True,parents=True)
    files=[source/s for s in ['OA-22906.csv','OA-21208.csv','OA-21208-1.xlsx','OA-21209.csv','OA-22240-4.xlsx','OA-15533-11.zip','OA-15554-10.zip']]
    files.extend(official/s for s in ['OA-23081-1.xlsx','TData-10144.csv','TData-10145.csv',
                                       'TData-10147.csv','OA-15537-9.zip','OA-15537-11.xlsx'])
    meta=dict(city=municipal(source,cache),osm=osm_layers(cache),gis=traffic_gis(source,official,cache),
              digests={f.name:sha(f) for f in files})
    from field_streets import observedLines
    _,items=observedLines(official/'OA-15537-11.xlsx',official/'OA-15537-9.zip')
    # A confirmed yellow centre line separates traffic, not two walking paths.
    # Also retain explicit central bus-lane markings as a separate reservation.
    kinds,styles,ids,xy=zip(*(row for row in items if row[0] in (1,17)))
    write_index(cache/'marking.npz',g.transform([g.LineString(v) for v in xy],project),
                ids=ids,styles=styles,kinds=kinds)
    (cache/'sources.json').write_text(json.dumps(meta,indent=2,ensure_ascii=False)+'\n')


if __name__=='__main__':
    source(*map(Path,sys.argv[1:]))
