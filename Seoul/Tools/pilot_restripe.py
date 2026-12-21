"""Bind corroborated lane count corrections to both road meshes and driving links.

Match complete tiled road fragments or audited junction intervals; verify all directed graph endpoints,
OSM identities, direction and lane attributes before changing anything.
"""
from collections import Counter, defaultdict
import argparse
import csv
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g

from connection_build import packed_roads
from pilot_rules import graph, digest, METRO, OUTPUT
from pilot_results import rows, save


def segment(way,a,b):
    return int(way),np.array([*a,*b],dtype='<f4').tobytes()


def scan(cache,atlas):
    report=json.loads((cache/'lanes.json').read_bytes())
    for label,sha in report['inputs'].items():
        if digest(cache/label)!=sha:
            raise ValueError('Wrong input for lane matches')
    data={int(k):v for k,v in report['by_edge'].items()}
    nodes,edges=graph(cache)
    tags={int(k):v for k,v in json.loads((cache/'matched.json').read_bytes()).items()}
    p=nodes['p']
    lens=np.linalg.norm(p[edges['a']]-p[edges['b']],axis=1)
    ids={i for i,v in data.items() if v['status']=='review'}
    # Several one-way ramps inherited multiple travel lanes in the
    # original importer. Many have no name for ITS matching. Use an
    # explicit single travel lane and a matching one-way OSM identity.
    ramps={way for way,t in tags.items() if t.get('lanes')=='1' and t.get('oneway')=='yes' and
           t['highway'].endswith('_link') and not t.get('lanes:backward') and not t.get('lanes:both_ways')}
    ids.update(np.flatnonzero(np.isin(edges['way'],list(ramps))&(edges['lanes']>1)).tolist())
    wants={int(edges[i]['way']) for i in ids}
    by_segment=defaultdict(list)
    for k in np.flatnonzero(np.isin(edges['way'],list(wants))).tolist():
        r=edges[k]
        by_segment[segment(r['way'],p[r['a']],p[r['b']])].append(k)
    replacements={(v['tile'],v['index']):v['new'] for v in
                  json.loads((OUTPUT.parent/'Survey/Roads.json').read_bytes())}
    memory={}
    groups=[]
    for record in atlas.open():
        tile,index,way,width,lanes,limit,flags,kind,name,points=json.loads(record)
        if way not in wants or flags&1:
            continue
        if tile not in memory:
            memory[tile]=packed_roads(tile)
        coords=memory[tile][index]
        single=bool(flags&8)
        if (tile,index) in replacements:
            width,lanes,limit=replacements[tile,index]
        mapped=[]
        missing=0
        for a,b in zip(coords,coords[1:]):
            if np.linalg.norm(a-b)<.08:
                continue
            keys=[segment(way,a,b)]
            if not single:
                keys.append(segment(way,b,a))
            for key in keys:
                links=by_segment[key]
                missing+=int(len(links)!=1)
                mapped+=links
        if not ids.intersection(mapped):
            continue
        groups.append((tile,index,way,width,lanes,flags,kind,name,coords,mapped,missing))
    return edges,lens,tags,data,groups


def review(cache,atlas):
    arcs,lens,tags,data,groups=scan(cache,atlas)
    results=[]
    for tile,index,way,width,n,flags,kind,name,p,links,missing in groups:
        total=float(lens[links].sum())
        tag=tags[way]
        goal=int(tag['lanes'])
        one=bool(flags&8)
        matched=[k for k in links if data.get(k,{}).get('status')=='review']
        conflicts=[k for k in links if data.get(k,{}).get('status')=='conflict']
        agreement=[k for k in links if data.get(k,{}).get('status')=='agreed']
        hits=float(lens[matched].sum()/total)
        disagree=float(lens[conflicts+agreement].sum()/total)
        incompatible=[k for k in links if k>=683589 or arcs[k]['flags']&(32|64|128) or
              bool(arcs[k]['flags']&8)!=one or abs(arcs[k]['width']-width)>.02 or arcs[k]['lanes']!=n]
        gap=max((data[k]['gap'] for k in matched),default=0.)
        certainty=min((data[k]['checked'] for k in matched),default=0)
        refs=sorted({v for k in links for v in data.get(k,{}).get('links','').split()})
        ids=sorted({v for k in matched for v in data[k]['road_types'].split()})
        results.append(dict(tile=tile,index=index,way=way,road=name,kind=kind,flags=flags,
            old=int(n),target=goal,width_m=round(width,2),km=round(total/(1000 if one else 2000),4),
            support=round(hits,4),contradicted=round(disagree,4),gap_m=gap,probes=certainty,
            national=refs,types=ids,missing=missing,incompatible=incompatible,edges=links,
            axis=p.round(4).tolist()))
    return results

def archive(source,cache):
    """Cache the original municipal polylines. No snapping to the current lane count."""
    from field_streets import observedLines,project
    expected=json.loads((OUTPUT.parent/'Field/Streets.json').read_bytes())['sources']
    workbook,shapes=source/'OA-15537-11.xlsx',source/'OA-15537-9.zip'
    for p in (workbook,shapes):
        if digest(p)!=expected[p.name]:
            raise ValueError('Unexpected line archive '+p.name)
    _,pieces=observedLines(workbook,shapes)
    pieces=[r for r in pieces if r[0] not in (4,)]
    classes,types,ids,points=zip(*pieces)
    coords=project(np.vstack(points))
    owners=np.repeat(np.arange(len(pieces)),[len(p) for p in points])
    lines=g.linestrings(coords,indices=owners)
    wkb=g.to_wkb(lines,hex=True)
    with (cache/'paint.jsonl').open('w') as f:
        for kind,style,i,geom in zip(classes,types,ids,wkb):
            f.write(json.dumps([kind,style,i,geom])+'\n')
    print('Seoul markings',len(lines))



class Lines:
    def __init__(self,path):
        data=[json.loads(s) for s in path.open()]
        c,paint,ids,wkb=zip(*data)
        self.codes=np.array(c)
        self.ids=np.array(ids)
        self.lines=g.from_wkb(wkb)
        self.tree=g.STRtree(self.lines)

    def across(self,p,d,reach):
        lateral=np.stack([-d[:,1],d[:,0]],axis=1)
        span=g.linestrings(np.stack([p-reach*lateral,p+reach*lateral],axis=1))
        i,j=self.tree.query(span,predicate='intersects')
        active=self.lines[j]
        pairs,local=g.get_coordinates(g.intersection(span[i],active),return_index=True)
        i,j=i[local],j[local]
        x=(lateral[i]*(pairs-p[i])).sum(axis=1)
        active=self.lines[j]
        at=g.line_locate_point(active,g.points(pairs))
        du=g.get_coordinates(g.line_interpolate_point(active,np.minimum(g.length(active),at+2.)))-g.get_coordinates(
             g.line_interpolate_point(active,np.maximum(0.,at-2.)))
        ok=np.abs((d[i]*du).sum(axis=1))/np.maximum(.01,np.linalg.norm(du,axis=1))>.96
        found=[[] for q in p]
        for k,l,y in zip(i[ok],j[ok],x[ok]):
            found[k].append((round(float(y),2),int(self.codes[l]),int(self.ids[l])))
        return [sorted(row) for row in found]


def transects(p,count,paint):
    axis=g.LineString(p)
    at=axis.length*(.5+np.arange(count))/count
    xy=g.get_coordinates(g.line_interpolate_point(axis,at))
    uv=g.get_coordinates(g.line_interpolate_point(axis,np.minimum(axis.length,at+.6)))-g.get_coordinates(
            g.line_interpolate_point(axis,np.maximum(0.,at-.6)))
    d=uv/np.maximum(.01,np.linalg.norm(uv,axis=1))[:,None]
    return paint.across(xy,d,24.)


def choose(r):
    if r['incompatible'] or r['missing']:
        return None,'mismatched or already regraded'
    old,goal=r['old'],r['target']
    if not 1<=goal<=10 or old==goal:
        return None,'lane count'
    if not r['flags']&8 and (goal<2 or goal%2):
        return None,'unequal directions'
    width=r['width_m']
    # Do not manufacture a match by increasing the road width.
    # Only one pre-identified, independently reviewed gap can expand.
    if r['way']==525738552 and r['tile']=='-8_2' and r['index']==35:
        # Olympic-daero. Same continuous OSM way and same width on both
        # adjacent tiles. The central ITS link reports one lane against
        # four on either side. The archived line survey has multiple
        # parallel lane dividers across the omitted part of the highway.
        stations=sum(len({i for x,k,i in row if abs(x)<6.3 and k in (6,8)})>=2 for row in r['slices'])
        if (r['target']!=4 or old!=1 or abs(width-3.2)>.02 or stations<9 or
                not {'1180004201','1180137201','1180137301'}.issubset(r['national'])):
            raise ValueError('Recheck Olympic evidence')
        return 12.8,'Olympic continuity'
    if goal>old and width/goal<2.78:
        return None,'no width proof'
    if r['support']>.82 and r['contradicted']==0. and r['probes']>=4 and r['km']>=.015:
        why='OSM and ITS'
    elif r['support']>.48 and r['contradicted']==0. and r['way']==219882860 and goal==2 and old==4:
        # Two directions of Nambusunhwan-ro at the corrected north tile.
        why='OSM and ITS continuation'
    elif r['way']==183521095 and r['tile'] in ('6_-4','7_-5') and r['contradicted']==0. and goal==2:
        why='OSM and ITS continuation'
    elif (goal==1 and r['flags']&8 and r['kind'].endswith('_link') and not r['contradicted']
          and old>1 and r['km']>.002):
        # Skip ramps with a parallel interior line from the independent
        # painted inventory. Crossing arrows and transverse stop lines
        # are not evidence for, or against, a second lane.
        if len([v for v in r['slices'] if any(abs(x)<1.25 and k in (5,6,8,17) for x,k,i in v)])>=4:
            return None,'check municipal divider'
        why='explicit OSM single-lane ramp'
    else:
        return None,'incomplete or conflicting length'
    if 2.78<=width/goal<=3.81:
        return width,why
    if goal==1:
        return (3.65 if r['flags']&2 else 3.40),why
    return min(width,3.2*goal+float(not r['flags']&8 and goal>=4)),why


def tie_check(r,edges,nodes,buildings):
    from connection_build import land
    # This extra width must continue the same roadway on BOTH tile
    # boundaries. Exclude other levels only with clear physical separation.
    x=nodes['p']
    links=g.linestrings(x[np.stack([edges['a'],edges['b']],axis=1)])
    same=(edges['way']==r['way'])&(edges['lanes']==4)&(np.abs(edges['width']-12.8)<.03)
    row=r['edges']
    start=edges[row[0]]['a']
    end=edges[row[-1]]['b']
    if not (np.any(same&(edges['b']==start)) and np.any(same&(edges['a']==end))):
        raise ValueError('Check adjacent way widths')
    axis=g.LineString(r['axis'])
    near=g.STRtree(links).query(axis,predicate='dwithin',distance=26.)
    checked=[]
    for k in near:
        a=edges[k]
        if k in row or edges[k]['way']==r['way']:
            continue
        gap=axis.distance(links[k])
        if gap>=6.65+a['width']*.5:
            continue
        if a['flags']&2:
            target=axis.interpolate(axis.project(links[k].centroid))
            h=min(nodes['z'][a['a']],nodes['z'][a['b']])
            if h-float(land(np.array(target.coords[0])))>6.5:
                continue
        # A second section of the same merging ramp meets the start
        # of its final taper with disjoint road edges.
        merge=(edges['a']==a['b'])&(edges['way']==a['way'])
        if (a['flags']&8 and gap>=6.4+a['width']*.5 and
            np.isin(edges['b'][merge],edges[row]['a']).any()):
            checked.append(int(k))
            continue
        if not (a['flags']&8 and (a['a'] in edges[row]['b'] or a['b'] in edges[row]['a'])):
            raise ValueError(f'Check parallel carriageway {k}, separation {gap:.1f} m')
        checked.append(int(k))
    area=json.loads((buildings/(r['tile']+'.json')).read_bytes())
    nearest=min(axis.distance(g.Polygon(b['ring'])) for b in area['buildings'])
    if nearest<8.4:
        raise ValueError('Unsafe widening near building')
    return dict(joined=checked,closest_building_m=round(nearest,2),tile_sha=digest(buildings/(r['tile']+'.json')))


# At these four junctions ITS changes its lane count partway along
# a single imported fragment. Retain the unresolved portion at its old width.
INTERVALS={
 (183272540,'5_-3',7):(1,8,1,3.4,522178,522227,'월곡로8길 junction'),
 (913006754,'2_1',311):(1,3,6,20.2,419977,419982,'동호로 continuation of six-lane way 913006753 to signal 5381'),
 (520027583,'6_-7',24):(4,8,4,13.8,569079,569283,'초안산로7길 junction to end of way'),
 (175357581,'7_1',3):(1,4,4,13.6,607839,607913,'천호대로 from four-lane way 1151103586 to signal 3282'),
}


def subsection(r,by_edge):
    key=(r['way'],r['tile'],r['index'])
    if key not in INTERVALS:
        return None
    first,last,lanes,width,a,b,name=INTERVALS[key]
    directions=1 if r['flags']&8 else 2
    arcs=r['edges'][(first-1)*directions:last*directions]
    pts=r['axis'][first-1:last+1]
    if (r['incompatible'] or r['missing'] or r['target']!=lanes or
        len(r['edges'])!=directions*(len(r['axis'])-1) or len(arcs)!=(last-first+1)*directions or
        arcs[0]!=a or arcs[-directions]!=b or width>r['width_m']):
        raise ValueError(f'Changed span at {key}')
    refs=[by_edge[str(k)] for k in arcs]
    if any(v['status']!='review' or v['osm']!=lanes or v['national']!=lanes or
           v['ambiguous'] or v['checked']<4 for v in refs):
        raise ValueError(f'Unverified change of lane count at {key}')
    r.update(first=first,last=last,axis=pts,edges=arcs,transition=name,
             km=round(float(np.linalg.norm(np.diff(pts,axis=0),axis=1).sum()/1000.),4),
             support=1.,contradicted=0.,gap_m=max(v['gap'] for v in refs),
             probes=min(v['checked'] for v in refs),
             national=sorted({k for v in refs for k in v['links'].split()}),
             types=sorted({k for v in refs for k in v['road_types'].split()}))
    return width


def apply(cache,atlas,survey,buildings,dest):
    base=cache/'graph.bin'
    nodes,edges=graph(cache)
    params=review(cache,atlas)
    paint=Lines(survey/'paint.jsonl')
    by_edge=json.loads((cache/"lanes.json").read_bytes())["by_edge"]
    selected=[]
    excluded=[]
    seen=set()
    for row in params:
        row['slices']=transects(row['axis'],15,paint)
        new,why=choose(row)
        if not new:
            partial=subsection(row,by_edge)
            if partial:
                excluded.append(dict(way=row['way'],tile=row['tile'],index=row['index'],reason=why,
                                     except_segments=[row['first'],row['last']]))
                new,why=partial,'OSM and ITS junction interval'
                row['slices']=transects(row['axis'],15,paint)
        samples=row.pop('slices')
        points=row.pop('axis')
        if not new:
            excluded.append(dict(way=row['way'],tile=row['tile'],index=row['index'],reason=why))
            continue
        if new>row['width_m']:
            row['tie']=tie_check(dict(row,axis=points),edges,nodes,buildings)
        assert not seen.intersection(row['edges'])
        seen.update(row['edges'])
        row.update(estimated_width_m=round(new,3),basis=why,municipal=[
             [[x,k,i] for x,k,i in s if abs(x)<=max(new,row['width_m'])*.5+.1 and k in (1,5,6,7,8,17)]
             for s in samples])
        selected.append(row)
    buf=bytearray(struct.pack('<4I',0x324e4c50,len(edges),len(selected),len(seen)))
    for r in selected:
        x,y=map(int,r['tile'].split('_'))
        buf.extend(struct.pack('<iiiiiQiiiffi',x,y,r['index'],r.get('first',0),r.get('last',0),r['way'],r['old'],r['target'],
               int(bool(r['flags']&8)),r['width_m'],r['estimated_width_m'],len(r['edges'])))
        for k in r['edges']:
            v=edges[k]
            buf.extend(struct.pack('<iii',k,v['a'],v['b']))
    dest.mkdir(exist_ok=True,parents=True)
    data=(dest/'PilotLanes.bin') if dest!=OUTPUT else METRO/'PilotLanes.bin'
    data.write_bytes(buf)
    info=dict(source='OpenStreetMap geometry and explicit lane tags. Directed Ministry of Land, Infrastructure and Transport node/link records. Seoul OA-15537 line archive.',
              note='Model widths. The Olympic-daero link 1180137301 records one lane. The two surrounding ITS links and continuous OSM way have four. Historic parallel paint is supplemental evidence only.',
              description='Whole fragments or junction intervals matched to all directed edges. Segment numbers start at 1. Do not alter junctions, heights, restrictions, signal phases or speed limits.',
              before=digest(base),after_sha=digest(data),atlas=digest(atlas),paint=digest(survey/'paint.jsonl'),
              proof=digest(cache/'lanes.json'),selected=selected,withheld=excluded,
              sections=len(selected),links=len(seen),bases=dict(Counter(r['basis'] for r in selected)))
    (dest/'Restriping.json').write_text(json.dumps(info,ensure_ascii=False,separators=(',',':'))+'\n')
    print(info['bases'],'edges',len(seen))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','atlas','survey','buildings'):
        p.add_argument(name,type=Path)
    p.add_argument('--archive',type=Path)
    p.add_argument('--out',type=Path,default=OUTPUT)
    a=p.parse_args()
    if a.archive:
        archive(a.archive,a.survey)
    apply(a.cache,a.atlas,a.survey,a.buildings,a.out)
