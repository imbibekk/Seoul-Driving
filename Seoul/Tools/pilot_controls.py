"""Read directional markings and the measured Seoul T-Data junction comparisons.

Only the standard library is required in the game. The survey builder additionally
uses numpy. The catalogue stores each combination of road and lane evidence once.
The compressed per-drive index keeps the actual observation order and positions.
"""
from __future__ import annotations

from collections import Counter
import csv
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib

from pilot_records import load, rows, sha

LABELS = dict(
    pair='An explicit connection lists both nearest lanes.',
    incoming='The nearest incoming lane is linked to this exit on another lane.',
    movement='The approach has a connection to this exit from another lane.',
    lane_note='Only the approach lane description supports this direction. No link to this exit was recovered.',
    separate='A separate parallel approach farther ahead has the matching connection. Its use is unverified.',
    unlisted='No matching link was recovered. Review against other sources before deciding legality.',
    level='A bridge, cut or bore may separate the vehicle from the mapped junction.')
LAYOUT = struct.Struct('<IiiiiIIHHHHB')
ARCHIVES = ('Movements.z','MovementIndex.csv','JunctionEvidence.z')
VERSION = 1


def validate_summary(data, directory, positions=None):
    meta = load(directory/'Movements.json')
    reference = positions or load(directory/'Positions.json')
    field = load(data.parent/'Field'/'Junctions.json')['sources']
    sources = {f'TData-{i}.csv':field['Crossroads.csv' if i==10144 else f'TData-{i}.csv'] for i in range(10144,10148)}
    if (meta['version']!=VERSION or meta['partial'] or reference['partial'] or
            meta['evidence']!=reference['evidence'] or meta['starts']!=reference['starts'] or
            meta['sources']!=sources or meta['measurements']!=reference['measurements'] or
            meta['samples']!=reference['samples'] or meta['origins']!=reference['count'] or
            meta['records']!=sum(meta['classes'].values())):
        raise ValueError('Junction comparisons differ from the selected drive measurements')
    for name in ARCHIVES:
        if meta['files'][name]!=sha(directory/name):
            raise ValueError('Junction archive changed at '+name)
    return meta


def decode_part(file, record):
    file.seek(int(record['offset']))
    buf = zlib.decompress(file.read(int(record['bytes'])))
    if len(buf)!=4+int(record['count'])*LAYOUT.size or struct.unpack_from('<I',buf)[0]!=int(record['index']):
        raise ValueError('Junction observations refer to another origin')
    return LAYOUT.iter_unpack(memoryview(buf)[4:])


def check_parts(directory, meta, starts, deep=True):
    """Accept exactly one compressed record per indexed drive, even an empty one."""
    entries = json.loads(zlib.decompress((directory/'JunctionEvidence.z').read_bytes()))
    if len(entries)!=meta['unique'] or any(r['match'] not in LABELS for r in entries):
        raise ValueError('Invalid junction evidence catalogue')
    sites={(r['site'],r['approach_group'],r['exit_group']) for r in entries}
    if (len(sites)!=meta['observed_movements'] or
            len({r[0] for r in sites})!=meta['observed_sites']):
        raise ValueError('Inconsistent junction coverage')
    parts = []
    quality = Counter()
    seen = set()
    cursor = 0
    counts = Counter()
    with (directory/'Movements.z').open('rb') as f:
        streams=zip(rows(directory/'MovementIndex.csv'),starts,rows(directory/'Positions.csv'),strict=True)
        for i,(record,start,pos) in enumerate(streams):
            if (int(record['index'])!=i or record['id']!=start['id'] or
                    record['path_hash']!=start['path_hash'] or int(record['offset'])!=cursor or
                    pos['id']!=start['id'] or int(pos['index'])!=i or
                    not 0<=int(record['close'])<=int(record['count']) or int(record['bytes'])<1):
                raise ValueError(f'Bad junction index at {i}')
            local = Counter({key:int(record[key]) for key in LABELS})
            if sum(local.values())!=int(record['count']) or min(local.values())<0:
                raise ValueError('Junction counts disagree')
            counts.update(local)
            if deep:
                actual = Counter()
                close = last = 0
                end = (int(pos['samples'])-1)*100
                for key,_,_,_,_,t,q,e1,e2,a,b,clear in decode_part(f,record):
                    if (key>=len(entries) or q<last or q<=t or q>end or clear>1 or
                            max(e1,e2)>315 or min(a,b)<9200 or max(a,b)>10000):
                        raise ValueError(f'Invalid junction observation at {i}')
                    last = q
                    actual[entries[key]['match']]+=1
                    seen.add(key)
                    if clear:
                        quality[entries[key]['match']]+=1
                        close+=1
                if actual!=local or close!=int(record['close']):
                    raise ValueError(f'Inconsistent junction comparison at {i}')
            cursor += int(record['bytes'])
            parts.append(record)
    if (cursor!=(directory/'Movements.z').stat().st_size or
            (deep and (len(seen)!=len(entries) or quality!=Counter(meta['close']))) or
            sum(int(v['count'])>0 for v in parts)!=meta['with_observations'] or
            counts!=Counter(meta['classes']) or len(parts)!=meta['origins']):
        raise ValueError('Incomplete junction comparison')
    return parts,entries


# Read the signed turn mask independently of the renderer. Keep the sign
# even for a prohibited left or right turn drawn near an allowed arrow.
MASKS = {1:-4,2:-1,3:-6,4:-8,5:2,6:4,7:1,8:3,9:5,10:8,
         11:10,12:-2,13:6,14:7,15:9,16:-9,17:-5,18:-3,24:-10}
ARROW = struct.Struct('<5i5f')


def verify_markings(data, inputs, binary=None):
    """Join the offline inventory, UE stencil receipts and loaded paint rows."""
    marks = load(data/'Markings.json')
    signs = load(data/'Signs.json')
    files = marks['files']
    screen = marks['screen']
    if (marks['graph']!=load(data/'Rules.json')['graph_sha256'] or
            files['Markings.csv']!=sha(data/'Markings.csv') or
            files['StencilChecks.z']!=sha(data/'StencilChecks.z') or
            files['PilotArrows.bin']!=inputs.get('Content/Metro/PilotArrows.bin') or
            signs['sha256']!=sha(data/'Signs.csv')):
        raise ValueError('Markings, signs and the tested network differ')
    passed = zlib.decompress((data/'StencilChecks.z').read_bytes())
    if (len(passed)!=screen['checked'] or sum(passed)!=marks['retained'] or
            not set(passed)<={0,1} or
            hashlib.sha256(passed).hexdigest()!=screen['coverage_sha256']):
        raise ValueError('Wrong stencil coverage record')
    count = marks['retained']
    blob = None
    if binary is not None:
        blob = binary.read_bytes()
        if (hashlib.sha256(blob).hexdigest()!=files['PilotArrows.bin'] or
                len(blob)!=8+ARROW.size*count or struct.unpack_from('<II',blob)!=(0x31574f52,count)):
            raise ValueError('Stale or damaged in-game arrow data')
    glyphs, bins = {}, {}
    seen, tiles = set(), set()
    kinds, classes = Counter(), Counter()
    negative = 0
    for j,r in enumerate(rows(data/'Markings.csv')):
        x,y,ux,uy,span = (float(r[k]) for k in ('x','y','ux','uy','length_m'))
        tx,ty,mesh,mask = (int(r[k]) for k in ('tile_x','tile_y','road_mesh','signed_mask'))
        if (int(r['row'])!=j or not r['id'] or r['id'] in seen or mask!=MASKS.get(int(r['code'])) or
                not (4<=span<=5 and 0<=float(r['shift_m'])<=1.181 and
                     0<=float(r['angle_error_deg'])<=13 and abs(math.hypot(ux,uy)-1)<.00001) or
                int(r['lane'])<1 or not all(math.isfinite(float(r[k])) for k in
                       ('x','y','source_x','source_y','source_angle'))):
            raise ValueError(f'Invalid or misclassified road paint at row {j}')
        if blob is not None:
            row = ARROW.unpack_from(blob,8+j*ARROW.size)
            if row[:5]!=(tx,ty,mesh,j,mask) or not all(
                    abs(a-b)<=tol for a,b,tol in zip(row[5:],(x,y,ux,uy,span),
                                                     (.002,.002,.000001,.000001,.001))):
                raise ValueError(f'Runtime arrow and register differ at {j}')
        glyphs.setdefault(int(r['edge']),[]).append(r)
        seen.add(r['id'])
        kinds[r['code']]+=1
        negative+=mask<0
        tiles.add((tx,ty))
    for r in rows(data/'Signs.csv'):
        key = math.floor(float(r['east'])/64),math.floor(float(r['south'])/64)
        bins.setdefault(key,[]).append(r)
        classes[r['code']]+=1
    if (len(seen)!=count or len(glyphs)!=marks['edges'] or len(tiles)!=marks['tiles'] or
            negative!=marks['prohibitions'] or dict(kinds)!=marks['classes'] or
            sum(classes.values())!=signs['retained'] or dict(classes)!=signs['classifications']):
        raise ValueError('Incomplete marking or sign inventory')
    return glyphs,bins,dict(paint=marks['source'],signs=signs['source'])


def turn_advice(data,inputs):
    """Expose evidence used by the planner without changing the historical survey."""
    rules=load(data/'Rules.json')
    def read(name,count,key):
        f=data/name
        expected=inputs.get('Reference/Pilot/'+name)
        if not expected and not f.exists() and not rules.get(count):
            return {}
        if not expected or not f.exists() or sha(f)!=expected or expected!=rules.get(key):
            raise ValueError('Mismatched turn evidence '+name)
        proof=load(f)
        if len(proof['turns'])!=rules[count]:
            raise ValueError('Unexpected number of turn records')
        return proof
    curves=read('Channels.json','channels','channels_sha256')
    left=read('LeftTurns.json','left_preferences','left_sha256')
    turns={}
    def at(k):
        return turns.setdefault(k,{})
    for r in curves.get('turns',()):
        for k in r['channel']:
            at(k).setdefault('turn_lanes',[]).append(r)
        at(r['via'][0]).setdefault('alternatives',[]).append(r)
    for r in left.get('turns',()):
        at(r['edges'][0]).setdefault('less_preferred_left',[]).append(r)
    openings={r['site']:r for r in left.get('openings',())}
    for r in openings.values():
        for a,b in r['withheld']:
            at(a).setdefault('openings',[]).append(dict(r,exit_edge=b))
    return turns,openings


class StreetEvidence:
    """Offline evidence for individual game roads and recorded movements."""
    def __init__(self, data, archive):
        self.data = data
        self.archive = archive
        self.turn_checks = None
        self.advice = None
        self.openings = {}
        self.widths = {}
        self.link_reviews = {}
        self.holds = None
        self.turnback_index = None
        self.part = None
        self.paint = None
        self.checks = None
        self.registered = None
        self.choices = None
        self.spans = None
        self._bridges = None
        self._decks = None
        self.parcels = None
        self.passes = {}

    def load_advice(self):
        if self.advice is None:
            self.advice,self.openings=turn_advice(self.data,load(self.data/'Report.json')['inputs'])

    def lane_checks(self, index, start=0, limit=12):
        from pilot_street_records import Checks
        if self.checks is None:
            self.archive.verify()
            self.checks=Checks(self.data,self.data,self.archive.places.starts,load(self.data/'Report.json')['inputs'])
            self.registered=self.checks.registered
            self.choices=self.checks.choices
        return self.checks.page(index,start,limit)

    def movements(self, index, start=0, limit=12, site=None, match=None):
        if self.part is None:
            self.archive.verify()
            meta = validate_summary(self.data,self.data)
            self.part,self.entries = check_parts(self.data,meta,self.archive.places.starts,deep=False)
            self.meta = meta
            self.load_advice()
        if match and match not in LABELS:
            raise ValueError('Choose a match class from '+', '.join(LABELS))
        rec = self.part[index]
        page = []
        total = 0
        with (self.data/'Movements.z').open('rb') as f:
            for sequence, r in enumerate(decode_part(f,rec)):
                key,x,y,u,v,t,q,a,b,c,d,clear = r
                evidence = self.entries[key]
                if ((site is not None and evidence['site']!=site) or
                        (match is not None and evidence['match']!=match)):
                    continue
                total += 1
                if total<=start or len(page)>=limit:
                    continue
                def observation(x,y,t,offset,alignment):
                    return dict(east_m=x/100,south_m=y/100,sample=t/100,
                                lateral_error_m=offset/100,alignment_cos=alignment/10000)
                official=self.openings.get(evidence['site'])
                if official and evidence['direction']!=official['movement']:
                    official=None
                page.append(dict(**evidence,sequence=sequence,close=bool(clear),published_update=official,
                                 approach=observation(x,y,t,a,c),exit=observation(u,v,q,b,d),
                                 interpretation=LABELS[evidence['match']]))
        return dict(id=rec['id'],observations=int(rec['count']),matching=total,
                    counts={k:int(rec[k]) for k in LABELS},start=start,
                    next=start+len(page) if start+len(page)<total else None,
                    items=page,source='Seoul T-Data 10144 through 10147',urls=self.meta['urls'],
                    method=self.meta['method'],limits=self.meta['limits'])

    def building_changes(self, origin=None, edge=None, start=0, limit=12):
        if self.parcels is None:
            from pilot_lot_records import verified
            self.archive.verify()
            self.parcels=verified(self.data,load(self.data/'Report.json')['inputs'])
        if origin is not None:
            row=self.archive.places.starts[origin]
            key=int(row['edge'])
            self.archive.evidence(key)
            seq={}
            for pos in range(int(row['links'])):
                if key not in self.archive.roads:
                    raise ValueError('Route outside the evidence file')
                if key in self.parcels and (edge is None or edge==key):
                    seq[key]=pos
                key=self.archive.roads[key][0]
        else:
            seq={edge:None} if edge is not None else dict.fromkeys(sorted(self.parcels))
        entries=[dict(edge=k,route_index=i,**item) for k,i in seq.items() for item in self.parcels.get(k,())]
        return dict(total=len(entries),items=entries[start:start+limit],
                    next=start+limit if start+limit<len(entries) else None,
                    basis='Provisional building geometry intersecting the specified directed road. '
                          'A trim retains the off-road solid. Withheld solids retain their source polygon in the import. '
                          'One shape can have multiple supporting roads. This is map evidence, not occupancy or land title.')

    def _bridge_record(self):
        if self._bridges is None:
            self.archive.verify()
            from pilot_layer_records import verify
            self._bridges=verify(self.data,load(self.data/'Report.json')['inputs'])
        return self._bridges

    def _trip_order(self, index):
        order=None
        if index is not None:
            trip=self.archive.places.starts[index]
            key=int(trip['edge'])
            self.archive.evidence(key)
            order={}
            for i in range(int(trip['links'])):
                if key not in self.archive.roads:
                    raise ValueError('Incomplete route sequence')
                order[key]=i
                key=self.archive.roads[key][0]
        return order

    def surface_crossings(self, index=None, edge=None, issues_only=False, start=0, limit=12, observed_only=False):
        from pilot_deck_records import inspect, matches, route_geometry
        if self._decks is None:
            from pilot_surface_records import verify
            items = list(matches(self.data, self._bridge_record(), route_geometry(self.data)))
            self._under = verify(self.data,self.data,items,load(self.data/'Positions.json'),load(self.data/'Report.json'))
            self._decks = items
        return inspect(self._decks, self._trip_order(index), edge, issues_only, start, limit,
                       passes=self._under,index=index,observed_only=observed_only)

    def bridge_checks(self,index=None,edge=None,start=0,limit=12):
        """Bridge-to-bridge intersections, including the reverse traffic arc."""
        review=self._bridge_record()
        order=self._trip_order(index)
        from pilot_client import DEGREES_X, DEGREES_Y
        items=[]
        for pair in review['pairs']:
            sides=[]
            for side in ('upper','lower'):
                for k in pair[side+'_edges']:
                    if edge is not None and k!=edge:continue
                    if order is not None and k not in order:continue
                    sides.append(dict(edge=k,level=side,route_step=None if order is None else order[k]))
            if not sides:continue
            if order is not None:sides.sort(key=lambda p:p['route_step'])
            data={k:v for k,v in pair.items() if not k.endswith('_edges')}
            data.update(matched=sides,latitude=round(37.574-pair['south']/DEGREES_Y,7),
                        longitude=round(126.977+pair['east']/DEGREES_X,7))
            items.append(data)
        if order is not None:items.sort(key=lambda p:p['matched'][0]['route_step'])
        elif edge is None:items.sort(key=lambda p:(not p['reviewed'],p['upper']))
        return dict(total=len(items),start=start,next=start+limit if len(items)>start+limit else None,
                    items=items[start:start+limit],catalog=review['tested'],edited=review['reviewed'],
                    source=review['source'],imagery=review['aerial'],method=review['method'],
                    note='Two mapped bridges only. Heights are estimated road surface differences, '
                         'not posted clearances. Matching a route means its directed segment '
                         'is in the plan, including partial first or last segments.')

    def overhead(self):
        if self.spans is None:
            from pilot_span_records import verify_spans, verify_passes
            self.archive.verify()
            spans=verify_spans(self.data,load(self.data/'Report.json')['inputs'])
            if spans:
                self.passes=verify_passes(self.data,self.data,load(self.data/'Positions.json'))
            self.spans=spans
        return self.spans

    def crossings(self, index=None, edge=None, start=0, limit=12):
        spans=self.overhead()
        if index is None:
            by_road={edge:None} if edge is not None else {k:None for k in spans}
        else:
            route=self.archive.places.starts[index]
            key=int(route['edge'])
            self.archive.evidence(key)
            by_road={}
            for ix in range(int(route['links'])):
                if key not in self.archive.roads:
                    raise ValueError('Route export incomplete')
                if key in spans and (edge is None or edge==key):
                    by_road[key]=ix
                key=self.archive.roads[key][0]
        structures={(s['tile'],s['block']):s for v in spans.values() for s in v}
        grouped={}
        def item(key):
            if key not in grouped:
                structure=structures[key]
                grouped[key]=dict(osm_way=structure['way'],tags=structure['tags'],
                    method=structure['method'],underside_m=structure['floor_m'],
                    estimated_minimum_m=structure['clearance_m'],links=[],measured_drives=0)
                if structure.get('station'):
                    grouped[key]['station']=structure['station']
                    grouped[key]['minimum_area']='Modelled street surface plus one metre on both sides'
            return grouped[key]
        for k,seq in by_road.items():
            for structure in spans.get(k,[]):
                item((structure['tile'],structure['block']))['links'].append(dict(edge=k,route_index=seq))
        for (i,key),passage in self.passes.items():
            if index is not None and index!=i:
                continue
            if edge is not None and edge not in passage['edges']:
                continue
            hit=item(key)
            hit['measured_drives']+=1
            if index is not None:
                hit['observed']=passage
        return dict(total=len(grouped),items=list(grouped.values())[start:start+limit],
                    next=start+limit if start+limit<len(grouped) else None,
                    basis='Links intersect mapped footprints. Measured drives crossed beneath in the static '
                          'survey. Edges identify adjacent samples. Passes with zero samples inside '
                          'are interpolated. Minimum is modelled road to underside, not an official height.')

    def turnarounds(self,index):
        if self.turn_checks is None:
            from pilot_turn_records import comparisons
            self.archive.verify()
            report=load(self.data/'Report.json')
            self.turn_checks,stats=comparisons(self.data,self.archive.places.starts,report['inputs'])
            if stats!=report['summary']['turnarounds']:
                self.turn_checks=None
                raise ValueError('Changed turnaround totals')
            self.turn_context=stats
        origin=self.archive.places.starts[index]
        local=float(origin['route_m'])<=0.
        entry=self.turn_checks[index]
        return dict(**entry,already_at_goal=local,coverage=self.turn_context,
                    limits='Short divided-road reversals at covered intersections only. '
                           'An unconfirmed reversal is not proof of a prohibited manoeuvre.')

    def load_markings(self):
        self.archive.verify()
        from pilot_pocket_records import verify as verify_pockets
        from pilot_curb_records import verify as verify_curbs
        from pilot_stop_records import verify as verify_stops
        inputs=load(self.data/'Report.json')['inputs']
        from pilot_width_records import verify as verify_widths
        self.widths=verify_widths(self.data)
        self.link_reviews={}
        book=load(self.data/'Restriping.json')
        from pilot_width_records import MERGE,DONGNAM
        from pilot_uicheon_records import CURRENT
        for section,heading in ((MERGE,'parallel'),(DONGNAM,'dongnam'),(CURRENT,'uicheon')):
            if heading not in book:
                continue
            audit=book[heading]
            if heading=='parallel':
                match,=[c for c in audit['cases'] if c['decision']=='restore']
                explanation=match['reason']
                geometry=audit['surveyed']
                tiles=match['vworld_zxy']
            elif heading=='uicheon':
                explanation=audit['scope']
                geometry=dict(length_m=audit['original_m'],forward='1090001004',returning='1090000904',
                              per_direction=2,source_marks=audit['codes'],
                              paired_sections=sum(len(r['pairs']) for r in audit['links']),
                              painted_sections=sum(len(r['paint']) for r in audit['links']))
                tiles=[list(map(int,audit['aerial_tile'].split('/')))]
            else:
                explanation=audit['basis']
                geometry=dict(length_m=audit['length_m'],approaches=audit['comparisons'],
                              crossing_records=audit['crossings'])
                tiles=audit['imagery']
            for k in section['edges']:
                self.link_reviews[k]=dict(previous_lanes=section['old'],through_lanes=section['target'],
                    width_m=section['estimated_width_m'],basis=section['basis'],
                    assessment=explanation,section_m=geometry['length_m'],national=geometry,
                    source='https://www.its.go.kr/opendata/opendataList?service=nodelink',
                    vworld_zxy=tiles,note='Width and lane spacing are modeled. Historical imagery may differ from current conditions.')
        self.pockets=verify_pockets(self.data,inputs)
        self.curbs=verify_curbs(self.data,inputs)
        from pilot_split_records import verify as verify_splits, describe
        self.splits={k:describe(k,row) for k,row in verify_splits(self.data,inputs).items()}
        self.coach_curves=verify_stops(self.data,inputs)
        self.paint,self.bins,self.sources = verify_markings(
            self.data,load(self.data/'Report.json')['inputs'])

    def through_width(self,edge):
        if self.paint is None:
            self.load_markings()
        if edge in self.link_reviews:
            return self.link_reviews[edge]
        record=self.widths.get(edge)
        if record is None:return None
        obs,=[v for v in record['observations']if any(j==edge for j,a,b in v['arcs'])]
        lines={shape for _,cross in obs['paired'] for _,_,_,shape in cross}
        return dict(previous_lanes=record['old'],through_lanes=record['target'],
                    width_m=record['estimated_width_m'],basis=record['basis'],assessment=record['note'],
                    section_m=obs['length_m'],sections_checked=obs['cells'],paired=len(obs['paired']),
                    nearby_separator_samples=len(obs['separators']),shapes=sorted(lines),
                    source='https://data.seoul.go.kr/dataList/OA-15537/S/1/datasetView.do',
                    note='Modelled through width excludes optional turn lanes, parking and shoulders. '
                         'Older markings and visual checks can disagree with the national lane count. '
                         'A short segment may only be supported by the adjoining measurements.')

    def signal_reference(self,edge):
        if self.holds is None:
            from pilot_gate_records import bar_methods
            self.archive.verify()
            manifest=self.data/'Report.json'
            inputs=load(manifest)['inputs'] if manifest.exists() else None
            locations={}
            ledger,_=bar_methods(self.data,inputs,walk_locations=locations)
            locations.update({r['edge']:r for r in load(self.data/'LaneEnds.json')['additional']})
            locations.update({int(r['edge']):r for r in rows(self.data/'StopLines.csv')})
            from pilot_client import DEGREES_X,DEGREES_Y
            for i,r in locations.items():
                info=ledger[i]
                info['pin']=dict(lat=round(37.574-float(r['south'])/DEGREES_Y,7),
                                 lon=round(126.977+float(r['east'])/DEGREES_X,7))
                info['way']=int(r['osm_way'])
                if 'a058_row' in r:
                    info['paint_row']=int(r['a058_row'])
                if 'site' in r:
                    info['lane_site']=r['site']
                    info['approach_lanes']=r['lanes']
                    if 'paint_match' in r:info['paint_row']=r['paint_match']['mark']
                    if r.get('curved'):info['curved_approach']=True
            from pilot_walk_clocks import verify as check_clocks
            for approach,clock in check_clocks(self.data,inputs).items():
                if approach not in ledger:
                    raise ValueError(f'Missing vehicle hold for crossing at edge {approach}')
                if ledger[approach]['group']!=clock['group']:
                    raise ValueError('Crossing assigned to a different signal')
                ledger[approach]['pedestrian_clock']={
                    **clock,
                    'scope':'Fallback timing only. The phase is a simulation index. '
                            'Observed phases and crossing occupancy take priority.'
                }
            self.holds=ledger
        return self.holds.get(edge)

    def signal_approach(self,edge):
        """Include approaches used by cross traffic off the surveyed routes."""
        selected=self.signal_reference(edge)
        if selected is None:
            raise ValueError('This directed edge has no signal approach in the road catalog.')
        related=sorted(k for k,item in self.holds.items() if k!=edge and item['group']==selected['group'])
        return dict(edge=edge,**selected,other_approaches=related,
                    basis='Nominal stopping position measured upstream from the model junction. '
                          'Only the paint method uses a recorded stop stripe. A signal group can span multiple nodes. '
                          'Use get_traffic_lights for the current game state.')

    def markings(self, edge, start=0, limit=15):
        if self.paint is None:
            self.load_markings()
        road = self.archive.evidence(edge)
        if road is None:
            raise ValueError('Select a directed road in the archived Yonsei routes using inspect_route.')
        ax,ay,bx,by = (float(road[k]) for k in ('start_x','start_y','end_x','end_y'))
        length = math.hypot(bx-ax,by-ay)
        if length<.01:
            raise ValueError('Road has no measurable baseline')
        ux,uy = (bx-ax)/length,(by-ay)/length
        def projection(x,y):
            dx,dy = x-ax,y-ay
            s = min(length,max(0.,ux*dx+uy*dy))
            return dict(along_m=round(s,2),right_m=round(ux*dy-uy*dx,2),
                        distance_to_segment_m=round(math.hypot(dx-ux*s,dy-uy*s),2))
        details = []
        for r in self.paint.get(edge,()):
            if r['way']!=road['osm_way']:
                raise ValueError('Arrow belongs to a different road')
            mask = int(r['signed_mask'])
            moves = [m for j,m in enumerate(('straight','left','right','uturn')) if abs(mask)&(1<<j)]
            point = projection(float(r['x']),float(r['y']))
            details.append(dict(**point,type='projected_paint',id=r['id'],code=r['code'],
                                treatment='prohibition' if mask<0 else 'direction',movements=moves,
                                modeled_lane=int(r['lane']),source_xy_m=[float(r['source_x']),float(r['source_y'])],
                                modeled_xy_m=[float(r['x']),float(r['y'])],shift_m=float(r['shift_m']),
                                angle_error_deg=float(r['angle_error_deg'])))
        radius = min(25.,max(10.,float(road['width_m'])*.5+5.))
        def cells(a,b):
            return range(math.floor((min(a,b)-radius)/64),math.floor((max(a,b)+radius)/64)+1)
        for i in cells(ax,bx):
            for j in cells(ay,by):
                for r in self.bins.get((i,j),()):
                    x,y = float(r['east']),float(r['south'])
                    near = projection(x,y)
                    if near['distance_to_segment_m']<=radius:
                        details.append(dict(**near,type='nearby_sign',id=r['id'],code=r['code'],
                                            source_xy_m=[x,y],description=r['meaning'],
                                            direction_raw=r['direction_raw'] or None))
        details.sort(key=lambda k:(k['along_m'],k['type'],k['id']))
        import pilot_corridor_records as corridor
        if self.registered is None:
            from pilot_street_records import updates
            inputs=load(self.data/'Report.json')['inputs']
            self.registered=updates(self.data,inputs)
            self.choices=corridor.alternatives(self.data,inputs)
        if self.turnback_index is None:
            turnback_index={}
            turn_fits={}
            if (self.data/'Tangents.json').exists():
                turn_fits={v['edges'][0]:v for v in load(self.data/'Tangents.json')}
            if (self.data/'Turnbacks.json').exists():
                from pilot_turn_records import confirmed
                _,pairs=confirmed(self.data,load(self.data/'Rules.json'))
                for case in pairs:
                    for k in case['edges']:
                        turnback_index.setdefault(k,[]).append(case)
            self.turnback_index,self.turn_fits=turnback_index,turn_fits
        self.load_advice()
        overhead=self.crossings(edge=edge)
        trims=self.building_changes(edge=edge,limit=4)
        model=self.signal_reference(edge)
        group=road.get('signal_group')
        if (group not in (None,'')) != bool(model) or (model and int(group)!=model['group']):
            raise ValueError('Inconsistent approach')
        signal=None
        if model:
            signal=dict(**model,painted_line=road.get('stop_mark') if road.get('stop_mark')!='' else None,
                        lane_end_estimate=road.get('estimated_site') if road.get('estimated_site')!='' else None,
                        basis='Nominal setback from the signal node along the road. Paint, lane ends and crosswalk setback estimates '
                              'require the listed upstream edge. The fallback applies on other approaches. '
                              'Acute forks use modeled turning space without a matching registered line.')
        return dict(edge=edge,way=road['osm_way'],name=road['road'],sources=self.sources,
                    width_review=self.through_width(edge),
                    registered_vertices=self.registered.get(edge,[]),
                    through_option=corridor.describe(self.choices.get(edge)),
                    turn_options=self.advice.get(edge,{}),
                    signal=signal or dict(group=None,painted_line=None,lane_end_estimate=None,
                                          setback_m=None,method=None),
                    overhead=overhead['items'],overhead_total=overhead['total'],overhead_next=overhead['next'],
                    stop_line_profile=self.pockets.get(edge),
                    corner_fit=self.turn_fits.get(edge),
                    turnaround_preferences=self.turnback_index.get(edge,[]),
                    curb_profile=self.curbs.get(edge),
                    lane_split=self.splits.get(edge),
                    bus_stop_alignment=[row for row in self.coach_curves
                                        if row['edge'] in self.curbs.get(edge,{}).get('edges',[])],
                    adjusted_footprints=trims['items'],adjusted_footprints_total=trims['total'],
                    adjusted_footprints_next=trims['next'],
                    length_m=round(length,2),sign_search_radius_m=radius,total=len(details),start=start,
                    next=start+limit if start+limit<len(details) else None,items=details[start:start+limit],
                    limits='Paint is fitted to an in-game lane. A nearby sign may apply to an intersecting, opposite or elevated road. A match or absence alone does not determine legality.')
