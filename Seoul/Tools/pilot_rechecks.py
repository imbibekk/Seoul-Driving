"""Reviewed ground-road conflicts that cannot be resolved by matching street names.

Registration, height and building annotation checks are also required by
pilot_footprints. No source building record or street geometry is overwritten.
"""
from __future__ import annotations
import json
import hashlib
import numpy as np
import shapely as g
from pilot_rules import OUTPUT, digest


def paired_markings(record, valid):
    """A measured strip for the two shapes outside the planning polygon."""
    if 'recorded_lines' not in record:
        return None
    tape=record['recorded_lines']
    left,centre,right='250323','259237','225178'
    if (record['ways']!=[990620900] or set(tape)!={left,centre,right} or
            any(not valid[int(k)] for k in tape)):
        raise ValueError('Review the Hyeongchon-gil road markings')
    strip=g.Polygon(tape[left]+tape[right][::-1])
    divider=g.LineString(tape[centre])
    if (not strip.is_valid or not 65<divider.length<90 or
            divider.intersection(strip).length<65 or not 490<strip.area<870):
        raise ValueError('Inconsistent marking geometry')
    return strip


def validate_dossier(item, valid):
    """Source-id and register checks in addition to the cooked attachment tests."""
    record=item['register']
    fields=record['fields']
    if (record['overlap']<.995 or record['record']<0 or
            fields['A0']!=int(item['tag'].split('-')[0][1:]) or
            any(fields[k] for k in ('A9','A11','A13','A16','A24','A25','A26')) or
            any(not valid[v['id']] or v['length']<=0 for v in item['marked_intersections'])):
        raise ValueError('Review the cadastral record for '+item['tag'])
    for box in item['boxes'].values():
        x0,y0,x1,y1=box
        if not (0<=x0<x1<=256 and 0<=y0<y1<=256):
            raise ValueError('Invalid aerial box for '+item['tag'])


def measured_surface(row,axis):
    from pilot_curb_records import cuts,axes
    a,u,v,length=axes(row)
    if not g.equals_exact(axis,g.LineString(row['line']),.01):
        raise ValueError('Unexpected curve endpoints')
    points=np.array(row['curve'] if 'curve' in row else cuts(row))
    centre=np.array(a)+np.outer(np.linspace(0.,length,len(points)),[u,v])
    def side(index):
        return centre+np.outer(points[:,index],[-v,u])
    ends=g.MultiPoint(row['line']).buffer(.5*(points[0,2]-points[0,0]),quad_segs=6)
    return g.Polygon(np.vstack([side(0),side(2)[::-1]])).union(ends)


def pocket_surface(row,axis):
    # The area between measured edges is part of the carriageway. Match
    # the 13 m taper used in Network::Pocket. Keep the old junction cap.
    a,b=np.array(row['line'])
    lo,_,_,hi,stop,length=row['profile']
    if not g.equals_exact(axis,g.LineString([a,b]),.01):
        raise ValueError('Changed asymmetric approach geometry')
    u=(b-a)/length
    side=u[::-1]*[-1,1]
    s=np.linspace(0.,length,1+int(np.ceil(length)))
    t=np.clip(s/min(13.,stop-.5),0.,1.)
    t=t*t*(3.-2.*t)
    def along(p,z):
        return a+np.outer(s,u)+np.outer(p+t*(z-p),side)
    return g.Polygon(np.vstack([along(-3.2,lo),along(3.2,hi)[::-1]]))


def read(folder, nodes, edges, properties, tags, regions, sites):
    source=OUTPUT/'StreetReview.json'
    if not source.exists():
        return {}
    doc=json.loads(source.read_bytes())
    if doc['national_sha256']!=digest(folder/'roads.jsonl'):
        raise ValueError('Different national map edition')
    from pilot_register import accepted
    from pilot_rules import METRO
    from pilot_stripes import FILES
    valid,_=accepted(METRO,OUTPUT)
    streets=doc['streets']
    sources=json.loads((OUTPUT.parent/'Field/Streets.json').read_bytes())['sources']
    if (doc['lines_sha256']!=digest(OUTPUT/'CurrentLines.csv')
            or doc['geometry_files']!=[sources[k]for k in FILES]):
        raise ValueError('Stale ground checks')
    wanted={key for r in streets for rec in r['items'] for key in rec['national']}
    roads={}
    for line in (folder/'roads.jsonl').open():
        _,meta,points=json.loads(line)
        k=meta[0]
        if k in wanted:
            if k in roads or meta[4]!='000' or meta[5]!='0':
                raise ValueError('Check the level of the road '+k)
            roads[k]=(meta,g.from_wkb(points))
    if set(roads)!=wanted:
        raise ValueError('Missing national road evidence')
    by_zone={r[0]:s for r,s in zip(regions,sites,strict=True)}
    pockets={}
    if (OUTPUT/'Pockets.json').exists():
        from pilot_pocket_records import verify
        name='Content/Metro/PilotPockets.bin'
        pockets=verify(OUTPUT,{name:digest(METRO/'PilotPockets.bin')})
    curved={}
    if (OUTPUT/'CurbProfiles.json').exists():
        from pilot_curb_records import verify
        name='Content/Metro/PilotCurbs.bin'
        curved=verify(OUTPUT,{name:digest(METRO/'PilotCurbs.bin')})
    if (OUTPUT/'LaneSplits.json').exists():
        from pilot_split_records import verify
        fitted=verify(OUTPUT)
        if curved.keys()&fitted.keys():raise ValueError('Overlapping road observations')
        curved.update(fitted)
    result={}
    for record in streets:
        if record.get('survey')=='Measured.json':
            path=OUTPUT/'Measured.json'
            qa=json.loads(path.read_bytes())
            if (record['ways']!=[517213066,517213067,250002679] or record['road']!=qa['road'] or
                    doc['measurement_sha256']!=digest(path) or qa['binary']!=digest(METRO/'PilotMeasured.bin') or
                    any(any(abs(x-y)>.001 for x,y in zip(nodes[v['node']],v['after'],strict=True))for v in qa['updates'])):
                raise ValueError('Surveyed street and ground model disagree')
        ids=np.flatnonzero(np.isin(edges['way'],record['ways']))
        areas=[]
        for j in ids:
            e=edges[j]
            tag=tags[str(e['way'])]
            if (tag.get('name')!=record['road'] or tag.get('layer','0')!='0' or
                    tag.get('bridge','no')!='no' or tag.get('tunnel','no')!='no' or
                    e['flags']&(2|32|64|128) or properties[j]&35):
                raise ValueError('Changed access or grade at '+str(j))
            axis=g.LineString([nodes[e['a']],nodes[e['b']]])
            region=axis.buffer(min(6.9,float(e['width'])/2.),quad_segs=6)
            if j in pockets and j==pockets[j]['edges'][0]:
                region=region.union(pocket_surface(pockets[j],axis))
            if j in curved:
                forward=axis if j==curved[j]['edges'][0] else g.reverse(axis)
                region=measured_surface(curved[j],forward)
            areas.append(region)
        if {int(edges[k]['way']) for k in ids}!=set(record['ways']):
            raise ValueError('No street geometry for '+record['road'])
        street=g.union_all(areas)
        painted=paired_markings(record,valid)
        for item in record['items']:
            if 'register' in item:
                validate_dossier(item,valid)
            key=item['tag']
            if (not item['national'] or (not item['zones'] and painted is None) or not item['boxes']
                    or any(image not in doc['images'] for image in item['boxes'])):
                raise ValueError('Incomplete street review at '+key)
            zone=g.union_all([by_zone[z] for z in item['zones']])
            near=[roads[v] for v in item['national']]
            if any(meta[2]!=record['national_label'] for meta,_ in near):
                raise ValueError('National road labels changed')
            national=g.union_all([line for _,line in near])
            if key in result:
                previous=result[key][0][0]
                if ('also_reviewed_on' not in item or len(result[key])>1 or
                        result[key][0][1]['road']!=item['also_reviewed_on'] or
                        any(previous[k]!=item[k] for k in ['tile','slot','zones','raw_sha256'])):
                    raise ValueError('Conflicting reviews for '+key)
            result.setdefault(key,[]).append((item,record,zone,national,street,ids,areas,painted))
    return result


def limit(entries, tile, slot, ring, poly):
    # A single parcel at a junction can intersect both named roads.
    # Independently verify each survey before composing the two masks.
    results=[review(data,tile,slot,ring,poly) for data in entries]
    mask,proof,note=results[-1]
    if len(results)>1:
        mask=mask.union(results[0][0])
        if poly.difference(mask).area<.1:
            raise ValueError('The second road would remove an entire parcel')
        proof=results[0][1]+proof
        note['road_area_m2']=round(poly.intersection(mask).area,3)
    return mask,proof,note


def review(data, tile, slot, ring, poly):
    item,record,zone,national,street,ids,areas,painted=data
    raw=hashlib.sha256(json.dumps(ring,separators=(',',':')).encode()).hexdigest()
    owned=poly.intersection(zone).area/poly.area
    unzoned=painted is not None and not item['zones']
    if unzoned:
        # Both independent ITS links intersect the parcel. The physical
        # divider and two road margins are from the city marking survey.
        refs={v['id'] for v in item['marked_intersections'] if v['length']>1.}
        if (len(item['national'])<2 or not poly.intersects(national)
                or not {225178,250323,259237}<=refs or not painted.intersects(poly)):
            raise ValueError('Unverified street edges for '+item['tag'])
    # The library alignment is measured independently of the offset
    # national cartography. The two source-only curb fragments require
    # both a mapped designation and a reviewed tile over the footprint.
    measured=record.get('survey')=='Measured.json'
    registry=item.get('register',{}).get('fields',{})
    if measured and (not item.get('boxes') or registry.get('A28')!='2011-02-07' or
                     abs(item['national_distance_m']-poly.distance(national))>.001):
        raise ValueError('Missing library approach evidence')
    small=measured and item['tag']=='g12089-11' and owned>.999 and street.covers(poly)
    offset=measured and item['tag'] in ('g2180-8','g7494-10') and owned>.30
    # A two-square-metre corner of an unregistered outline extends
    # onto the library side road. Limit to that surveyed overlap only.
    corner=measured and item['tag']=='g17179-11' and poly.intersects(national) and (
        1.6<poly.intersection(zone).area<2.1 and zone.covers(poly.intersection(street)))
    if (tile!=item['tile'] or slot!=item['slot'] or item['raw_sha256']!=raw or
            not (4.5 if small else 8.)<poly.area<=(541. if unzoned else 450.) or (not unzoned and not corner and owned<.12) or
            poly.distance(national)>(10.8 if offset else 5.001) or
            not poly.intersects(street)):
        raise ValueError('Recheck location '+item['tag'])
    # First clip to the physical road. Never extend the road to cover a lot.
    # Where the planning line and the two road surveys diverge, admit only
    # adjacent areas for the separately inspected two-lane route where
    # the ground link itself cuts through the parcel. The two offset ITS
    # polylines are up to 12 m apart here. A narrow gap between their
    # midlines is not evidence of a free-standing solid on the pavement.
    if record['road']=='흑석한강로':
        radius=3.1
        if poly.intersects(national) or (len(item['national'])>=2 and poly.distance(national)<1.):
            radius=6.1 if len(item['national'])>=2 else 5.9
        confirmed=zone.union(national.buffer(radius,quad_segs=6))
    elif unzoned:
        confirmed=painted
    else:
        confirmed=zone
    mask=street.intersection(confirmed)
    off=poly.difference(mask)
    if off.area<.1 and not (owned>.99 and poly.area<=22. and street.covers(poly)):
        raise ValueError('Full exclusion needs a new review at '+item['tag'])
    selected=[int(k) for k,q in zip(ids,areas,strict=True) if poly.intersects(q)]
    proof=[dict(road=record['road'],edges=selected,ways=record['ways'],its=item['national'],
                national_label=record['national_label'],uq151=item['zones'])]
    info=dict(tag=item['tag'],plan='StreetReview.json',zone_fraction=round(owned,5),
              national_distance_m=round(poly.distance(national),3),
              road_area_m2=round(poly.intersection(mask).area,3))
    if 'register' in item:
        info.update(cadastral_row=item['register']['record'],markings=item['marked_intersections'],
                    boundary='surveyed paint' if unzoned else 'planning polygon')
    if (0.<off.area<1. and owned>.85 and poly.area<30. and
            len(item['national'])>=2 and poly.distance(national)<1.):
        info['residual_sliver_m2']=round(off.area,3)
    return mask,proof,info
