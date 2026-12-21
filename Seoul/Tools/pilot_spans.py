"""Restore openings under mapped elevated structures crossing a motor road.

Join only by original building way id and keep the existing roof triangulation.
A layer tag alone never indicates an actual clearance. No inferred access, new
connections or new traffic directions are created by this visual overlay.
"""
from collections import defaultdict
import argparse
import csv
import json
import hashlib
from pathlib import Path

import numpy as np
import shapely as g

from connection_build import land
from pilot_records import load,sha
from pilot_rules import graph,METRO,OUTPUT
from pilot_span_records import encode,lower_surface,HALLS,STATION_SOURCE,STATION_SHA


def hall_evidence(register):
    if sha(register)!=STATION_SHA:
        raise ValueError('Recheck station associations when replacing OA-11572 (2025-03-10)')
    with register.open(encoding='cp949',newline='') as src:
        records={int(row['연번']):row for row in csv.DictReader(src) if row['연번'].isdigit()}
    entries={}
    for way,(serial,line,name,length) in HALLS.items():
        row=records[serial]
        if (int(row['호선']),row['역명'],float(row['길이']),row['층수'])!=(line,name,length,'3F'):
            raise ValueError('Station register mismatch at '+name)
        entries[way]=dict(serial=serial,line=line,name=name,length_m=length,
                          floors=row['층수'],sha256=STATION_SHA,source=STATION_SOURCE)
    return entries


def crosscheck(hall,area,data):
    points=[(node,name) for node,name,point in data['stations']
            if name==hall['name'] and area.contains(g.Point(point))]
    if len(points)!=1:
        raise ValueError('Expected one named station node inside '+hall['name'])
    tracks=[]
    for way,layer,bridge,path in data['rail']:
        length=area.intersection(g.LineString(path)).length
        if (hall.get('origin')=='rail-1201' and bridge=='yes' and layer==1 and length>area.minimum_rotated_rectangle.length*.31
            or 'length_m'in hall and .85*hall['length_m']<=length<=1.2*hall['length_m']):
            tracks.append(dict(way=way,layer=layer,bridge=bridge,inside_m=round(length,2)))
    if hall.get('origin')=='rail-1201':
        if len(tracks)!=4:raise ValueError('Expected four grade-separated tracks through Jungnang')
        hall=dict(hall,length_m=round(sum(s['inside_m']for s in tracks)/len(tracks),2),
                  length_basis='Mean length of four OSM rail sections inside the mapped building')
    return dict(hall,node=points[0][0],node_name=points[0][1],tracks=tracks)


def assess_grade(area,centre,cross,index,widths,station):
    # A hillside beside the road can extend higher than the driving surface.
    # Sample the full carriageways plus a one metre margin and also check
    # pedestrian headroom on the remainder of the hillside.
    zone=g.union_all([index.geometries[k].buffer(float(widths[k])*.5+1) for k in cross])
    road=area.intersection(zone)
    def highest(polygon):
        x,y,u,v=polygon.bounds
        xx,yy=np.meshgrid(np.arange(x,u,.75),np.arange(y,v,.75))
        pts=np.stack((xx,yy),axis=-1)[g.intersects_xy(polygon,xx,yy)]
        boundary=g.get_coordinates(g.segmentize(polygon.boundary,.5))
        return round(float(max(land(q) for q in np.vstack((pts,boundary)))-land(centre)),4)
    station.update(road_high_m=highest(road),terrain_high_m=highest(area))


def build(cache,source,blocks,register):
    data=load(source)
    halls=hall_evidence(register)
    rules=load(OUTPUT/'Rules.json')
    tracks=OUTPUT.parent/'Metro/Rail.json'
    if (rules['osm_sha256']!=data['osm_sha256'] or rules['graph_sha256']!=sha(cache/'graph.bin') or
            load(OUTPUT/'StreetAlignment.json')['blocks_sha256']!=sha(blocks)):
        raise ValueError('Use the same sources as the assembled game')
    roofs={f'{x}_{y}-{k}':h for x,y,k,h in load(tracks)['roof_adjustments']}
    nodes,edges=graph(cache)
    selected=np.flatnonzero(((edges['flags']&(2|32|64|128))==0)|(edges['way']==468219628))
    pts=nodes['p']
    e=edges[selected]
    index=g.STRtree(g.linestrings(np.stack([pts[e['a']],pts[e['b']]],axis=1)))
    spans=[]
    refs=data['ways']
    for row in blocks.open('rb'):
        if b'"w' not in row[:36]:
            continue
        tile,i,tag,h,kind,floors,known,name,typ,shell,holes=json.loads(row)
        key=tag[1:].partition('-')[0]
        if not tag.startswith('w') or key not in refs or kind or holes:
            continue
        tags=refs[key]
        if tags.get('building')!=typ:
            continue
        area=g.Polygon(shell)
        if not area.is_valid or not area.area>20.:
            continue
        cross=index.query(area,predicate='intersects')
        if int(key)!=330258695:
            cross=cross[e['way'][cross]!=468219628]
        if not len(cross):
            continue
        bounds=list(area.bounds)
        cap=min(h,roofs.get(tile+'-'+str(i),h))
        centre=(np.array(bounds[:2])+bounds[2:])*.5
        record=halls.get(int(key))
        if int(key)==330258695:
            with (OUTPUT/'Origins.csv').open(encoding='utf-8-sig') as f:
                origin=next((r for r in csv.DictReader(f) if r['id']=='rail-1201'),None)
            if origin is None:raise ValueError('Missing rail-1201 city station record for Jungnang')
            if (origin['name']!='중랑' or origin['line']!='중앙선' or
                    not area.contains(g.Point(float(origin['x']),float(origin['y']))) or
                    not any(int(e[k]['way'])==468219628 for k in cross)):
                raise ValueError('Missing Seoul station point or lower road at Jungnang')
            record=dict(origin=origin['id'],line_name=origin['line'],name=origin['name'],
                        through_way=468219628)
        station=crosscheck(record,area,data) if record else None
        if (typ=='train_station' and not station and
                not tags.get('min_height') and not tags.get('building:min_level')):
            continue
        if station:
            assess_grade(area,centre,cross,index,e['width'],station)
        floor,method=lower_surface(tags,h,station)
        # About one metre between samples on both the perimeter and each
        # crossed centreline. Reject a structure too close to the terrain.
        points=list(g.get_coordinates(g.segmentize(area.boundary,1.)))
        for j in cross:
            points.extend(g.get_coordinates(g.segmentize(area.intersection(index.geometries[j]),1.)))
        clearance=land(centre)+floor-max(land(q)for q in points)
        if station:
            clearance=floor-station['road_high_m']
        if clearance<4.2 or cap-floor<1.65:
            print('Insufficient room',tile,i,clearance,cap-floor)
            continue
        spans.append(dict(tile=tile,block=int(i),way=int(key),tags=tags,
             vertices=len(shell),bounds=bounds,outline=shell,height_m=h,roof_m=cap,floor_m=round(floor,4),
             clearance_m=round(clearance,3),method=method,
             links=sorted(map(int,selected[cross]))))
        if station:
            spans[-1]['platform' if int(key)==330258695 else 'station']=station
    if not spans:
        raise ValueError('Missing elevated structures')
    spans.sort(key=lambda r:(r['tile'],r['block']))
    if {s['way'] for s in spans if 'station' in s}!=set(HALLS):
        raise ValueError('Incomplete station observations')
    blob=encode(spans)
    result=dict(source=data['osm_sha256'],graph=rules['graph_sha256'],blocks=sha(blocks),rail=sha(tracks),
                sha256=hashlib.sha256(blob).hexdigest(),count=len(spans),
                links=len({x for r in spans for x in r['links']}),structures=spans,
                note='A road crosses an elevated building in plan. Heights without a minimum height tag '
                     'are modelled from floors or the bridge deck. Grade-adjusted halls report the minimum over the road with a one metre margin. Clearances are game estimates. '
                     'Vehicle routing still checks original access, turns, traffic islands and piers.')
    (OUTPUT/'Spans.json').write_text(json.dumps(result,indent=1,ensure_ascii=False)+'\n')
    (METRO/'PilotSpans.bin').write_bytes(blob)
    print('Spanning buildings',len(spans),'ground links',result['links'])


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for arg in ('cache','source','blocks'):
        cli.add_argument(arg,type=Path)
    cli.add_argument('--register',required=True,type=Path,help='Seoul Metro OA-11572, 10 March 2025 CSV')
    build(**vars(cli.parse_args()))

