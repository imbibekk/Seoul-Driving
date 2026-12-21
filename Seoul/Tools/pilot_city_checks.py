"""Build the interactive index of the reviewed street/footprint pairs."""
from pathlib import Path
import argparse
import csv
import json
from shapely.ops import nearest_points
import shapely as geo
from pilot_city_model import P, read, csvrows, lines, write, encode, sha
from pilot_ground_conflicts import overlays
from pilot_client import DEGREES_X, DEGREES_Y


def save(path,rows):
    with path.open('w',encoding='utf-8-sig',newline='') as stream:
        w=csv.DictWriter(stream,list(rows[0]))
        w.writeheader()
        w.writerows(rows)


def secondary(atlas,output,observations,profiles):
    # Retain initial measurements and notes for the earlier 25-spot sample.
    # Recompute both corrected streets from the fitted cross sections.
    sites=list(csvrows(P/'KakaoChecks.csv'))
    changed={r['building_id']:r for r in sites if r['centreline_through_building']=='True'}
    assert len(changed)==2
    records={f'b:{r[0]}:{r[1]}':r for r in lines(atlas/'blocks.jsonl') if f'b:{r[0]}:{r[1]}' in changed}
    revised=[]
    for row in sites:
        key=row['building_id']
        row['initial_note']=row.pop('visual_check')
        row['initial_overlap_m2']=row.pop('estimated_overlap_m2')
        row['initial_centreline_through_building']=row.pop('centreline_through_building')
        row.update(review='',fitted_axis_in_solid_m='',fitted_surface_in_solid_m2='')
        if key in changed:
            building=records[key]
            assert observations[key]['source']==building[2]
            segment=profiles[row['street_id']]
            poly=geo.Polygon(*building[-2:]).buffer(0)
            l,r=segment['left'],segment['right']
            surface=geo.union_all([geo.Polygon([a,b,d,c]).buffer(0) for a,b,c,d in zip(l,l[1:],r,r[1:])])
            inside=poly.intersection(geo.LineString(segment['axis'])).length
            area=poly.intersection(surface).area
            assert inside<.001 and area<.001
            row.update(review=observations[key]['note'],fitted_axis_in_solid_m=round(inside,3),
                       fitted_surface_in_solid_m2=round(area,3))
        revised.append(row)
    save(output/'KakaoChecks.csv',revised)


def build(atlas, output):
    evidence=read(P/'StreetEvidence.json')
    fitting=read(P/'StreetFits.json')
    review=fitting['review']
    path=P/'YonseiReviewQueue.csv'
    assert evidence['queue_sha256']==sha(path)
    queue=list(csvrows(path))
    assert len(review)==len(queue)
    targets={r['building_id'] for r in queue}
    axes={r['street'] for r in review}
    patch=overlays()
    footprints={f'b:{r[0]}:{r[1]}':r for r in lines(atlas/'blocks.jsonl') if f'b:{r[0]}:{r[1]}' in targets}
    roads={f'r:{r[0]}:{r[1]}':r for r in lines(atlas/'roads.jsonl') if f'r:{r[0]}:{r[1]}' in axes}
    data=[]
    results=[]
    for number,(q,r) in enumerate(zip(queue,review),1):
        key=q['building_id']
        assert r['pair']==number-1
        record=evidence['observations'][key]
        assert record['source']==q['tag'] and record['action']==r['action']
        b=footprints[key];road=roads[r['street']]
        poly=patch.get(tuple(b[:2]),geo.Polygon(*b[-2:]).buffer(0))
        prior=poly.intersection(geo.LineString(road[-1]).buffer(road[3]*.5,cap_style='flat'))
        assert abs(prior.area-r['source_m2'])<=.001
        assert not (r['fitted_m'] or r['fitted_m2'])
        outlines=[]
        for part in geo.get_parts(prior):
            if part.area>0:
                outlines.append([list(part.exterior.coords)[:-1],[list(h.coords)[:-1] for h in part.interiors]])
        assert outlines
        base,lat,lon=q['kakao'].rsplit(',',2)
        assert base.startswith('https://map.kakao.com/link/map/')
        x,y=(float(lon)-126.977)*DEGREES_X,(37.574-float(lat))*DEGREES_Y
        # A graph pin is the projected centroid of an intersection.
        # On a concave lot it can be in the gap between disjoint pieces.
        pin=geo.Point(x,y)
        assert poly.convex_hull.distance(pin)<.035
        if not prior.covers(pin):
            x,y=nearest_points(pin,prior)[1].coords[0]
        results.append(dict(check=number,**{k:q[k] for k in ('district','road','building_id','name','matched_edges','origin_id','matching_starts')},
                            street=r['street'],action=r['action'],reference=q['kakao'],observation=record['note'],
                            original_axis_in_solid_m=r['source_m'],current_axis_in_solid_m=r['fitted_m'],
                            original_surface_in_solid_m2=r['source_m2'],current_surface_in_solid_m2=r['fitted_m2'],
                            viewer='index.html#check-'+str(number)))
        data.append(dict(id=number,block=key,street=r['street'],district=q['district'],
                         name=q['road'] or q['name'] or 'Street '+str(number),method=record['action'],
                         note=record['note'],previous=outlines,area=r['source_m2'],remaining=r['fitted_m2'],
                         x=round(x,3),y=round(y,3),map=q['kakao'],origin=q['origin_id'],
                         departures=int(q['matching_starts'])))
    save(output/'StreetResults.csv',results)
    secondary(atlas,output,evidence['observations'],fitting['streets'])
    (output/'YonseiReviewQueue.csv').write_bytes(path.read_bytes())
    return write(output/'tiles/audits.js',data)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('atlas',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    manifest=args.output/'Manifest.json'
    meta=read(manifest)
    meta['files']['audits']=build(args.atlas,args.output)
    manifest.write_text(encode(meta))
    print('Street comparisons ready')
