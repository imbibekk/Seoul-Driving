"""Check compiled actor coordinates against the source geometry and all obstacles.

Supply the prepared cache as the first argument. Additional arguments can be
Unreal -MedianReview logs. No live API connection or credential is used.
"""
from collections import Counter
import csv
import json
from pathlib import Path
import re
import sys

import numpy as np
import shapely as g

from field_base import root, regions, sha, district
from footway_source import (OUTPUT, TILES, CITY, SHARED, SIDEWALK, OSM_PATH, TAG, CROSS, OSM_CROSS, PLATFORM)
from footway_roads import right, size
from footway_space import WalkSpace
from footway_check import original

sys.path.insert(0,str(root/'Tests'))
from footways import record, routes, stripe_data


def check_islands(space, lines, annotated):
    """List independent support near both ends of each retained island path.

    Exclude *all* ways making up the finished route before considering a match.
    A nearby path is map support, not a guarantee that a curb ramp exists.
    """
    geoms=[]
    records=[]
    sources={SIDEWALK:'OSM sidewalk',OSM_PATH:'OSM footway',OSM_CROSS:'OSM crossing',
             PLATFORM:'OSM platform',CITY:'Seoul walking link',CROSS:'Seoul crossing link'}
    for features,meta,types in ((space.osm,space.o,(SIDEWALK,OSM_PATH,PLATFORM,OSM_CROSS)),
                                (space.city,space.c,(CITY,CROSS))):
        for j in np.flatnonzero(np.isin(meta['source'],types)):
            geoms.append(features[j])
            records.append((sources[meta['source'][j]],str(meta['ids'][j])))
    for j,poly in enumerate(space.stripe):
        geoms.append(poly)
        records.append(('Seoul crossing polygon',str(space.auth['ids'][j])))
    for way,role,coords in json.loads((space.cache/'areas.json').read_bytes()):
        if role not in (1,2) or len(coords)<4:
            continue
        poly=g.Polygon(coords)
        if poly.is_valid and poly.area>2.:
            geoms.append(poly)
            records.append(('OSM pedestrian area' if role==1 else 'OSM platform area',str(way)))
    conn=g.STRtree(geoms)
    support=[]
    missing=[]
    for item in annotated:
        key=item['route']
        exclude=set(map(str,item['osm']))
        for k,label in ((0,'start'),(-1,'end')):
            tip=g.get_point(lines[key],k)
            references=set()
            for j in conn.query(tip,predicate='dwithin',distance=1.352):
                source,identifier=records[j]
                if source.startswith('OSM') and identifier in exclude:
                    continue
                references.add((round(float(g.distance(tip,geoms[j])),4),source,identifier))
            if not references:
                missing.append((key,label))
            for distance,source,identifier in sorted(references):
                support.append([key,item['district'],' '.join(map(str,item['osm'])),label,
                                round(tip.x,4),round(tip.y,4),source,identifier,distance])
    assert not missing,missing
    with (OUTPUT/'IslandConnections.csv').open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['route','district','osm_way_ids','end','east_m','south_m','support_type','support_id','gap_m'])
        out.writerows(support)
    return dict(endpoints=len(annotated)*2,records=len(support),missing=len(missing),
                sha256=sha(OUTPUT/'IslandConnections.csv'))


def compare_dividers(space, lines, seg, radius, owner, mapped, history):
    """Revisit every sampled section of every flagged walk against packed routes.

    One old walk can hit several overlapping transects. Count each path once.
    Include the full lateral movement bound even if its centre misses the ring.
    A crosswalk between curbs is a separate type of movement.
    """
    ids=np.array([int(r['legacy_id']) for r in history])
    before=original()[ids]
    cells=space.pairs.geometries
    old,cell=space.pairs.query(before,predicate='intersects')
    overlap=g.intersection(before[old],cells[cell])
    use=g.length(overlap)>.5
    old,cell,overlap=old[use],cell[use],overlap[use]
    assert np.array_equal(np.unique(old),np.arange(len(ids)))
    xy=np.array([[float(row['east_m']),float(row['south_m'])] for row in history])
    delta=g.distance(g.centroid(overlap),g.points(xy[old]))
    order=np.lexsort((cell,delta,old))
    first=order[np.unique(old[order],return_index=True)[1]]
    assert (delta[first]<.0072).all()
    unique,index=np.unique(cell,return_inverse=True)
    hit=g.STRtree(cells[unique])
    which,region=hit.query(seg,predicate='dwithin',distance=radius+.001)
    distance=g.distance(seg[which],hit.geometries[region])
    touches=distance<=radius[which]+1.e-5
    inside=owner[which[touches]]
    assert set(inside).issubset(mapped),np.unique(inside[~np.isin(inside,list(mapped))])[:25]
    results=[set() for _ in unique]
    for zone,i in zip(region[touches],inside):
        results[zone].add(int(i))
    affected=[set() for _ in before]
    for i,zone in zip(old,index):
        affected[i].update(results[zone])
    selected=[results[zone] for zone in index[first]]
    # Deterministic by route number if two paths meet at the nearest point.
    nearby=g.STRtree(lines)
    (loc,walk),dist=nearby.query_nearest(g.points(xy),return_distance=True)
    order=np.lexsort((walk,dist,loc))
    nearest=order[np.unique(loc[order],return_index=True)[1]]
    assert len(nearest)==len(history)
    counts=np.bincount(old,minlength=len(history))
    records=[]
    for i,idx in enumerate(nearest):
        assert selected[i]<=affected[i]
        records.append((int(ids[i]),int(counts[i]),int(walk[idx]),round(float(dist[idx]),2),
                        ' '.join(map(str,sorted(selected[i]))),' '.join(map(str,sorted(affected[i])))))
    with (OUTPUT/'DividerChecks.csv').open('w',encoding='utf8',newline='') as out:
        writer=csv.writer(out,lineterminator='\n')
        writer.writerow(['legacy_id','tested_sections','nearest_current_route','point_to_route_m',
                         'mapped_at_marker','mapped_in_any_section'])
        writer.writerows(records)
    return dict(reviewed=len(history),unique_sections=len(unique),all_sections_clear=sum(not x for x in affected),
                mapped_in_any_section=sum(bool(x) for x in affected),mapped_at_marker=sum(bool(x) for x in selected),
                mapped_routes=sorted(set.union(*affected)),unchecked=0,sha256=sha(OUTPUT/'DividerChecks.csv'))


def inspect_paths(space):
    entries=record('Network')
    packed=np.empty((entries['vertices'],3))
    kind=np.empty(entries['routes'],int)
    begin=np.zeros(entries['routes']+1,int)
    primary=np.zeros(entries['routes'],np.int64)
    for i,role,link,circular,raw in routes():
        n=len(raw)//12
        begin[i+1]=begin[i]+n
        packed[begin[i]:begin[i+1]]=np.frombuffer(raw,'<f4').reshape(-1,3)
        primary[i]=link
        kind[i]=role
    assert begin[-1]==len(packed)
    owners=np.repeat(np.arange(len(kind)),np.diff(begin))
    xy=packed[:,:2]
    lines=g.linestrings(xy,indices=owners)
    assert g.is_simple(lines).all()
    edge=np.flatnonzero(np.diff(owners)==0)
    seg=g.linestrings(np.stack((xy[edge],xy[edge+1]),1))
    owner=owners[edge]
    radius=np.minimum(packed[edge,2],packed[edge+1,2])
    assert np.all((radius>=0)&(radius<.881))
    # Recompute distances on float32 coordinates loaded by the game. For a
    # segment the actor's entire lateral freedom is the smaller knot radius.
    result=dict(segments=len(edge),routes=len(lines),sha256=sha(TILES/'Routes.bin'))
    thresholds={'road':.31,'safety':.30,'tree':.44,'parked':.32,'building':.36,'barrier':.30,'access':.64}
    gaps={}
    for tree,_,key in space.physical():
        (i,j),d=tree.query_nearest(seg,all_matches=False,return_distance=True,max_distance=2.)
        remaining=d-radius[i]
        bad=remaining<thresholds[key]-.002
        print(key,'min after sidestep',round(float(remaining.min()),4),'failed',int(bad.sum()),flush=True)
        assert not bad.any(),(key,owner[i[bad]][:10])
        gaps[key]=round(float(remaining.min()),4)
    result['min_clearance_after_sidestep_m']=gaps
    (a,b),d=space.pairs.query_nearest(seg,max_distance=1.,all_matches=False,return_distance=True)
    on=np.unique(owner[a[d<.001]])
    assert np.isin(kind[on],[SIDEWALK,OSM_PATH]).all()
    unverified=~np.isin(owner[a],on)
    assert np.all((d-radius[a])[unverified]>-.002)
    mapped=set(on)
    annotated=[]
    registry={}
    for typ in (CITY,SHARED,SIDEWALK,OSM_PATH,TAG):
        info=space.c if typ in (CITY,SHARED) else space.o
        registry[typ]=set(space.tags) if typ==TAG else set(info['ids'][info['source']==typ])
    district_totals=Counter()
    with (OUTPUT/'Routes.csv').open(encoding='utf8') as f:
        for i,row in enumerate(csv.DictReader(f)):
            refs=[int(v) for v in row['link_or_way_ids'].split()]
            assert refs[0]==primary[i] and all(v in registry[kind[i]] for v in refs)
            assert int(row['enters_mapped_island'])==int(i in mapped)
            district_totals[row['district']]+=1
            if i in mapped:
                annotated.append(dict(route=i,district=row['district'],osm=refs))
    assert len(district_totals)==25 and len(mapped)==entries['registered_island_routes']
    result.update(median_links=annotated,unverified_median_entries=0)
    result['endpoints']=check_islands(space,lines,annotated)
    # Historical candidate totals come from the archived old walk graph.
    legacy=Counter();withheld=Counter();paints=Counter();registered=Counter()
    with (OUTPUT/'MedianReview.csv').open(encoding='utf8') as f:
        history=list(csv.DictReader(f))
        for row in history:
            legacy[row['district']]+=1
    result['old_dividers']=compare_dividers(space,lines,seg,radius,owner,mapped,history)
    print('Old divider sections revisited',result['old_dividers'],flush=True)
    for file in ('Paint.csv','CrossingFits.csv','ExtraCrossings.csv'):
        with (OUTPUT/file).open(encoding='utf8') as f:
            rows=list(csv.DictReader(f))
        gu=district(np.array([[float(v.get('x',v.get('east'))),float(v.get('y',v.get('south')))] for v in rows]))
        for i,v in zip(gu,rows):
            key='edge' if i<0 else regions[i]['name']
            counts=registered if file=='ExtraCrossings.csv' else withheld if v.get('source')=='unresolved' else paints
            counts[key]+=1
    with (OUTPUT/'Districts.csv').open('w',encoding='utf8') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['id','district','old_candidates','active_paths','km','mapped_crossing_marks','withheld_projections','added_crossing_pairs'])
        for i,r in enumerate(regions):
            key=r['name']
            assert district_totals[key]==entries['count'][i]
            out.writerow([i+1,key,legacy[key],district_totals[key],round(entries['metres'][i]/1000,2),paints[key],withheld[key],registered[key]])
    result.update(candidates_in_districts=sum(legacy.values())-legacy['edge'],candidates_edge=legacy['edge'])
    print('Authorized median spans',len(mapped),'eligible source references verified',flush=True)
    return result,lines


def inspect_banks(space):
    rows=np.array([r for i,valid,r in stripe_data() if valid],dtype='f8')
    p=rows[:,:2];u=rows[:,2:4];v=right(u);d=rows[:,5:6]
    approaches=[];walks=[]
    for side in (-1,1):
        end=p+v*d*side
        finish=rows[:,6+int(side>0),None]
        approaches.append(g.linestrings(np.stack([end+np.minimum(-.72,finish)*u,end+np.maximum(.72,finish)*u],1)))
        walks.append(g.linestrings(np.stack([p+.72*side*u-v*d,p+.72*side*u+v*d],1)))
    approaches=np.concatenate(approaches)
    walks=np.concatenate(walks)
    for tree,limit in [(space.street,.31),(space.pairs,.25),(space.zones,.32),(space.blocks,.39),(space.trunks,.41),
                       (space.cars,.38),(space.barriers,.38),(space.denied,.04),(space.negative,.59)]:
        assert not len(tree.query(approaches,predicate='dwithin',distance=limit)[0])
    for tree in (space.trunks,space.blocks,space.cars,space.barriers,space.zones,space.negative):
        assert not len(tree.query(walks,predicate='dwithin',distance=.41)[0])
    print('Waiting approaches',len(approaches),'actual traversals checked',len(walks),flush=True)
    return dict(approaches=len(approaches),traversals=len(walks),blocked=0,sha256=sha(TILES/'Banks.bin'))


def gameplay(space,lines,path):
    text=path.read_text(errors='replace')
    assert 'PAVEMENT_ERR' not in text and 'CITY_DATA_ERROR' not in text
    assert 'CROWD_NET {routes} {vertices}'.format(**record('Network')) in text
    assert 'FOOTWAY_CROSSINGS {active} active, {additions} registered additions'.format(**record('Banks')) in text
    sites=re.findall(r'MEDIAN_SITE (\d+) (\d+) ',text)
    assert [int(row[0]) for row in sites]==list(range(25))
    game=record('GameplaySites')
    for gu,code in sites:
        assert any(int(code)==r['legacy'] for r in game[int(gu)]['cases'])
    raw=re.findall(r'MEDIAN_AT (\d+) (\d+) (\d+) ([-.\d]+) ([-.\d]+) ([.\d]+)',text)
    area,tick,owner,x,y,s=np.array(raw,float).T
    assert set(area)==set(range(25))
    assert set(tick)==set(range(20,201,20))
    assert ((owner>=0)&(owner<len(lines))).all()
    points=g.points(np.column_stack([x,y]))
    interpolated=g.line_interpolate_point(lines[owner.astype(int)],s)
    offset=g.distance(interpolated,points)
    assert offset.max()<.883
    _,clearance=space.street.query_nearest(points,all_matches=False,return_distance=True)
    assert len(clearance)==len(raw) and clearance.min()>.25
    n,samples,distance=re.search(r'MEDIAN_END (\d+) (\d+) ([.\d]+)',text).groups()
    assert int(n)==25 and int(samples)>20000
    with (OUTPUT/'Movement.csv').open('w',encoding='utf8',newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['district_id','legacy_id','tick','route','east_m','south_m','along_path_m','offset_m'])
        for (gu,t,k,a,b,s0),step in zip(raw,offset):
            w.writerow([int(gu)+1,sites[int(gu)][1],t,k,a,b,s0,round(float(step),5)])
    proof=dict(districts=25,samples=int(samples),distance_m=float(distance),position_log_points=len(raw),
               independently_matched=len(clearance),route_ids=len(np.unique(owner)),traffic_intrusions=0,
               min_traffic_clearance_m=round(float(clearance.min()),4),max_offset_m=round(float(offset.max()),4),
               movement_sha256=sha(OUTPUT/'Movement.csv'))
    print('Gameplay',proof)
    return proof


if __name__=='__main__':
    cache=Path(sys.argv[1])
    world=WalkSpace(cache)
    network,lines=inspect_paths(world)
    data=dict(routes=network,crossing=inspect_banks(world))
    if len(sys.argv)>2:
        data['gameplay']=gameplay(world,lines,Path(sys.argv[2]))
    (OUTPUT/'Checks.json').write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n')
