"""Reconcile covered driveways with the source polygons above them.

Use the same Seoul PBF, atlas and directed graph as the game. Plan shapes,
layers and road identity are surveyed inputs. Soffit levels, structure, lights
and deck gradients are estimates. Never derive vehicle access from a roof.
"""
from __future__ import annotations

import argparse
from collections import defaultdict
import csv
import hashlib
import json
import math
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
DATA=ROOT/'Reference/Pilot'
HEADER=ROOT/'Source/Seoul/Public/CanopySites.inl'
RECORD='Canopies.json'
UPPER=(356129685,356129687,356129690,356130053,356130054,715692653)
RAMP=UPPER[-1]
LOWER=715692652
# At street level the lower aisle is at -29.45 to -28.42 m in the game
# datum. The upper gradient is bounded by the 96.65 m mapped ramp.
DECK=-22.50
BASE_NODE=213628
FLOORS=(356129682,356129681)
ROOFS={1185568458:(2,0,154),1383689884:(6,-12,38),769017261:(6,-13,42)}
# Seoul GIS cadastral outline at the western portal, matched to a
# longitudinal shelter over the road on the VWorld aerial basemap.
EUN='g12168-9'
SITES={1185568458:('Jongno market', (238535896,),4.92),
       1383689884:('Dongbu expressway',(1208256717,),5.80),
       769017261:('Nuwon 2-gil',(1441898598,382009814),5.80),
       220313361:('Gimpo domestic terminal',(855898990,),5.36),
       837741618:('Hangang-daero 77-gil',(645881639,),4.94),
       356129682:('Seoul Express Bus Terminal',(LOWER,),None),
       EUN:('Eunpyeong tunnel west canopy',(37402343,),5.80)}
ADDITIONAL=(380059533,380059540,1065783062)
SELECTED=set(UPPER+FLOORS+ADDITIONAL+tuple(k for k in SITES if k!=EUN))
for _,ids,_ in SITES.values():
    SELECTED.update(ids)


def sha(p):
    with p.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()


def read(p):
    return json.loads(p.read_bytes())


def source(pbf,output):
    import osmium
    class Cover(osmium.SimpleHandler):
        def __init__(self):
            super().__init__()
            self.ways={}
        def way(self,w):
            if w.id not in SELECTED:
                return
            pts=[[round((r.lon-126.977)*111320*math.cos(math.radians(37.574)),3),
                  round((37.574-r.lat)*111320,3)] for r in w.nodes]
            keys=('bridge','layer','highway','service','roof:shape','tunnel','maxheight',
                  'man_made','building','name','bridge:structure','lanes','level','railway',
                  'parking','oneway','access','covered','motor_vehicle','amenity')
            self.ways[str(w.id)]=dict(tags={k:w.tags[k] for k in keys if k in w.tags},
                                      nodes=[r.ref for r in w.nodes],points=pts)
    inspect=Cover()
    inspect.apply_file(str(pbf),locations=True)
    missing=SELECTED-set(map(int,inspect.ways))
    if missing:
        raise ValueError(f'Incomplete source, missing {missing}')
    write(output,dict(osm=sha(pbf),ways=inspect.ways))


def write(p,doc):
    p.write_text(json.dumps(doc,ensure_ascii=False,sort_keys=True,separators=(',',':'))+'\n')

DECK_HEADER=HEADER.with_name('TerminalDeck.inl')


def terminal_parcels(blocks,source_data,upper):
    """The rooftop garage covers a lower bus shelter and two office wings.
    Cross-check the three municipal parcels against the two level-1 polygons.
    The roof level is a model. Preserve the GIS heights as source attributes.
    """
    import shapely as g
    ids = {257:('g24172-12',1),258:('g24169-11',0),259:('g24171-12',1)}
    shell = g.union_all([g.Polygon(source_data['ways'][str(k)]['points']) for k in FLOORS])
    if not shell.is_valid or not 7200.<shell.area<7400.:
        raise ValueError('Parking deck boundary changed')
    routes = g.union_all([g.LineString(m[3:5]) for m in upper['mesh']])
    parcels=[]
    for line in blocks.open('rb'):
        if not line.startswith(b'["2_7",'):
            continue
        tile,idx,key,h,kind,floors,_,name,use,outer,inner=json.loads(line)
        if idx not in ids:
            continue
        poly=g.Polygon(outer,inner)
        fraction=shell.intersection(poly).area/poly.area
        crossing=poly.intersection(routes).length
        if (ids[idx]!=(key,kind) or name!='서울고속버스터미날' or inner or len(outer)!=4 or
            fraction<.82 or crossing<35. or poly.area<750.):
            raise ValueError('Unverified terminal base')
        parcels.append(dict(tile=tile,block=idx,gis=key,name=name,kind=kind,usage=use,observed_floors=floors,
                            source_height_m=h,vertices=outer,model='office beneath parking' if kind else 'open bus platform canopy',
                            garage_fraction=round(fraction,5),upper_aisle_m=round(crossing,3)))
    if len(parcels)!=3:
        raise ValueError('Missing terminal parcels')
    return parcels


def validate_deck(record):
    mesh=record['mesh']
    heights={i:(x,y,z) for i,x,y,_,z in record['ties']}
    spans={(w,u,v) for _,u,v,_,w in record['links']}
    if (len(mesh)!=43 or len(heights)!=42 or len(spans)!=86 or
        len({(i,j) for i,j,*_ in mesh})!=43 or {row[2] for row in mesh}!=set(UPPER) or
        sum(r[2]==RAMP for r in mesh)!=10 or
        record['tile']!=sha(DATA.parents[1]/'Content/Metro/2_7.bin')):
        raise ValueError('Incomplete terminal deck')
    if ([(r['block'],r['gis'],r['kind']) for r in record['parcels']]!=
        [(257,'g24172-12',1),(258,'g24169-11',0),(259,'g24171-12',1)] or
        any(r['garage_fraction']<.82 or r['upper_aisle_m']<35. or len(r['vertices'])!=4
            for r in record['parcels'])):
        raise ValueError('Parking base not supported by the upper aisles')
    seen=set()
    for i,j,w,a,b,u,v in mesh:
        if (w,u,v) not in spans or (w,v,u) not in spans or u not in heights or v not in heights:
            raise ValueError('Unverified terminal span')
        left,right=heights[u],heights[v]
        if not (math.dist(a,left[:2])<.01 and math.dist(b,right[:2])<.01 and
                abs(left[2]-right[2])<.09*math.dist(a,b)):
            raise ValueError('Terminal road heights or endpoints changed')
        seen.update(((w,u,v),(w,v,u)))
    if seen!=spans:
        raise ValueError('Unmatched terminal ramp mesh')


def layout_text(record):
    lines=['// Generated from the metro atlas and mapped parking deck by pilot_canopies.py.',
           'inline constexpr double Plaza=%.6f;'%DECK,
           'inline constexpr Tie ties[]={']
    for i,x,y,z,now in record['ties']:
        lines.append(' {%d,{%.5f,%.5f},%.6f,%.6f},'%(i,x,y,z,now))
    lines.append('};\ninline constexpr Span spans[]={')
    for row in record['links']:
        lines.append(' {%d,%d,%d,%d,%dULL},'%tuple(row))
    lines.append('};\ninline constexpr Mesh meshes[]={')
    validate_deck(record)
    for i,j,key,a,b,u,v in record['mesh']:
        lines.append(' {%d,%d,%dULL,{%.5f,%.5f},{%.5f,%.5f},%d,%d},'%(i,j,key,*a,*b,u,v))
    lines.append('};\ninline constexpr Base bases[]={')
    for site in record['parcels']:
        corners=','.join('{%.3f,%.3f}'%tuple(p) for p in site['vertices'])
        lines.append(' {%d,%d,{%s}},'%(site['block'],site['kind'],corners))
    lines.append('};')
    return '\n'.join(lines)+'\n'


def deck(base,source_data,roads):
    import numpy as np
    import shapely as g
    from pilot_rules import graph
    n,e=graph(base)
    survey=source_data['ways']
    if not all(survey[str(i)]['tags'].get('layer')=='1' for i in UPPER+FLOORS):
        raise ValueError('Missing upper level identification')
    if (survey[str(RAMP)]['tags'].get('bridge')!='yes' or
        survey[str(LOWER)]['tags'].get('tunnel')!='building_passage' or
        survey[str(RAMP)]['nodes'][0]!=survey['1065783062']['nodes'][0]):
        raise ValueError('Entry or ground level passage mismatch')
    patch=np.isin(e['way'],UPPER)
    nodes=np.unique(np.r_[e['a'][patch],e['b'][patch]])
    # Only the foot of the ramp connects with the rest of the map.
    connected=(np.isin(e['a'],nodes)|np.isin(e['b'],nodes))&~patch
    ext=np.intersect1d(nodes,np.r_[e['a'][connected],e['b'][connected]])
    if (list(ext)!=[BASE_NODE] or set(map(int,e['way'][connected]))!={1065783062}
            or n['signal'][nodes].max()>=0 or len(nodes)!=42):
        raise ValueError(f'Unexpected external tie to the terminal deck ({len(nodes)}, {ext})')
    ramp=g.LineString(survey[str(RAMP)]['points'])
    origin=n[BASE_NODE]
    if g.Point(origin['p']).distance(g.Point(ramp.coords[0]))>.02:
        raise ValueError('Entry ramp moved')
    ramp_nodes=set(np.r_[e['a'][e['way']==RAMP],e['b'][e['way']==RAMP]])
    delta=(DECK-origin['z'])/ramp.length
    if not .06<delta<.09:
        raise ValueError('Excessive terminal ramp grade')
    ties=[]
    for k in nodes:
        p=g.Point(n[k]['p'])
        high=DECK
        if k==BASE_NODE:
            high=origin['z']
        elif k in ramp_nodes:
            if p.distance(ramp)>.015:
                raise ValueError('Ramp alignment mismatch')
            if p.distance(g.Point(ramp.coords[-1]))>.02:
                high=origin['z']+delta*ramp.project(p)
        ties.append([int(k),round(p.x,5),round(p.y,5),round(float(n[k]['z']),6),round(float(high),6)])
    links=[]
    for k in np.flatnonzero(patch):
        a,b,way,w,_,flags,lanes=e[k]
        if flags not in (0,2) or lanes!=1 or abs(w-3.84)>.005:
            raise ValueError('Unrecognized parking aisle')
        l=g.LineString(n['p'][[a,b]])
        mapped=g.LineString(survey[str(way)]['points'])
        if not mapped.buffer(.022).covers(l):
            raise ValueError('The upper road no longer follows the mapped line')
        links.append(list(map(int,(k,a,b,flags,way))))
    # A bridge is subdivided at import. The raw OSM line has only
    # two endpoints but the game uses ten shorter pieces on that slope.
    from pilot_links import tile_roads
    entries={}
    with roads.open('rb') as f:
        for line in f:
            if not line.startswith(b'["2_7",'):
                continue
            tile,i,way,width,lanes,speed,flags,kind,name,points=json.loads(line)
            if way not in UPPER:
                continue
            if (len(points)!=len(survey[str(way)]['points']) or
                np.max(np.abs(np.array(points)-survey[str(way)]['points']))>.012):
                raise ValueError('Terminal mesh index mismatch')
            entries[i]=(way,speed)
    mesh=[]
    for _,i,way,width,_,flags,lanes,pts in tile_roads({'2_7':entries}):
        if lanes!=1 or abs(width-3.84)>.001 or (way==RAMP and not flags&2):
            raise ValueError('Terminal aisle attributes changed')
        for j,(x,y) in enumerate(zip(pts,pts[1:]),1):
            a,b=x[:2],y[:2]
            pair=[(u,v) for _,u,v,old_flags,w in links if way==w and old_flags==(flags&2) and
                  math.dist(a,n[u]['p'])<.01 and math.dist(b,n[v]['p'])<.01]
            if len(pair)!=1:
                raise ValueError(f'Missing terminal ramp tie on rendered road {i} section {j}')
            mesh.append([i,j,way,list(a),list(b),*pair[0]])
    return dict(ties=ties,links=links,mesh=mesh,grade=round(float(delta),6),
                base_node=BASE_NODE,height_m=DECK,ramp_m=round(ramp.length,3),
                before=sha(base/'graph.bin'),roads=sha(roads),tile=sha(DATA.parents[1]/'Content/Metro/2_7.bin'))


def prepare(base,snapshot,atlas,cache):
    inputs=read(snapshot)
    if inputs['osm']!=read(DATA/'Rules.json')['osm_sha256']:
        raise ValueError('Wrong PBF')
    record=deck(base,inputs,atlas/'roads.jsonl')
    record['parcels']=terminal_parcels(atlas/'blocks.jsonl',inputs,record)
    record['basis']='OSM layer 1 garage and ramp, Seoul terminal GIS parcels, VWorld aerial reference z19 x447110-447113 y203143-203145. Vertical fit is modeled.'
    layout_text(record)
    write(cache/'Terminal.json',record)
    DECK_HEADER.write_text(layout_text(record))


def surfaces(cache,inputs,atlas):
    """Clip the original polygons on a longitudinal grid. Share each slice's
    elevation at both edges, so the underside never splits across a seam.
    Check all roads below the outline, also the ones on another bridge."""
    import numpy as np
    import shapely as g
    from pilot_levels import Profiles,land
    from pilot_rules import graph

    profiles=Profiles(cache)
    n,e=graph(cache)
    src=inputs['ways']
    q=profiles.x
    curves=g.linestrings(np.stack((q,q+profiles.v),axis=1))
    tree=g.STRtree(curves)
    # The render pass only sees the tile currently being streamed. Check
    # prospective support columns against every street in the atlas here,
    # including the edge of a wide carriageway in a neighbouring tile.
    column_radius=float(e['width'].max())*.5+1.07
    records=[]
    atlas_found={}
    with (atlas/'blocks.jsonl').open('rb') as f:
        keys={('w%d-0'%i).encode():i for i in ROOFS}
        keys[EUN.encode()]=EUN
        for row in f:
            tag=row.split(b',',3)[2].strip(b'"')
            if tag not in keys:continue
            tile,k,_,h,kind,_,_,_,_,ring,holes=json.loads(row)
            i=keys[tag]
            xy=tuple(map(int,tile.split('_')))
            if i==EUN:
                if (*xy,k)!=(-7,-2,684) or kind!=0 or holes or len(ring)!=6 or abs(h-3.2)>.01:
                    raise ValueError('Different GIS footprint at the Eunpyeong portal')
                src[i]=dict(points=ring,tags={},basis='GIS outline and VWorld aerial inspection',
                            review_tiles=['19/446957/202994','19/446957/202993'])
                atlas_found[i]=dict(key=[*xy,k],previous_height_m=h)
                continue
            original=g.Polygon(src[str(i)]['points'])
            if (*xy,k)!=ROOFS[i] or kind!=5 or original.hausdorff_distance(g.Polygon(ring,holes))>.025:
                raise ValueError('Changed shelter polygon')
            atlas_found[i]=dict(key=[*xy,k],previous_height_m=h)
    if set(atlas_found)!=set(ROOFS)|{EUN}:
        raise ValueError('Missing original shelter')
    for idx,(way,(name,roads,rise)) in enumerate(SITES.items()):
        floor=way in FLOORS
        shapes=FLOORS if floor else (way,)
        poly=g.union_all([g.Polygon(src[str(k)]['points']) for k in shapes])
        if not poly.is_valid:
            raise ValueError('Invalid mapped boundary')
        # Derive the canopy axis from the actual polygon, independent of
        # the travel direction. Stable sign also fixes the truss positions.
        vertices=np.array(poly.minimum_rotated_rectangle.exterior.coords)
        axes=np.diff(vertices,axis=0)[:2]
        major=axes[np.argmax(np.linalg.norm(axes,axis=1))]
        u=major/np.linalg.norm(major)
        if u[np.argmax(abs(u))]<0:u=-u
        v=np.array([-u[1],u[0]])
        centre=g.get_coordinates(poly.centroid)[0]
        outline=g.get_coordinates(poly)-centre
        lo,hi=(outline@u).min()-.014,(outline@u).max()+.014
        radius=np.max(np.abs(outline@v))+1.
        axis=np.linspace(lo,hi,1+math.ceil((hi-lo)/(6.4 if idx in (0,2,4) else 8.)))
        span=axis[1]-axis[0]
        joins=tree.query(poly,predicate='dwithin',distance=13.)
        relevant=joins[~np.isin(e['way'][joins],UPPER)]
        touched=relevant[g.intersects(curves[relevant],poly)]
        points=[]
        ids=[]
        for k in sorted(relevant):
            length=curves[k].length
            d=np.linspace(0.,1.,max(3,int(math.ceil(length/1.25))+1))
            pts=q[k]+profiles.v[k]*d[:,None]
            focus=g.dwithin(poly,g.points(pts),e[k]['width']*.5+.34)
            if np.any(focus):
                ids.extend([k]*int(focus.sum()))
                points.extend(pts[focus])
        if not ids:raise ValueError(f'No carriageway samples near {name}')
        ids=np.array(ids,dtype=int)
        xy=np.array(points)
        mapped=np.isin(e['way'][ids],roads)
        # Include all of the upper road section if the renderer smooths
        # its landing between two samples at a tile edge.
        terrain=land(xy)
        deck,t=profiles.predict(ids,xy,terrain)
        raw=profiles.z[ids]+t*profiles.h[ids]
        high=np.where((e['flags'][ids]&2)!=0,np.maximum(deck,raw),deck)
        station=(xy-centre)@u
        if floor:
            z=np.full(len(axis),DECK-1.255)
        else:
            z=np.zeros(len(axis))
            for j,x in enumerate(axis):
                local=abs(station-x)<=span+1.
                if not local.any():
                    local=abs(station-x)<np.min(abs(station-x))+.001
                z[j]=max(high[local].max(),float(land(np.array([centre+x*u]))[0]))+rise
            # Raise the lower side of a steep change. Never reduce clearance.
            z=np.max(z[None,:]-.068*np.abs(axis[:,None]-axis[None,:]),axis=1)
        clearance=np.interp(station,axis,z)-high-.137-.32
        inside=g.covers(poly,g.points(xy))
        if not inside.any():raise ValueError(f'No interior road samples at {name}')
        if not (inside&mapped).any() or clearance[inside].min()<4.02:
            raise ValueError(f'Unable to guarantee modeled clearance at {name}: {clearance[inside].min()}')
        def vertex(pt):
            return [round(float(x),4) for x in (*pt,np.interp((pt-centre)@u,axis,z))]
        triangles=[]
        bars=[]
        def bar(kind,p1,p2):
            if np.linalg.norm(np.array(p2)-p1)>.056:
                bars.append([kind,vertex(p1),vertex(p2)])
        def cut(a,b):
            return g.LineString([centre+u*a+v*b,centre+u*a-v*b])
        # Roof slab, ribs and suspended luminaires. Rail and parking slabs
        # have a deeper edge. Keep openings and holes from the source.
        area=0.
        for j,(start,end) in enumerate(zip(axis,axis[1:])):
            A,B=centre+u*start,centre+u*end
            outline=g.Polygon([A+v*radius,B+v*radius,B-v*radius,A-v*radius])
            parts=poly.intersection(outline)
            for shell in g.get_parts(parts):
                if shell.area<.00001:continue
                for tri in g.get_parts(g.constrained_delaunay_triangles(shell)):
                    p=np.array(tri.exterior.coords[:3])
                    if tri.area<.000001:continue
                    area+=tri.area
                    triangles.append([vertex(pt) for pt in p])
            if j:
                for rib in g.get_parts(cut(start,radius).intersection(poly)):
                    if rib.length<.2:continue
                    a,b=map(np.array,[rib.coords[0],rib.coords[-1]])
                    bar(1,a,b)
                    if rib.length>3.4 and j%2:
                        along=(b-a)/rib.length
                        for f in ([.25,.75] if rib.length>13 else [.5]):
                            mid=a+(b-a)*f
                            bar(2,mid-along*.76,mid+along*.76)
        if abs(area-poly.area)>.015:
            raise ValueError('Lost roof area')
        for shell in g.get_parts(poly):
            for ring in [shell.exterior,*shell.interiors]:
                for a,b in zip(np.array(ring.coords),np.array(ring.coords)[1:]):
                    if np.linalg.norm(b-a)<.03:continue
                    # Split the fascia where the height changes so its lower
                    # edge follows the triangulated slab exactly.
                    delta=(b-a)@u
                    positions=[] if abs(delta)<.00001 else (axis-(a-centre)@u)/delta
                    steps=[0.,*sorted(t for t in positions if .00001<t<.99999),1.]
                    for x,y in zip(steps,steps[1:]):
                        bar(0,a+(b-a)*x,a+(b-a)*y)
                # Keep columns off every traffic lane, including extra links,
                # lower roads and the upper deck. UE rechecks the footpaths.
                if way==1185568458:continue
                steps=max(3,round(ring.length/(17. if idx==1 else 13.)))
                for j in range(steps):
                    pt=ring.interpolate((j+.5)/steps,normalized=True)
                    around=tree.query(pt,predicate='dwithin',distance=column_radius)
                    separation=g.distance(curves[around],pt)-e['width'][around]*.5
                    if len(separation) and separation.min()<1.06:continue
                    anchor=vertex(np.array(pt.coords[0]))
                    bars.append([3,anchor,anchor])
        if way==EUN and not 780.<poly.area<1020.:
            raise ValueError('Canopy footprint moved')
        if way==837741618:
            for line_id in ADDITIONAL[:2]:
                rail=g.LineString(src[str(line_id)]['points']).intersection(poly)
                if rail.length<28.:raise ValueError('Missing upper railway')
                for side in (-.7175,.7175):
                    line=g.offset_curve(rail,side).intersection(poly)
                    for part in g.get_parts(line):
                        if part.length<.1:continue
                        for a,b in zip(np.array(part.coords),np.array(part.coords)[1:]):
                            bar(4,a,b)
        crossings=[]
        for road in roads:
            line=g.LineString(src[str(road)]['points'])
            m=round(line.intersection(poly).length,3)
            if m<(73 if way==EUN else 12):raise ValueError('Mapped road misses canopy')
            crossings.append(dict(osm=road,overlap_m=m))
        records.append(dict(name=name,footprints=list(shapes),replacement=atlas_found.get(way),
            area_m2=round(poly.area,3),roads=crossings,intersecting_edges=sorted(map(int,touched)),
            sample_count=int(inside.sum()),min_modeled_m=round(float(clearance[inside].min()),3),
            min_on_target_m=round(float(clearance[inside&mapped].min()),3),
            bands=len(axis)-1,triangles=triangles,bars=bars))
    return records

YARD={'g14667-7':1828,'g12597-7':1833,'g13432-6':1834}


def rail_yard(cache,atlas):
    """Fit the three existing GIS solids to the top of the rail deck
    rather than letting their ground floors hang into the lower road."""
    import numpy as np
    import shapely as g
    from pilot_rules import graph
    from pilot_levels import land
    n,e=graph(cache)
    # Walk the forward chain from the exact portal to the opposite one.
    from pilot_shared_passages import SECTIONS
    way=801008454
    first,last=SECTIONS[way][1]
    step=defaultdict(list)
    for link in e[e['way']==way]:
        step[int(link['a'])].append(int(link['b']))
    path=[first]
    while path[-1]!=last:
        dest=[i for i in step[path[-1]] if i not in path]
        if len(dest)!=1:raise ValueError('Broken Seokgwan chain')
        path.extend(dest)
    a=n[path]
    line=g.LineString(a['p'])
    dist=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(a['p'],axis=0),axis=1))]
    output=[]
    for row in (atlas/'blocks.jsonl').open('rb'):
        if not row.startswith(b'["8_-4",'):continue
        key=row.split(b',',3)[2].decode().strip('"')
        if key not in YARD:continue
        tile,i,_,h,kind,_,_,_,_,ring,holes=json.loads(row)
        shape=g.Polygon(ring,holes)
        if kind or holes or abs(h-3.2)>.01 or YARD[key]!=i or not line.crosses(shape):
            raise ValueError('Changed solid over Seokgwan')
        span=shape.intersection(line.buffer(3.84,cap_style='flat'))
        pts=g.get_coordinates(g.segmentize(span,.25))
        at=g.line_locate_point(line,g.points(pts))
        # 4.42 m to the soffit plus the 75 cm rail slab and the asphalt
        # datum. Leave space for a 19 cm girder and rounding at the crest.
        rail=np.interp(at,dist,a['z'])+.137+4.42+.75
        floor=math.ceil((float(max(rail))+.225)*100)/100
        datum=float(land(np.array([np.mean(np.reshape(shape.bounds,(2,2)),axis=0)]))[0])
        if not 0.<floor-datum<3.5:raise ValueError('Rail deck support mismatch')
        output.append(dict(tile=tile,block=i,gis=key,bounds=list(shape.bounds),
                           vertices=len(ring),road=way,base_m=floor,dem_m=round(datum,3),
                           samples=len(at),rail_top_max_m=round(float(max(rail)),4)))
    if sorted(r['gis']for r in output)!=sorted(YARD):
        raise ValueError('Missing overpass support')
    return output

def mesh_text(records,yard):
    """Split rendering by the existing 1 km tiles. Each panel belongs to
    its own tile even where a 1.3 km long noise barrier crosses the border."""
    result=['// Generated by pilot_canopies.py from the mapped boundaries and checked road levels.',
            'struct Corner{double x,y,z;};',
            'struct Panel{int site;Corner a,b,c;};',
            'struct Rib{int site,kind;Corner a,b;};',
            'struct Zone{int x,y,first,count,bar,n;};']
    result.extend(['struct RailPad{int block,n;double x0,y0,x1,y1,base;};','inline constexpr RailPad overpass[]={'])
    for r in yard:
        result.append(' {%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f},'%(r['block'],r['vertices'],*r['bounds'],r['base_m']))
    result.append('};')
    def key(points):
        return tuple(math.floor(sum(p[j] for p in points)/len(points)/1000.) for j in (0,1))
    def row(points):
        return ','.join('{%.4f,%.4f,%.4f}'%tuple(pt) for pt in points)
    tiles=defaultdict(lambda:[[],[]])
    for idx,record in enumerate(records):
        for p in record['triangles']:
            tiles[key(p)][0].append(' {%d,%s},'%(idx,row(p)))
        for k,*p in record['bars']:
            tiles[key(p)][1].append(' {%d,%d,%s},'%(idx,k,row(p)))
    triangles=[]
    ribs=[]
    zones=[]
    for (x,y),(t,r) in sorted(tiles.items()):
        zones.append(' {%d,%d,%d,%d,%d,%d},'%(x,y,len(triangles),len(t),len(ribs),len(r)))
        triangles.extend(t)
        ribs.extend(r)
    for label,rows in [('Panel panels',triangles),('Rib ribs',ribs),('Zone zones',zones)]:
        result.append('inline constexpr '+label+'[]={')
        result.extend(rows)
        result.append('};')
    return '\n'.join(result)+'\n'


def catalogue(data,sites):
    """Produce a per-link ledger. Do not extend a partial overlap to the
    full length of a path, or turn a covered=yes tag into a made-up roof."""
    tagged=set(read(data/'CoveredAccess.json')['other_covered_ways_on_drives'])
    shadows=defaultdict(list)
    for i,r in enumerate(sites):
        for k in r['intersecting_edges']:
            shadows[k].append(i)
    station=defaultdict(list)
    for shell in read(data/'Spans.json')['structures']:
        for k in shell['links']:
            station[k].append(int(shell['way']))
    rows=[]
    with (data/'Evidence.csv').open(encoding='utf-8-sig') as f:
        for r in csv.DictReader(f):
            k=int(r['edge'])
            way=int(r['osm_way'])
            if k not in shadows and k not in station and way not in tagged:
                continue
            how=('polygon' if k in shadows else 'raised_shell' if k in station else 'tag_only')
            rows.append(dict(edge=k,way=way,road=r['road'],uses=int(r['uses']),tagged=way in tagged,
                             basis=how,structures=shadows[k],raised=sorted(station[k])))
    return sorted(rows,key=lambda r:r['edge'])


def proof(data=DATA,folder=HEADER.parent):
    doc=read(data/RECORD)
    rules=read(data/'Rules.json')
    pages=doc['sites']
    if (doc['osm']!=rules['osm_sha256'] or doc['graph']!=rules['graph_sha256'] or
        doc['blocks']!=read(data/'StreetAlignment.json')['blocks_sha256'] or
        doc['evidence']!=sha(data/'Evidence.csv') or doc['spans']!=sha(data/'Spans.json') or
        sorted(r['gis'] for r in doc['yard'])!=sorted(YARD) or
        any(r['base_m']-r['rail_top_max_m']<.22 or r['samples']<3 or
            YARD[r['gis']]!=r['block'] or r['road']!=801008454 for r in doc['yard']) or
        mesh_text(pages,doc['yard'])!=(folder/HEADER.name).read_text() or
        layout_text(doc['upper'])!=(folder/DECK_HEADER.name).read_text() or
        doc['edges']!=catalogue(data,pages)):
        raise ValueError('Canopy, parking-deck or route evidence changed')
    public={row['edge'] for row in doc['edges']}
    if ([s['footprints'][0] for s in pages]!=list(SITES) or len(pages)!=len(SITES) or
        any(not s['triangles'] or s['min_modeled_m']<4.02 or s['sample_count']<2 for s in pages) or
        len(doc['upper']['links'])!=86 or any(k in public for k,*_ in doc['upper']['links'])):
        raise ValueError('Canopy levels or parking paths are inconsistent')
    return doc


def build(cache,snapshot,atlas):
    import numpy as np
    from pilot_rules import graph
    inputs=read(snapshot)
    upper=read(cache/'Terminal.json')
    n,e=graph(cache)
    for k,x,y,z,now in upper['ties']:
        if (abs(n[k]['z']-now)>.0001 or np.linalg.norm(n[k]['p']-[x,y])>.0001):
            raise ValueError('Use the final graph with the parking deck applied')
    for k,a,b,flags,way in upper['links']:
        if tuple(e[k][key] for key in ('a','b','flags','way'))!=(a,b,flags|2,way):
            raise ValueError('Parking deck moved')
    if sha(atlas/'roads.jsonl')!=upper['roads']:
        raise ValueError('Changed source roads')
    with (DATA/'Evidence.csv').open(encoding='utf-8-sig') as f:
        if set(row[0] for row in upper['links']).intersection(int(r['edge']) for r in csv.DictReader(f)):
            raise ValueError('Public route uses upper parking')
    sites=surfaces(cache,inputs,atlas)
    tagged=read(DATA/'CoveredAccess.json')['other_covered_ways_on_drives']
    doc=dict(osm=inputs['osm'],graph=sha(cache/'graph.bin'),blocks=sha(atlas/'blocks.jsonl'),
             evidence=sha(DATA/'Evidence.csv'),spans=sha(DATA/'Spans.json'),source=inputs['ways'],
             upper=upper,sites=sites,yard=rail_yard(cache,atlas),edges=catalogue(DATA,sites),tagged=tagged,
             method='OpenStreetMap and GIS outlines, including the west canopy of Eunpyeong tunnel. OSM layers and access. The slab follows a conservative envelope '
                    'of sampled in-game pavement heights. Each reported minimum includes allowances of '
                    '0.137 m for the road and 0.32 m for suspended fittings.',
             limits='An intersecting edge may be partly open. A tag alone does not locate a roof. '
                    'Clearance, roof sections, support spacing, ramp grade and lighting are modeled. '
                    'Map height limits are separate. Not suitable for navigation.')
    write(DATA/RECORD,doc)
    HEADER.write_text(mesh_text(doc['sites'],doc['yard']))
    proof()
    print(len(sites),'structures,',sum(len(s['triangles']) for s in sites),'roof triangles,',
          sum(s['sample_count'] for s in sites),'pavement samples,',len(doc['edges']),'route edges,',
          len(tagged),'tagged road ways,',sum(r['basis']=='tag_only' for r in doc['edges']),'tag-only edges')


def inspect(archive,origin=None,edge=None,start=0,limit=12):
    archive.verify()
    data=DATA
    doc=proof(data)
    selected={r['edge']:r for r in doc['edges'] if edge is None or r['edge']==edge}
    if origin is None:
        seq=[(None,k) for k in selected]
    else:
        row=archive.places.starts[origin]
        k=int(row['edge'])
        seq=[]
        if int(row['links']):
            archive.evidence(k)
        for index in range(int(row['links'])):
            if k not in archive.roads:
                raise ValueError('Missing route edge')
            if k in selected:
                seq.append((index,k))
            k=archive.roads[k][0]
    out=[]
    for pos,k in seq[start:start+limit]:
        base=selected[k]
        item=dict(base,route_index=pos)
        item['structures']=[]
        for idx in base['structures']:
            site=doc['sites'][idx]
            rec={k:site[k] for k in ('name','footprints','min_modeled_m','sample_count')}
            rec['mapped_maxheight']=doc['source'].get(str(base['way']),{}).get('tags',{}).get('maxheight')
            item['structures'].append(rec)
        out.append(item)
    return dict(total=len(seq),start=start,records=out,tagged_ways=len(doc['tagged']),
                method=doc['method'],limits=doc['limits'])


def main():
    p=argparse.ArgumentParser(description=__doc__)
    modes=p.add_subparsers(dest='mode',required=True)
    scan=modes.add_parser('source')
    scan.add_argument('pbf',type=Path)
    scan.add_argument('snapshot',type=Path)
    for command in ('prepare','build'):
        task=modes.add_parser(command)
        task.add_argument('cache',type=Path)
        task.add_argument('snapshot',type=Path)
        task.add_argument('atlas',type=Path)
        if command=='prepare':
            task.add_argument('base',type=Path,help='Directory containing the pre-deck graph.bin')
    modes.add_parser('verify')
    args=p.parse_args()
    if args.mode=='source':source(args.pbf,args.snapshot)
    elif args.mode=='prepare':prepare(args.base,args.snapshot,args.atlas,args.cache)
    elif args.mode=='build':build(args.cache,args.snapshot,args.atlas)
    else:proof()


if __name__=='__main__':
    main()

