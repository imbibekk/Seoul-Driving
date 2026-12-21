"""Recover mapped one-way ramp beginnings lost across atlas tile cuts.

The base import sometimes inherits the receiving boulevard's width in one tile
while using 0.7 lanes (2.24 m) on the same OSM way in the next tile. Widths
here are model choices. They are never treated as surveyed street dimensions.
Only append a missing prefix, joining an exact OSM node to an exact tile cut
on the same directed way. Never connect streets by proximity alone.
"""
import argparse
import collections
import csv
import hashlib
import json
import math
import re
import struct
import subprocess
from pathlib import Path

import numpy as np
import shapely as g

from pilot_links import boundary
from pilot_rules import graph, digest, classify, EXCLUDED, UNCERTAIN

from pilot_join_records import FILES, REPORT, SITES, HOLD, require, validate


def candidates(atlas, existing):
    by_way = collections.defaultdict(list)
    for line in atlas.open('rb'):
        if b'_link"' not in line:
            continue
        tile, idx, way, width, lanes, speed, flags, kind, name, xy, *_ = json.loads(line)
        if way in existing and flags & 8 and not flags & 3 and kind.endswith('_link'):
            by_way[way].append([tile, idx, width, lanes, flags, xy])
    return {k:v for k,v in by_way.items() if min(r[2] for r in v)<=2.25 and max(r[2] for r in v)>=3.1}


def parts(entries):
    small = [r for r in entries if r[2]<=2.25]
    line = g.line_merge(g.union_all([g.LineString(r[-1]) for r in small]),directed=True)
    return small, line


def footprints(atlas, shapes):
    index = g.STRtree(shapes)
    tiles = set()
    for shape in shapes:
        x, y, u, v = shape.bounds
        for i in range(math.floor(x/1000)-1, math.floor(u/1000)+2):
            for j in range(math.floor(y/1000)-1, math.floor(v/1000)+2):
                tiles.add(f'{i}_{j}')
    found = collections.defaultdict(set)
    for line in atlas.open('rb'):
        if line.split(b'"')[1].decode() not in tiles:
            continue
        _, _, label, _, *_, outer, inner = json.loads(line)
        for j in index.query(g.Polygon(outer,inner),predicate='intersects'):
            found[j].add(label)
    return found


def city_routes(folder):
    """T-Data's two road-link tables. Positive direction, active links only."""
    records, shapes = [], []
    for number in (52,63):
        with (folder/f'TData-{number}.csv').open(encoding='utf-8-sig') as source:
            rows = csv.reader(source)
            next(rows)
            for row in rows:
                row = [s.replace("\ufeff","") for s in row]
                if len(row)<18 or row[17]!='1':
                    continue
                xy = [((float(lon)-126.977)*111320*math.cos(math.radians(37.574)),
                       (37.574-float(lat))*111320)
                      for lon,lat in re.findall(r'(12[67]\.\d+)\.(37\.\d+)',row[16])]
                if len(xy)<2:
                    continue
                line = g.LineString(xy)
                if line.length<1.:
                    continue
                shapes.append(line)
                records.append((row[0],int(row[3]),row[7]))
    require(records, 'No active T-Data links')
    return records, g.STRtree(shapes)


def national_routes(its):
    records, shapes = [], []
    for _, rec, wkb in map(json.loads,its.open()):
        if int(rec[1])>0:
            records.append(rec[:3])
            shapes.append(wkb)
    require(records, 'Empty ITS network')
    return records, g.STRtree(g.from_wkb(shapes))


def nearby(line, source):
    """Directionally compatible context. A nearby through lane is not proof
    of the number of lanes on a diverging or turning ramp."""
    records,index = source
    roads = index.geometries
    dist = np.linspace(.08,.92,max(5,math.ceil(line.length/6.)))*line.length
    c = g.line_interpolate_point(line,dist)

    def tangent(geo,s):
        d = g.get_coordinates(g.line_interpolate_point(geo,np.minimum(g.length(geo),s+3)))
        d -= g.get_coordinates(g.line_interpolate_point(geo,np.maximum(0.,s-3)))
        return d / np.maximum(np.linalg.norm(d,axis=1)[:,None],.001)

    i,j = index.query(c,predicate='dwithin',distance=10.)
    choices = collections.defaultdict(list)
    if len(i):
        dot = (tangent(line,dist)[i]*tangent(roads[j],g.line_locate_point(roads[j],c[i]))).sum(axis=1)
        for t,k,off,align in zip(i,j,g.distance(roads[j],c[i]),dot):
            if align>.895:
                choices[t].append((off+10*(1-align),int(k),off))
    matched = collections.defaultdict(list)
    for row in choices.values():
        score,k,gap = min(row)
        rec = records[k]
        if all(records[a][1]==rec[1] or s>score+1.4 for s,a,_ in row):
            matched[tuple(rec)].append(gap)
    return dict(samples=len(dist),links=[dict(id=str(r[0]),lanes=int(r[1]),road=r[2],samples=len(v),
                                             offset_m=round(float(np.median(v)),2)) for r,v in sorted(matched.items())])


def aerial_ref(line):
    # Locate the reference image for field review. Neither pixels nor keys
    # are distributed with the game.
    x,y = line.interpolate(.5,normalized=True).coords[0]
    lat = math.radians(37.574-y/111320)
    lon = 126.977+x/111320/math.cos(math.radians(37.574))
    return [18,int((lon+180)/360*2**18),int((1-math.asinh(math.tan(lat))/math.pi)/2*2**18)]


from pilot_register import accepted
from pilot_records import rows
from pilot_client import DATA
def paint_data(file):
    data=np.load(file)
    mask,info=accepted(DATA.parents[1]/'Content/Metro',DATA)
    obj,geo=data['lines'],data['xy']
    area=np.repeat(np.arange(len(obj)),data['sizes'])
    keep=np.isin(obj[area,2],[int(r['shape'])for r in rows(DATA/'CurrentLines.csv') if mask[int(r['shape'])]])
    keys=np.flatnonzero((area[1:]==area[:-1])&keep[:-1])
    p,q=geo[keys],geo[keys+1]
    d=q-p
    length=np.linalg.norm(d,axis=1)
    use=length>.01
    u=d[use]/length[use,None]
    return (g.STRtree(g.linestrings(np.stack([p[use],q[use]],axis=1))),obj[area[keys[use]]],u)

def paint_checks(raw,material):
    index,info,u=material
    line=g.LineString(raw)
    at=np.linspace(.08,.92,max(5,int(np.ceil(line.length/5.))))*line.length
    points=g.get_coordinates(g.line_interpolate_point(line,at))
    ahead=g.get_coordinates(g.line_interpolate_point(line,np.minimum(line.length,at+1.6)))
    back=g.get_coordinates(g.line_interpolate_point(line,np.maximum(0,at-1.6)))
    axis=(ahead-back)/np.linalg.norm(ahead-back,axis=1)[:,None]
    lat=axis[:,::-1]*[-1.,1.]
    lines=g.linestrings(np.stack((points-8.*lat,points+8.*lat),axis=1))
    i,j=index.query(lines,predicate='intersects')
    dirs=(u[j]*axis[i]).sum(axis=1)
    keep=abs(dirs)>.969
    i,j=i[keep],j[keep]
    crosses,ix=g.get_coordinates(g.intersection(lines[i],index.geometries[j]),return_index=True)
    positions=((crosses-points[i[ix]])*lat[i[ix]]).sum(axis=1)
    found=[[] for _ in points]
    for query,entry,x in zip(i[ix],j[ix],positions):
        kind,variant,feature=info[entry]
        found[query].append([int(kind),int(feature),round(float(x),2)])
    return found


def build(base,osm,atlas,official,its,terrain,current_lines,dest):
    nodes, arcs = graph(base)
    source = candidates(atlas/'roads.jsonl', set(arcs['way'].tolist()))
    ramp_nodes = json.loads((osm/'ramp_nodes.json').read_bytes())
    portals = {i:(p,{r[0] for r in row}) for i,p,row in json.loads((osm/'portals.json').read_bytes())}
    barred = {way for _,_,_,values in json.loads((osm/'tags.json').read_bytes())['barriers'].values()
              for way in values}
    raw = {w:(tags,xy) for w,tags,xy in map(json.loads,(osm/'ways.jsonl').open()) if w in source}
    pin = g.STRtree(g.points(nodes['p']))
    roads = g.STRtree(g.linestrings(np.stack([nodes['p'][arcs['a']], nodes['p'][arcs['b']]],axis=1)))
    border = boundary()
    withheld = {}
    selected = {}
    for way,entries in sorted(source.items()):
        small, line = parts(entries)
        if line.is_empty or line.length < 2.:
            withheld[way] = 'Duplicate or sub-2 m tile sliver'
            continue
        if way in HOLD:
            withheld[way] = HOLD[way]
            continue
        if line.geom_type!='LineString':
            withheld[way] = 'No continuous missing prefix'
            continue
        endpoints = [[int(i) for i in pin.query(g.Point(q),predicate='dwithin',distance=.036)]
                     for q in (line.coords[0],line.coords[-1])]
        if any(len(q)!=1 for q in endpoints):
            withheld[way] = 'No unique graph node at both exact endpoints'
            continue
        if way not in SITES:
            withheld[way] = 'Not reviewed against reference imagery and physical clearances'
            continue
        start, a, b, receiving, lanes, label = SITES[way]
        require(endpoints==[[a],[b]] and a!=b,f'{way}: endpoint drift')
        tags, full = raw[way]
        refs, attrs = ramp_nodes[str(way)]
        require(not (classify(tags)&(EXCLUDED|UNCERTAIN)) and way not in barred and
                tags.get('oneway')=='yes' and tags.get('bridge','no')=='no' and
                tags.get('tunnel','no')=='no' and tags.get('layer','0')=='0' and
                tags['highway'] in ('primary_link','secondary_link','trunk_link','tertiary_link','motorway_link'),
                f'{way}: access or grade changed')
        require(not {'lanes','lanes:forward','width','width:carriageway','maxwidth','maxwidth:physical',
                     'maxheight'}.intersection(attrs), f'{way}: respect tagged dimensions')
        require(len(refs)==len(full)==len(set(refs)) and refs[0]==start and
                math.dist(full[0],line.coords[0])<.03 and
                math.dist(portals[start][0],nodes[a]['p'])<.03 and
                all(abs(q[2]-2.24)<.002 and q[3]==1 and q[4]&11==8 for q in small),f'{way}: changed source')
        original = g.LineString(full)
        atlas_shape = g.union_all([g.LineString(r[-1]) for r in entries])
        last = original.project(g.Point(line.coords[-1]))
        require(border.covers(line) and line.is_simple and abs(last-line.length)<.035 and
                g.hausdorff_distance(original,atlas_shape,densify=.2)<.035 and
                any(abs(v/1000-round(v/1000))<.00001 for v in line.coords[-1]),
                f'{way}: tile cut or route shape mismatch')
        require(all(not (portals[ref][1]-{way}) or line.distance(g.Point(p))>.03
                    for p,ref in zip(full[1:],refs[1:])),f'{way}: hidden junction')
        head = arcs[receiving]
        incoming = [int(j) for j in np.flatnonzero(arcs['b']==a)
                    if int(arcs[j]['way']) in portals[start][1]-{way}]
        axis = nodes[head['b']]['p'] - nodes[b]['p']
        tip = np.subtract(line.coords[-1],line.coords[-2])
        require(incoming and head['way']==way and head['a']==b and head['flags']&8 and
                np.dot(tip,axis)>.94*np.linalg.norm(axis)*np.linalg.norm(tip) and
                not np.any((arcs['way']==way)&(arcs['b']==b)),f'{way}: direction or duplicate route')
        # Every source bend and every existing endpoint is retained. The
        # imported coordinates are rounded to centimetres before rendering.
        xy = np.array(line.coords)
        xy[0],xy[-1] = nodes['p'][a],nodes['p'][b]
        xy = g.get_coordinates(g.segmentize(g.LineString(xy),min(5.,line.length*.51)))
        require(len(xy)>2 and np.all(np.linalg.norm(np.diff(xy,axis=0),axis=1)>.1),'Tile sliver')
        selected[way] = (line,xy,incoming,small)
    require(set(selected)==set(SITES), f'Review these missing joins: {set(SITES)-set(selected)}')
    structures = footprints(atlas/'blocks.jsonl',
                             [r[0].buffer(1.6*SITES[k][4]+.03,cap_style='flat') for k,r in selected.items()])
    require(not structures,f'Ramp overlaps mapped building: {structures}')
    city = city_routes(official)
    national = national_routes(its)
    paint = paint_data(current_lines)
    survey = ''.join(f'{x} {y}\n' for _,xy,_,_ in selected.values() for x,y in xy)
    data = subprocess.check_output([str(terrain.resolve())],input=survey,text=True)
    levels = iter(map(float,data.splitlines()))
    added, links, bindings, records = [],[],[],[]
    for way,(line,xy,incoming,small) in selected.items():
        start,a,b,receiving,lanes,label = SITES[way]
        z = np.array([next(levels) for q in xy])
        discrepancy = float(max(abs(nodes['z'][[a,b]]-z[[0,-1]])))
        require(discrepancy<.08, f'{way}: end mismatch {discrepancy}')
        z[[0,-1]] = nodes['z'][[a,b]]
        distances = np.linalg.norm(np.diff(xy,axis=0),axis=1)
        grade = float(max(np.abs(np.diff(z)/distances)))
        require(grade<(.126 if way==910060853 else .10),f'{way}: steep or disconnected {grade}')
        raised = []
        for j in roads.query(line,predicate='intersects'):
            hit = line.intersection(roads.geometries[j])
            require(hit.geom_type=='Point',f'{way}: duplicate carriageway')
            d = line.project(hit)
            if min(d,line.length-d)<.06:
                continue
            other = arcs[j]
            require(other['flags']&2,f'{way}: unverified crossing of edge {j}')
            u = roads.geometries[j].project(hit,normalized=True)
            deck = np.interp(u,[0.,1.],nodes['z'][[other['a'],other['b']]])
            separation = float(deck-np.interp(d,np.r_[0.,distances.cumsum()],z))
            require(separation>5.5,f'{way}: insufficient bridge separation')
            raised.append(dict(edge=int(j),way=int(other['way']),vertical_m=round(separation,2)))
        k0 = len(nodes)+len(added)
        ids = [a,*range(k0,k0+len(xy)-2),b]
        added.extend(zip(xy[1:-1,0],xy[1:-1,1],z[1:-1]))
        width = round(3.2*lanes,1)
        tagged = raw[way][0].get('maxspeed','')
        cap = min(40,int(tagged)) if tagged.isdigit() else 30
        require(13<=cap<=40,'Check ramp speed')
        flags = 8 | (16 if tagged.isdigit() else 0)
        links.extend((x,y,width,cap/3.6,flags,lanes,way) for x,y in zip(ids,ids[1:]))
        for tile,i,_,_,bits,coords in small:
            x,y = map(int,tile.split('_'))
            bindings.append((x,y,i,bits,len(coords),lanes,way,*coords[0],*coords[-1]))
        stripes = paint_checks(line.coords,paint)
        records.append(dict(way=way,name=label,kind=raw[way][0]['highway'],first_osm_node=start,
                            anchors=[a,b],incoming=incoming,continuation=receiving,model_lanes=lanes,
                            model_width_m=width,cap_kmh=cap,length_m=round(line.length,2),
                            peak_grade=round(grade,5),seam_m=round(discrepancy,4),nodes=ids,xy=xy.round(4).tolist(),
                            levels_m=z.round(4).tolist(),tiles=[[t,i] for t,i,*_ in small],overpasses=raised,
                            t_data=nearby(line,city),its=nearby(line,national),aerial_zxy=aerial_ref(line),
                            line_samples=len(stripes),marked_samples=sum(bool(v) for v in stripes),
                            markings=sorted({id for row in stripes for kind,id,x in row})))
    require(next(levels,None) is None,'Terrain fixture output mismatch')
    edges = collections.defaultdict(list)
    net = bytearray(struct.pack('<5I',0x3158504c,len(nodes),len(arcs),len(added),len(links)))
    for v in added:
        net.extend(struct.pack('<fff',*v))
    for idx,row in enumerate(sorted(links),len(arcs)):
        net.extend(struct.pack('<iiffiiQ',*row))
        edges[row[-1]].append((row[0],idx))
    for row in records:
        index = dict(edges[row['way']])
        row['edges'] = [index[j] for j in row['nodes'][:-1]]
    tiles = bytearray(struct.pack('<2I',0x314a5250,len(bindings)))
    for item in sorted(bindings):
        tiles.extend(struct.pack('<6iQ4f',*item))
    inputs = [base/'graph.bin',osm/'ramp_nodes.json',osm/'portals.json',osm/'tags.json',osm/'ways.jsonl',
              atlas/'roads.jsonl',atlas/'blocks.jsonl',official/'TData-52.csv',official/'TData-63.csv',
              its,current_lines]
    doc = dict(schema=1,original=[len(nodes),len(arcs)],added=[len(added),len(links)],reviewed=len(source),
               joins=records,withheld=withheld,
               sources={f'{j}-{f.name}':digest(f) for j,f in enumerate(inputs)},
               note=('OSM nodes and directed centerlines from the city import. Heights use the runtime terrain. '
                     'The VWorld reference locates the reviewed area. Seoul T-Data, ITS and OA-15537 matches '
                     'report context including neighbouring streets. Lane counts, widths, merge grades and '
                     'speed caps are modeled. Missing observations are not evidence of an empty street.'),
               files={key:hashlib.sha256(b).hexdigest() for key,b in zip(FILES,[net,tiles])})
    validate(doc,net,tiles)
    dest.mkdir(parents=True,exist_ok=True)
    for f,b in zip(FILES,[net,tiles]):
        (dest/f).write_bytes(b)
    (dest/REPORT).write_text(json.dumps(doc,ensure_ascii=False,indent=1)+'\n')
    print('Ramp joins:',len(records),'added',doc['added'],'withheld',len(withheld))


if __name__=='__main__':
    arg = argparse.ArgumentParser(description=__doc__)
    for name in ('base','osm','atlas','official','its','terrain','current_lines','dest'):
        arg.add_argument(name,type=Path)
    build(**vars(arg.parse_args()))

