"""Produce a self-contained, searchable local drive replay from verified results.

The background is the game's own directed geometry. The bright path comes
only from the sampled positions of the controlled car. No web tile service,
client keys, online map join, or interpolation across omitted drives.
"""
from __future__ import annotations

import argparse
import base64
import csv
import hashlib
import json
from pathlib import Path
import struct
import zlib

from pilot_client import DATA, Places
import pilot_events
from pilot_records import lane_rows, verify_samples, verify_lanes


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def packed(obj):
    return zlib.compress(json.dumps(obj, separators=(',', ':'), ensure_ascii=False, allow_nan=False).encode(), 7)


def rows(path):
    with path.open(encoding='utf-8-sig', newline='') as stream:
        yield from csv.DictReader(stream)


def context(cache):
    """Keep one visible copy of each carriageway, including untested streets for context."""
    import numpy as np
    from pilot_rules import graph
    if sha(cache/'graph.bin') != read(DATA/'Rules.json')['graph_sha256']:
        raise ValueError('Re-export the final network first')
    nodes, links = graph(cache)
    # Canonicalise endpoints only here, never on the route plan.
    keys = np.sort(np.stack((links['a'], links['b']),axis=1), axis=1)
    keys, use = np.unique(keys, return_index=True, axis=0)
    details = links[use]
    # Store as exact decimetres in little-endian packed groups for fast clipping.
    points = np.rint(nodes['p'][keys].reshape((-1,4))*10).astype('<i4')
    category = np.where(details['flags']&4, 2, np.where(details['width']>=6., 1, 0))
    cells = np.floor_divide(points[:,:2],10000)
    order = np.lexsort((cells[:,1],cells[:,0],category))
    style = (category + np.clip(np.rint(details['width']*10),1,999).astype('i4')*4)[:,None]
    road = np.concatenate((points[order],style[order]),axis=1).astype('<i4')
    (DATA/'Backdrop.z').write_bytes(zlib.compress(road.tobytes(),7))
    info = dict(edges=len(road),graph_sha256=sha(cache/'graph.bin'),sha256=sha(DATA/'Backdrop.z'))
    (DATA/'Backdrop.json').write_text(json.dumps(info,indent=2)+'\n')
    print(info)


def checked_file(folder, filename, expectation):
    content = (folder/filename).read_bytes()
    if hashlib.sha256(content).hexdigest()!=expectation:
        raise ValueError(f'Stale file {folder/filename}')
    return content


def validate_tracks(raw, count):
    buf = zlib.decompress(raw)
    if struct.unpack_from('<II',buf)!=(0x31525053, count):
        raise ValueError('Track count mismatch')
    offset = 8
    for i in range(count):
        j, n = struct.unpack_from('<IH',buf,offset)
        if i!=j or (not n and i!=1):
            raise ValueError(f'Incomplete track for {i}')
        offset += 6 + 4*n
    if offset!=len(buf):
        raise ValueError('Trailing bytes in track file')


def audit_view(inputs, places, stats, positions, origins):
    '''Join each observed movement and mark to the matching in-game journey.'''
    from pilot_controls import check_parts, decode_part, validate_summary
    from pilot_street_records import Checks
    from pilot_turn_records import comparisons
    from pilot_span_records import verify_passes
    from pilot_curb_records import verify as verify_curbs
    from pilot_stop_records import verify as verify_stops
    test=stats['inputs']
    moves=validate_summary(DATA,inputs,positions)
    index, movement=check_parts(inputs,moves,places.starts)
    paint=Checks(DATA,inputs,places.starts,test,full=True)
    turns,turn_stats=comparisons(DATA,places.starts,test)
    if stats['summary']['turnarounds']!=turn_stats:
        raise ValueError('Route comparison does not match the drive report')
    passes=verify_passes(DATA,inputs,positions)
    profiles=verify_curbs(DATA,test)
    from pilot_split_records import verify as verify_splits,describe
    splits={k:describe(k,row)['label'] for k,row in verify_splits(DATA,test).items()}
    calls=verify_stops(DATA,test)
    stops={}
    for row in calls:
        item=stops.setdefault(row['edge'],dict(lines=[],stops=[],legs=0))
        item['legs']+=1
        for key,value in (('lines',row['line']),('stops',row['stop'])):
            if value not in item[key]:
                item[key].append(value)
    with (inputs/'Movements.z').open('rb') as f:
        for i,pin in enumerate(origins):
            if pin['id']!=turns[i]['origin'] or pin['id']!=paint.results[i]['id']:
                raise ValueError('Mismatched road inspection at '+pin['id'])
            route=turns[i]
            if route['changed'] or route['selected_reversals']:
                def junctions(name):
                    return [[x['site'],x['junction'],*x['edges']] for x in route[name+'_reversals']]
                pin['turn']=[route['difference_m'],route['first_change'],junctions('comparison'),junctions('selected')]
            # Packed as a signed one-based key. A negative key marks a
            # less precise association, never a second count.
            pin['observed']=[(v[0]+1)*(1 if v[-1] else -1) for v in decode_part(f,index[i])]
            check=paint.results[i]
            pin['inside']=check['interior']
            if 'national' in check:
                pin['pairs']=check['national']
            if i in paint.flags and paint.flags[i]:
                pin['offsets']=[[r['sample'],r['edge'],r['east_m'],r['south_m'],
                                 r['beyond_m'],r['side'],r['shapes'],r.get('national')] for r in paint.flags[i]]
    for v in passes.values():
        origins[v['index']].setdefault('overhead',[]).append(
            [v['way'],v['minimum_m'],v['edges'],v['samples'],v['intervals']])
    sites=[[v['site'],v['name'],v['in_edge'],v['out_edge'],v['direction'],
            v['nearest_in'],v['nearest_out'],v['match']] for v in movement]
    streets=paint.meta['totals']
    from pilot_controls import turn_advice
    hints,openings=turn_advice(DATA,test)
    if openings:
        from pilot_openings import OPENINGS
        if {k:r['source'] for k,r in openings.items()}!={k:r['source']for k,r in OPENINGS.items()}:
            raise ValueError('Unverified city reference')
    guides={}
    if (DATA/'NarrowStreets.json').is_file():
        from pilot_width_records import verify as widths
        for k,r in widths(DATA).items():
            obs=next(v for v in r['observations']if any(arc[0]==k for arc in v['arcs']))
            count=len(obs['paired'])
            label=(f"{count}/{obs['cells']} sections match both margins" if count else
                   'Short connection supported by neighbouring measurements')
            guides.setdefault(k,[]).append(f"{label} · {r['note']}")
    from pilot_curve_records import verified as curves
    curve_rows=curves(DATA,stats['inputs'])
    score=read(DATA/'Curves.json')['scores']['169059']
    for k,entries in curve_rows.items():
        grade='Approach estimate' if all(v['kind']=='transition' for v in entries) else 'Registered divider'
        guides.setdefault(k,[]).append(f"사당로 · {grade} · {score[0]} samples along stripe 169059. Median error {score[4]:.2f} m on the striped section.")
    changes=read(DATA/'StreetAlignment.json')
    for place in changes['updates']:
        if 'margin_fit' not in place:continue
        length=place['moved_m']
        for k in place['edges']:
            guides.setdefault(k,[]).append(f"Road vertex moved {length:.2f} m using paired margins on {place['road']}")
    for k,entry in hints.items():
        notes=[]
        for row in entry.get('turn_lanes',()):
            label='T-Data lane connection' if row['connections'] else 'mapped geometry'
            notes.append(f"Right turn · {row['name']} · {row['direct_m']} m via slip lane · {label}")
        for row in entry.get('less_preferred_left',()):
            notes.append(f"Left to {row['edges'][1]} at {row['name']} has weak lane support. Routing preference only.")
        for row in entry.get('openings',()):
            notes.append(row['name']+' · '+row['note'])
        if notes:
            guides.setdefault(k,[]).extend(notes)
    return dict(sites=sites,guides=guides,openings=openings,
                surveyed=changes.get('margin_nodes',0),meanings=moves['meanings'],seen=moves['observed_sites'],
                observations=moves['records'],checked=streets['interior'],
                flagged=streets['left']+streets['right'],affected=paint.meta['affected'],
                pairs=paint.meta.get('directions'),
                spans=read(inputs/'OverheadPasses.json')['summary'],
                profiles={k:v['road'] for k,v in profiles.items()},splits=splits,stops=stops,legs=len(calls))


def bundle(inputs, output, candidate=None):
    places = Places()
    comparison = read(DATA/'Comparison.json')
    backdrop = read(DATA/'Backdrop.json')
    stats = read(inputs/'Report.json')
    positions,levels = verify_samples(DATA,inputs,stats,comparison)
    lanes = verify_lanes(DATA,comparison,stats['inputs'])
    count = len(places.items)
    if (positions['partial'] or positions['count']!=count or positions['inputs']!=stats['inputs'] or
            positions['starts']!=sha(DATA/'Starts.csv') or positions['evidence']!=comparison['sha256'] or
            stats['summary']['sources']!=comparison or backdrop['graph_sha256']!=read(DATA/'Rules.json')['graph_sha256']):
        raise ValueError('Mixed editions or partial export')
    checked_file(DATA,'Evidence.csv',comparison['sha256'])
    for report in (stats['sha256'],positions['files']):
        for filename, digest in report.items():
            checked_file(inputs,filename,digest)
    roads = checked_file(DATA,'Backdrop.z',backdrop['sha256'])
    tracks = (inputs/'Tracks.z').read_bytes()
    validate_tracks(tracks,count)
    names = {r['id']:r['closest_status'] for r in rows(DATA/'Offsets.csv')}
    origins = []
    for i,(pin,route,test,sample,height) in enumerate(zip(places.items,places.starts,rows(inputs/'Drives.csv'),
                                                  rows(inputs/'Positions.csv'),rows(inputs/'Levels.csv'),strict=True)):
        if height['samples']!=sample['samples'] or height['id']!=pin['id'] or int(height['index'])!=i:
            raise ValueError(f'Grade mismatch at {i}')
        if not (pin['id']==test['id']==route['id']==sample['id'] and int(test['index'])==int(sample['index'])==i
                and test['path_hash']==route['path_hash']):
            raise ValueError(f'Catalog mismatch at {i}')
        origins.append(dict(id=pin['id'],name=pin['name'],group=pin['type'],line=pin['line'],
            alias=pin['alias'],district=pin['district'],outside=int(pin['outside']),
            pin=[float(pin['x']),float(pin['y'])],road=[float(route['x']),float(route['y'])],
            gap=float(route['gap']),edge=int(route['edge']),result=test['result'],endGap=float(test['end_gap']),
            driven=float(test['driven']),seconds=float(test['seconds']),maxGap=float(sample['max_model_gap_m']),
            peakHeight=float(height['peak_m']),deck=int(height['deck_samples']),covered=int(height['covered_samples']),
            samples=int(sample['samples']),note=names.get(pin['id'],''),traffic=[]))
    tests = list(rows(inputs/'Traffic.csv'))
    events = {}
    for event in pilot_events.check_archive(inputs,stats,tests):
        # Keep the first point and count of each cluster for readability.
        # The CSV and MCP tool retain the individual intervention ticks.
        trial = int(event['trial'])
        clusters = events.setdefault(trial,[])
        def num(column):
            return float(event[column]) if event[column] else None
        k = event['kind']
        t = num('time')
        edge = int(event['edge']) if event['edge'] else -1
        row = [k,edge,t,num('east_m'),num('south_m'),event['reason'],event['signal'],1,t]
        if k=='guard' and clusters and clusters[-1][:2]==row[:2] and clusters[-1][5]==row[5] and t-clusters[-1][8]<1.:
            clusters[-1][7]+=1
            clusters[-1][8]=t
        else:
            clusters.append(row)
    for trial,r in enumerate(tests,1):
        p = origins[int(r['index'])]
        if p['id']!=r['id']:
            raise ValueError('Traffic record mismatch')
        p['traffic'].append([int(r['hour']),r['result'],float(r['drive'] or 0),float(r['time'] or 0),
                             int(r['signals'] or 0),int(r['yields'] or 0),int(r['red'] or 0),float(r['max_wait'] or 0),r['assessment'],events.get(trial,[])])
    from pilot_layer_records import verify as check_pairs
    from pilot_gate_records import bar_methods
    layers=check_pairs(DATA,stats['inputs'])
    lines,hold_totals=bar_methods(DATA,stats['inputs'])
    edges = []
    for r,lane in lane_rows(DATA,lanes):
        model=lines.get(int(r['edge']),{})
        edges.append([int(r['edge']),int(r['next']),int(r['osm_way']),r['road'],r['class'],int(r['lanes']),
                      float(r['width_m']),float(r['route_kmh']),float(r['start_x']),float(r['start_y']),
                      float(r['end_x']),float(r['end_y']),float(r['osm_max_m']),r['its_link'],r['its_offset_m'],
                      r['plan_id'],r['plan_name'],r['its_lanes'],r['its_speed_kmh'],int(r['flags']),
                      r.get('signal_group',''),r.get('stop_mark',''),r.get('setback_m',''),
                      lane['lane_status'],lane['osm_lanes'],lane['its_total'],lane['its_directional'],
                      lane['lane_basis'],lane['previous_lanes'],lane['lane_ambiguous'],lane['lane_links'],r.get('estimated_site',''),model.get('method',''),
                      model.get('setback_m'),model.get('upstream_edge'),model.get('geometric_fallback_m'),
                      model.get('crossing_estimate',{}).get('register','')])
    deck = read(DATA/'Decks.json')
    checked_file(DATA, 'Decks.csv', deck['crossings_sha256'])
    from pilot_deck_records import matches
    from pilot_surface_records import verify as verify_surface
    surface=list(matches(DATA,layers,((e[0],e[2],*e[8:12]) for e in edges)))
    passes=verify_surface(DATA,inputs,surface,positions,stats)
    overpasses=[]
    for r in surface:
        if r['upper_edges'] or r['lower_edges']:
            title=' / '.join(x for x in (r['upper_name'],r['lower_name']) if x)
            evidence=r.get('national')
            if evidence and evidence['status']=='reviewed':
                title=evidence['bridges'][0]['name']+(' · '+title if title else '')
            actual={}
            for event in passes.get((r['upper'],r['lower']),()):
                i=event['index']
                actual[i]=min(actual.get(i,float('inf')),event['model_m'])
            overpasses.append([r['upper_edges'],r['lower_edges'],title,r['model_m'],
                               r['east'],r['south'],r['original_m'],None,None,None,actual])
    on_route={e[0]:e[1] for e in edges}
    layered=set()
    for r in layers['pairs']:
        top=[k for k in r['upper_edges'] if k in on_route]
        below=[k for k in r['lower_edges'] if k in on_route]
        if not top and not below:continue
        title=(r['upper_name'] or str(r['upper_way']))+' / '+(r['lower_name'] or str(r['lower_way']))
        overpasses.append([top,below,title,r['model_m'],r['east'],r['south'],r['before_m'],
                           'stacked',r['reviewed'],r.get('min_sample_m')])
        layered.update(top+below)
    # Walk the shared downstream chain once per distinct edge.
    touches={}
    for p in origins:
        edge=p['edge']
        visited=set()
        path=[]
        while edge>=0 and edge not in touches:
            if edge in visited or edge not in on_route:raise ValueError('Invalid route '+p['id'])
            visited.add(edge)
            path.append(edge)
            edge=on_route[edge]
        result=touches.get(edge,False)
        for q in reversed(path):
            result=result or q in layered
            touches[q]=result
        if result:p['stacked']=True
    from pilot_candidates import changes, district_counts
    diffs = changes(DATA, candidate) if candidate else {}
    checked=set()
    log=DATA/'SpotChecks.json'
    if log.is_file():
        scope=read(log)
        if scope['base']==sha(DATA/'Starts.csv') and scope['provider']=='Kakao Map':
            checked=set(scope['ids'])
    for p in origins:
        if p['id'] in checked:p['spot']=True
        if p['id'] in diffs:p['proposal']=diffs[p['id']]
    districts = district_counts(origins,diffs)
    if len([r for r in districts if r['district']!='Outside'])!=25:
        raise ValueError('Missing district')
    meta = dict(review=districts, has_candidate=bool(candidate), audit=audit_view(inputs,places,stats,positions,origins),
                barCounts=hold_totals,pairCount=layers['tested'],fittedPairs=layers['reviewed'],
                lanes=lanes, peakHeight=levels['max_vertical_m'],crossings=overpasses,origins=origins, districts=read(DATA.parent/'Atlas/Bounds.json'),
                water=[r['ring'] for r in read(DATA/'River.json')['water']], step=positions['step_m'],
                unit=positions['unit_m'],tolerance=positions['simplify_m'], summary=stats['summary'])
    markup = Path(__file__).with_suffix('.html').read_text(encoding='utf-8')
    # Raw place names must never become HTML or script text.
    for key, blob in [('RECORDS',packed(meta)),('NETWORK',packed(edges)),('STREETS',roads),('TRACKS',tracks)]:
        token = '@@'+key+'@@'
        assert markup.count(token)==1
        markup = markup.replace(token,base64.b64encode(blob).decode('ascii'))
    output.write_text(markup,encoding='utf-8')
    with output.with_suffix('.districts.csv').open('w',encoding='utf-8-sig',newline='') as stream:
        writer=csv.DictWriter(stream,fieldnames=list(districts[0]))
        writer.writeheader()
        writer.writerows(districts)
    print(output,output.stat().st_size,sha(output))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--background', type=Path, help='Update Backdrop from the directory containing graph.bin')
    p.add_argument('--background-only', action='store_true')
    p.add_argument('--results',type=Path,default=DATA)
    p.add_argument('--out',type=Path,default=DATA/'Drives.html')
    p.add_argument('--candidate', type=Path, help='Optional second game Reference/Pilot folder to review without installing it')
    a=p.parse_args()
    if a.background:
        context(a.background)
    if not a.background_only:
        bundle(a.results,a.out,a.candidate)
