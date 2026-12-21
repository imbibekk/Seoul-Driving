"""Aggregate recorded Yonsei drives by origin, including untested traffic starts."""
import math
from collections import defaultdict
from statistics import median

from pilot_client import district_key, normalize, rows


def select(origin, group, district, line):
    return ((not group or group == origin['type']) and
            (not district or district == (district_key(origin['district']) or 'outside')) and
            (not line or line == normalize(origin['line'])))


def check(pin, drive, i):
    if (int(drive['index']) != i or any(drive[k] != pin[k]
            for k in ('id','type','line','name','outside','district'))):
        raise ValueError('Journey is paired with the wrong starting point')
    def count(field):
        value=drive.get(field)
        if not isinstance(value,str) or not value.isascii() or not value.isdecimal() or len(value)>18:
            raise ValueError(f'Invalid {field} for {pin["id"]}')
        return int(value)
    attempts=count('traffic_attempts')
    clean=count('traffic_clean')
    arrivals=count('traffic_arrived')
    count('interventions')
    offset=float(drive['start_gap_m'])
    if (not 0 <= clean <= arrivals <= attempts or not math.isfinite(offset) or offset < 0
            or (drive['result']=='local') != (pin['id']=='start-yonsei')
            or (drive['result']=='local' and attempts)):
        raise ValueError('Inconsistent observations for '+pin['id'])


def totals(items):
    offsets=[float(d['start_gap_m']) for d in items]
    moving=[d for d in items if int(d['traffic_attempts'])]
    local=sum(d['result']=='local' for d in items)
    reached=sum(d['result']=='arrived' for d in items)
    clean=sum(int(d['traffic_clean'])==int(d['traffic_attempts']) for d in moving)
    return dict(starts=len(items),distinct_names=len({d['name'] for d in items}),
                arrived=reached,at_gate=local,other_static=len(items)-reached-local,
                with_intervention=sum(int(d['interventions'])>0 for d in items),
                traffic_tested=len(moving),traffic_all_clean=clean,
                traffic_needs_review=len(moving)-clean,traffic_missing=len(items)-len(moving)-local,
                outside_city=sum(int(d['outside']) for d in items),
                offset_over_150m=sum(x>150 for x in offsets),
                median_offset_m=round(median(offsets),2) if offsets else None,
                max_offset_m=max(offsets,default=None))


def coverage(archive,group='',district='',line='',limit=5):
    """Each source id is one start, regardless of the number of traffic runs."""
    archive.verify()
    pins=archive.places.items
    if archive.coverage_rows is None:
        drives=rows('Drives.csv')
        if not drives or len(drives)!=len(pins):
            raise ValueError('A complete drive archive is required')
        for i,(pin,drive) in enumerate(zip(pins,drives)):
            check(pin,drive,i)
        archive.ensure_current()
        # Keep only the fields needed on subsequent calls. verify() also
        # checks the file versions on cache hits.
        keep=('id','type','line','name','outside','district','result','interventions',
              'start_gap_m','traffic_attempts','traffic_arrived','traffic_clean')
        archive.coverage_rows=[{k:item[k] for k in keep} for item in drives]
    drives=archive.coverage_rows
    region=district_key(district)
    service=normalize(line)
    selected=[]
    regions=defaultdict(list)
    by_group=defaultdict(list)
    for pin,drive in zip(pins,drives):
        if select(pin,group,region,service):
            selected.append(drive)
            regions[pin['district'] or 'outside'].append(drive)
            by_group[pin['type']].append(drive)
    def sample(d):
        return dict(id=d['id'],name=d['name'],district=d['district'],line=d['line'],
                    outside=bool(int(d['outside'])),offset_m=float(d['start_gap_m']),
                    static=d['result'],traffic_attempts=int(d['traffic_attempts']),
                    clean_attempts=int(d['traffic_clean']))
    def needs_attention(d):
        return (d['result'] not in ('local','arrived') or int(d['interventions']) or
                int(d['traffic_attempts'])!=int(d['traffic_clean']) or
                (d['result']!='local' and not int(d['traffic_attempts'])))
    far=sorted(selected,key=lambda d:-float(d['start_gap_m']))
    return dict(destination='start-yonsei',counts=totals(selected),
                districts={k:totals(v) for k,v in sorted(regions.items())},
                groups={k:totals(v) for k,v in sorted(by_group.items())},
                review=[sample(d) for d in selected if needs_attention(d)][:limit],
                largest_offsets=[sample(d) for d in far[:limit]],
                note='Counts are by starting record. Use rail for official in-city station and line records. '
                     'Transfers may share a name. Distances are from the source pin to the in-game road start. '
                     'Traffic counts require all recorded attempts to be clean. The gate itself needs no drive.')

