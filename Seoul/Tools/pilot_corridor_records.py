"""Verify where the controller can use the adjacent through lane.

This file reads only the published manifests, road surveys and game data.
The two-member national link test is reproducible from pilot_corridors.py.
The points in ThroughLanes.csv are steering targets, never car positions.
"""
from __future__ import annotations

from collections import defaultdict
import math
import statistics
import struct
from pilot_records import load, rows, sha


def valid_section(item,allowed):
    edge=item['edge']
    cuts=item['cuts']
    align=item['inside_m']
    outer=item['original_m']
    if ('osm_lanes' not in item or item['osm_lanes'] not in ('4',None) or edge not in allowed or len(cuts)<7 or len(cuts)>10000 or not item['name'] or
            cuts[0][0]!=item['begin'] or cuts[-1][0]!=item['end'] or
            not 0<item['begin']<=item['end']-7.5 or item['end']>item['length_m'] or
            not 1.45<=align<=2. or abs(outer-3*align)>.0021 or
            statistics.median(r[6]for r in cuts)>outer+.0511):
        raise ValueError('Insufficient through lane observations')
    previous=None
    for s,a,c,b,left,mid,right,plus,x,minus,y in cuts:
        if (not all(math.isfinite(v)for v in (left,mid,right,x,y)) or
                not 0<s<=item['length_m'] or previous is not None and not 0<s-previous<=4.551 or
                min(a,c,b)<0 or c in (a,b) or plus==minus or not plus or not minus or
                not 2.499<=x-y<=16.001 or abs((x+y)*.5-mid)>1.251 or
                not y<=mid-.799 or not x>=mid+.799 or mid>-.749 or
                not align+.719<=right<=outer+.451 or
                not 5.199<=right-mid<=9.401 or not 5.199<=mid-left<=10.701):
            raise ValueError('Unsupported carriageway geometry at edge '+str(edge))
        previous=s


def alternatives(data, inputs):
    rules=load(data/'Rules.json')
    if not rules.get('stripe_choices') and not (data/'LaneChoices.json').exists():
        return {}
    pref=load(data/'LaneChoices.json')
    metro=data.parents[1]/'Content/Metro'
    profile=load(data/'LaneAudit.json')
    choices=pref['choices']
    allowed=pref['compatible']
    if (pref['edges']!=len(choices) or rules['stripe_choices']!=len(choices) or
            not choices or allowed!=sorted(set(allowed)) or
            pref['national']!=profile['its_source_sha'] or
            rules['graph_sha256']!=profile['graph'] or pref['graph']!=profile['graph'] or
            pref['register']!=sha(data/'CurrentLines.csv') or
            pref['markings']!=sha(data/'Markings.csv') or
            pref['clearance']!=inputs['Content/Metro/PilotTraffic.bin'] or
            pref['clearance']!=sha(metro/'PilotTraffic.bin') or
            rules['binary_sha256']!=inputs['Content/Metro/PilotRules.bin'] or
            rules['binary_sha256']!=sha(metro/'PilotRules.bin') or
            rules['stripe_sha256']!=sha(data/'LaneChoices.json') or
            rules['targets_sha256']!=sha(data/'ThroughLanes.csv')):
        raise ValueError('Through lane evidence belongs to another survey')
    encoded=bytearray(struct.pack('<II',len(allowed),len(choices)))
    masks=(metro/'PilotTraffic.bin').read_bytes()
    if len(masks)!=rules['edges']:
        raise ValueError('Incomplete road clearance data')
    for k in allowed:
        if not 0<=k<len(masks) or masks[k]&42:
            raise ValueError('Inner through lane blocked on '+str(k))
        encoded.extend(struct.pack('<I',k))
    permitted=set(allowed)
    for r in rows(data/'Markings.csv'):
        if int(r['edge']) in permitted and int(r['lane'])==1:
            bits=int(r['signed_mask'])
            if (bits<0 and (-bits)&1) or (bits>=0 and not bits&1):
                raise ValueError('Turn-only marking on through approach')
    results={}
    for item in choices:
        k=item['edge']
        if k in results:
            raise ValueError('Duplicate lane choice')
        valid_section(item,permitted)
        encoded.extend(struct.pack('<Iff',k,item['begin'],item['end']))
        results[k]=item
    rules_blob=(metro/'PilotRules.bin').read_bytes()
    prefix=b'PLR6'
    if rules.get('turnback_pairs') or (data/'Turnbacks.json').exists():
        from pilot_turn_records import confirmed
        turns,_=confirmed(data,rules)
        prefix=b'PLR7'
        encoded=turns+encoded
        if rules.get('fitted_turns') or (data/'Tangents.json').exists():
            from pilot_turn_records import tangent_bytes
            fits=load(data/'Tangents.json')
            if len(fits)!=rules['fitted_turns'] or sha(data/'Tangents.json')!=rules['fit_sha256']:
                raise ValueError('Changed corner fits')
            prefix=b'PLR8'
            encoded=tangent_bytes(fits)+encoded
    if rules.get('channels') or (data/'Channels.json').exists():
        from pilot_channel_records import validate_channels
        if prefix!=b'PLR8':
            raise ValueError('Incomplete street evidence')
        encoded+=validate_channels(data,rules,rules_blob)
        prefix=b'PLR9'
    if rules.get('left_preferences') or (data/'LeftTurns.json').exists():
        from pilot_channel_records import validate_left
        if prefix!=b'PLR9':
            raise ValueError('Missing turn channels')
        encoded+=validate_left(data,rules,rules_blob)
        prefix=b'PLRA'
    if not rules_blob.startswith(prefix) or not rules_blob.endswith(encoded):
        raise ValueError('Controller lane choices differ from the survey')
    return results


def applied(data, choices, count):
    visits=defaultdict(list)
    if not choices:
        return visits
    for row in rows(data/'ThroughLanes.csv'):
        i,k=int(row['index']),int(row['edge'])
        s,m,lateral=float(row['along_m']),float(row['shift_m']),float(row['near_m'])
        x,y=float(row['east']),float(row['south'])
        choice=choices.get(k)
        if (not choice or not 0<=i<count or not .25<=m<=5.2 or
                not choice['begin']-.551<=s<=choice['end']+.551 or
                not 0<lateral<choice['original_m'] or
                not abs(x)<=50000 or not abs(y)<=50000):
            raise ValueError('Invalid through-lane steering observation')
        visits[i].append(dict(edge=k,road=choice['name'],along_m=s,east_m=x,south_m=y,
                             steering_shift_m=m,distance_right_of_map_axis_m=lateral))
    if not visits:
        raise ValueError('No measured use of the alternatives')
    return visits


def verify_kinds(choices,sources):
    for item in choices.values():
        for _,a,c,b,*_ in item['cuts']:
            if (sources[c]['kind']!=1 or sources[a]['kind'] not in (7,9,10)
                    or sources[b]['kind'] not in (7,9,10)):
                raise ValueError('Wrong marking type in through-lane record')


def describe(item):
    if not item:
        return None
    cuts=item['cuts']
    return dict(confirmed_interval_m=[item['begin'],item['end']],
                nominal_outer_m=item['original_m'],nominal_inner_m=item['inside_m'],
                sections=len(cuts),national_link_pairs=sorted({(r[7],r[9])for r in cuts}),
                divider_shapes=sorted({r[2] for r in cuts}),
                basis='Two opposing national links with two lanes each and three Seoul road marks. '
                      'Use depends on approach length, direction and the next turn.')


def bind(cache, data, inputs):
    """Record the independently measured steering hints after plan corridors."""
    import json
    import shutil
    rules=load(data/'Rules.json')
    if not rules.get('stripe_choices'):
        raise ValueError('Build a surveyed lane table before exporting the comparisons.')
    shutil.copyfile(cache/'through.csv',data/'ThroughLanes.csv')
    rules['stripe_sha256']=sha(data/'LaneChoices.json')
    rules['targets_sha256']=sha(data/'ThroughLanes.csv')
    (data/'Rules.json').write_text(json.dumps(rules,indent=2,ensure_ascii=False)+'\n')
    choices=alternatives(data,inputs)
    visits=applied(data,choices,sum(1 for _ in rows(data/'Starts.csv')))
    print('Steering targets',len(choices),'used',len({v['edge']for vv in visits.values()for v in vv}),
          'journeys',len(visits),'sections',sum(map(len,visits.values())))


if __name__=='__main__':
    import argparse
    from pathlib import Path
    from pilot_survey import DATA, signature
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache',type=Path,help='Folder holding output of pilot_plan corridors')
    args=parser.parse_args()
    bind(args.cache,DATA,signature())
