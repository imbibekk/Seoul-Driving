"""Repair ambiguous nearest-road projections, including divided roads and side streets.

A point, especially the mid-point of a wide crossing or a pin for a side
street, is not a license to paint half an arterial. Prefer a matched A004_A
polygon, then a measured crossing link. Withhold unsupported projections.
Existing verified actors and playable job triggers keep priority.
"""
from collections import Counter
from pathlib import Path
import csv
import json
import sys

import shapely as g
import numpy as np
from field_base import ref, district, regions
from footway_roads import size, dot, unit, right
from footway_space import WalkSpace
from footway_source import CROSS, OSM_CROSS, OUTPUT
from footway_crossings import rects
from footway_register import identify


def painted_segments(r,segment,pins,samples):
    """Mirror MetroDriver's tile-local paint search, including its width and length cutoffs.

    A nearby alley may be skipped at render time. Using the closest road of
    any width here would then miss a false projection over a larger avenue.
    For equal distances the game uses the first segment in the tile.
    """
    markers=g.points(samples)
    tile=np.array([row[0] for row in pins])
    i,j=segment.query(markers,predicate='dwithin',distance=14.)
    valid=(r.tile[r.ids[j]]==tile[i]) & (r.half[r.ids[j]]>=2.) & (r.length[j]>.08)
    i,j=i[valid],j[valid]
    d=g.distance(markers[i],segment.geometries[j])
    order=np.lexsort((j,d,i))
    one=order[np.r_[True,np.diff(i[order])!=0]]
    one=one[d[one]<14.]
    return i[one],j[one],d[one]


def build(cache,atlas):
    space=WalkSpace(cache)
    r=space.roads
    segment=r.segment_tree()
    polygons=space.stripe
    centres,axes,lengths,widths,fill=rects(polygons)
    registered={k:i for i,k in enumerate(space.auth['ids'])}
    pins=json.loads((cache/'pins.json').read_bytes())
    matches=identify(cache,pins)
    known={i:matches[t,f] for i,(t,f,*_) in enumerate(pins)}
    paired=json.loads((atlas/'xref.json').read_bytes())
    assert set(paired)<=set(v[0] for v in known.values())
    prior=json.loads((ref/'Atlas/Crosswalks.json').read_bytes())
    old={(t,i):[s,p] for t,i,d,k,w,b,s,p,*_ in prior['positions']}
    # Keep a directly matched single-leg outline and all higher precision replacements.
    fixed={(v[0],v[1]) for v in prior['rows']}
    active=json.loads((cache/'zebras.json').read_bytes())
    fixed.update((v[0],v[1]) for v in active)
    pins_matched={v[2] for v in active}
    banks=np.load(cache/'banks.npz')
    # A mission trigger or an explicitly linked pedestrian signal has a
    # persistent site index. Keep its registered phase anchor in the game.
    # Ordinary crowd pairs can be revalidated on a newer measured footprint.
    signals=json.loads((ref/'Field/Walking.json').read_bytes())['records']
    linked=np.zeros(len(banks['old']),bool)
    linked[[s[0] for s in signals]]=True
    sites=banks['old'][(banks['valid']&linked)|banks['mission']]
    operating=g.STRtree(g.points(sites[:,:2]))
    z=np.load(cache/'pairs.npz')
    pairL,pairR=z['left'],z['right']
    # Do the check against the same surface lane to which a fallback zebra
    # would be snapped. A side street may be closer than the main road.
    samples=np.array([old.get((t,i),[None,[x,y]])[1] for t,i,x,y,_ in pins])
    pidx,sidx,distance=painted_segments(r,segment,pins,samples)
    road=r.ids[sidx]
    nearest=segment.nearest(g.points(samples[pidx]))
    displaced=(road!=r.ids[nearest]) & ((r.half[r.ids[nearest]]<2.) |
              (np.abs(dot(r.axis[sidx],r.axis[nearest]))<.85) | (r.tile[r.ids[nearest]]!=r.tile[road]))
    distant=distance>r.half[road]+1.8
    stub=r.a[sidx]+r.axis[sidx]*np.clip(dot(samples[pidx]-r.a[sidx],r.axis[sidx]),0.,r.length[sidx])[:,None]
    i,pair=space.pairs.query(g.points(stub),predicate='dwithin',distance=r.half[r.ids[sidx]]+1.3)
    keep=(pairL[pair]==r.ids[sidx[i]])|(pairR[pair]==r.ids[sidx[i]])
    divided=np.isin(np.arange(len(road)),i[keep])
    registered_shapes=np.array([known[k][0] in registered or known[k][2]=='conflict' for k in pidx])
    candidates=np.flatnonzero(divided|displaced|distant|registered_shapes)
    sources=[]
    for role,items,info,kind in [('Seoul',space.city,space.c,CROSS),('OSM',space.osm,space.o,OSM_CROSS)]:
        take=info['source']==kind
        lines=items[take]
        p=g.get_coordinates(g.get_point(lines,0));q=g.get_coordinates(g.get_point(lines,-1))
        sources.append((role,g.STRtree(lines),info['ids'][take],(p+q)*.5,unit(q-p),size(q-p)))
    actions=[];used=set();checks=[];unchanged=0
    reasons=Counter()
    def classify(p,u,l,w,source,id_):
        if not (3.5<=l<=69. and 1.8<=w<=12.):return
        trace=g.LineString([p-u*l*.5,p+u*l*.5])
        ids=segment.query(trace,predicate='intersects')
        across=ids[np.abs(r.axis[ids]@u)<.37]
        if not len(across):return
        v=right(r.axis[across])
        s=dot(r.a[across]-p,v)/(v@u)
        half=r.half[r.ids[across]]/abs(v@u)
        low,high=(s-half).min(),(s+half).max()
        if low>1.5 or high< -1.5 or high-low<3.5:return
        both=np.any((r.axis[across]@r.axis[across].T)<-.8)
        if source=='A004_A':
            # This register is a measured shape, including split crossings.
            # Intersect with the road surface rather than extending a short
            # leg over its island or painting into a building.
            x,y=max(-l*.5,low),min(l*.5,high)
            if y-x<.66*l or max(low+l*.5,l*.5-high)>max(4.,l*.23):return
            if both and y-x<.73*(high-low):return
        else:
            # Network links include the landings. Trim to the *outside*
            # painted road edges. Do not lengthen a measured link.
            x,y=max(-l*.5,low),min(l*.5,high)
            if x-low>1.8 or high-y>1.8 or l-(y-x)>max(9.,l*.45):return
        q=p+u*((x+y)*.5)
        if (y-x)<3.45:return
        link=g.LineString([p+u*x,p+u*y])
        if any(len(t.query(link,predicate='dwithin',distance=.36))
               for t in [space.blocks,space.barriers,space.zones,space.trunks,space.cars]):return
        if not both and source!='A004_A':
            # If a leg ends on the inside edge of the same arterial, require
            # an explicitly mapped pedestrian area or platform at that end.
            tips=g.points([p+u*(x-.55),p+u*(y+.55)])
            cross_idx=space.pairs.query(tips,predicate='intersects')[0]
            if len(cross_idx) and not all(len(space.area.query(tips[h],predicate='dwithin',distance=1.)) for h in cross_idx):
                return
        if len(operating.query(link,predicate='dwithin',distance=w*.5+1.)):return
        return [source,str(id_),*q.tolist(),*u.tolist(),float(y-x),float(w),int(both)]
    for ii in candidates:
        j=pidx[ii];t,f,x,y,signal=pins[j]
        if (t,f) in fixed:continue
        base=stub[ii]
        if abs(base[0])<58. and -270<base[1]<422.:continue
        if len(operating.query(g.Point(base),predicate='dwithin',distance=2.85)):continue
        tag,registered_point,origin=known[j]
        if origin=='conflict':
            actions.append([t,f,tag,str(r.name[road[ii]]),'unresolved','',*base.tolist(),1.,0.,0.,0.,0])
            checks.append([t,f,'register_conflict',int(r.way[road[ii]]),int(r.way[r.ids[nearest[ii]]]),
                           round(float(distance[ii]),3),round(float(r.half[road[ii]]),3),'unresolved'])
            reasons['register_conflict']+=1
            continue
        anchor=np.array(registered_point)
        best=None
        if tag in registered and tag not in pins_matched and ('A004_A',tag) not in used:
            k=registered[tag]
            if fill[k]>.8 and abs(signal-1-int(space.auth['signal'][k]))==0:
                best=classify(centres[k],axes[k],lengths[k],widths[k],'A004_A',tag)
            if best is None and fill[k]>.65 and widths[k]<=7. and widths[k]*1.3<lengths[k]<24.:
                # A short measured side-street crossing may have flared ends.
                # Use only the interior where the measured outline actually
                # overlaps the narrow carriageway. Do not rotate the crossing
                # or project that record onto the wider road next to it.
                p,u,l,w=centres[k],axes[k],lengths[k],widths[k]
                line=g.LineString([p-u*l*.5,p+u*l*.5])
                cuts=segment.query(line,predicate='intersects')
                cuts=cuts[(np.abs(r.axis[cuts]@u)<.4)&(r.half[r.ids[cuts]]<=3.6)]
                if len(cuts)==1 and bool(space.auth['signal'][k])==(signal==2):
                    n=cuts[0]
                    portion=line.intersection(space.bands[r.ids[n]]).intersection(polygons[k])
                    if (portion.geom_type=='LineString' and 3.45<portion.length<=8. and 1.8<w and
                        not len(operating.query(portion,predicate='dwithin',distance=w*.5+1.))):
                        box=portion.buffer(w*.5,cap_style='flat')
                        if (box.intersection(polygons[k]).area>=box.area*.88 and not any(
                            len(tree.query(box,predicate='intersects')) for tree in
                            [space.blocks,space.trunks,space.cars,space.zones,space.barriers,space.pairs])):
                            q=portion.centroid
                            best=['A004_A',tag,q.x,q.y,*u.tolist(),float(portion.length),float(w),0]
        if best is None:
            options=[]
            for role,tree,ids,centre,axis,spans in sources:
                for k in tree.query(g.Point(anchor),predicate='dwithin',distance=3.1):
                    dist=size(anchor-centre[k])
                    if dist>min(5.5,max(2.85,.18*spans[k])) or spans[k]<.946*tree.geometries[k].length:continue
                    if (role,str(ids[k])) in used:continue
                    w=3.12
                    if tag in registered:
                        q=registered[tag]
                        if fill[q]>.82 and abs(axis[k]@axes[q])>.94 and abs(widths[q]-3.12)<6.:
                            w=widths[q]
                    choice=classify(centre[k],axis[k],spans[k],w,role,ids[k])
                    if choice:
                        options.append((dist+.15*(role=='OSM'),choice))
            options.sort(key=lambda v:v[0])
            if len(options)==1 or (len(options)>1 and (options[1][0]>options[0][0]+.8 or
                    (abs(dot(np.array(options[0][1][4:6]),np.array(options[1][1][4:6])))>.94 and
                     abs(options[0][1][6]-options[1][1][6])<3.))):
                best=options[0][1]
        if best is None and tag in registered and tag not in pins_matched and ('A004_A',tag) not in used:
            # The registered geometry can begin or end on an island. In
            # particular the underlying OSM width may be much smaller than
            # the measured approach. Trim only to the union of the real
            # roadway and divider, without extrapolating to another bank.
            k=registered[tag]
            p,u,l,w=centres[k],axes[k],lengths[k],widths[k]
            if fill[k]>.8 and 3.5<=l<=65. and 1.85<=w<=12. and abs(signal-1-int(space.auth['signal'][k]))==0:
                line=g.LineString([p-u*l*.5,p+u*l*.5])
                cuts=[]
                for tree in [space.street,space.pairs]:
                    cuts.extend(tree.geometries[tree.query(line,predicate='intersects')])
                parts=g.get_parts(line.intersection(g.union_all(cuts)))
                if len(parts):
                    link=parts[np.argmax(g.length(parts))]
                    sv=segment.query(link,predicate='intersects')
                    sv=sv[abs(r.axis[sv]@u)<.54]
                    spans=len(sv)>1 and np.any((r.axis[sv]@r.axis[sv].T)<-.8)
                    if len(sv) and link.length>max(3.5,.74*l) and not any(
                        len(tree.query(link,predicate='dwithin',distance=d)) for tree,d in [
                         (operating,w*.5+1.),(space.blocks,.37),(space.trunks,.4),(space.cars,.38),
                         (space.barriers,.39),(space.zones,.04)]):
                        q=link.centroid
                        best=['A004_A',tag,q.x,q.y,*u.tolist(),float(link.length),float(w),int(spans)]
        if best is not None:
            used.add(tuple(best[:2]))
        elif not (divided[ii] or displaced[ii] or distant[ii]):
            # A non-conflicting single road may retain its current paint.
            # A divergent surveyed orientation cannot be dismissed just because
            # the original pin lies on the nearest lane.
            k=registered[tag]
            if fill[k]<.8 or lengths[k]<1.3*widths[k] or abs(axes[k]@r.axis[sidx[ii]])<.54:
                unchanged+=1
                continue
        if best is None:
            # A valid pin is retained in the register. Do not invent a
            # perpendicular road-spanning segment from that one point.
            best=['unresolved','',*base.tolist(),1.,0.,0.,0.,0]
        reason='narrow_or_different' if displaced[ii] else 'divided' if divided[ii] else 'off_road' if distant[ii] else 'outline'
        reasons[reason]+=1
        checks.append([t,f,reason,int(r.way[road[ii]]),int(r.way[r.ids[nearest[ii]]]),
                       round(float(distance[ii]),3),round(float(r.half[road[ii]]),3),best[0]])
        actions.append([t,f,tag or '',str(r.name[r.ids[sidx[ii]]]),*best])
    counts=Counter(row[4] for row in actions)
    print('Review',len(pins),'points,',len(candidates),'potential mismatches,',unchanged,'retained',flush=True)
    print('Changed',dict(counts),'reasons',dict(reasons),flush=True)
    with (OUTPUT/'ProjectionReview.csv').open('w',encoding='utf8') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['tile','pin','reason','original_painted_way','nearest_way','distance_m','road_half_m','decision'])
        out.writerows(checks)
    (cache/'repairs.json').write_text(json.dumps(actions,ensure_ascii=False,separators=(',',':')))
    with (OUTPUT/'CrossingFits.csv').open('w',encoding='utf8') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['tile','pin','register','street','source','identifier','x','y','dx','dy','length','width','spans_both'])
        for row in actions:
            out.writerow(row[:6]+[round(v,5) for v in row[6:]])
    print('Additional divided markings',sum(v[-1] for v in actions),flush=True)


if __name__=='__main__':
    build(*map(Path,sys.argv[1:]))
