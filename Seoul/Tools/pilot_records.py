"""Cross-check drive measurements, vertical profiles and road references offline."""
from __future__ import annotations
from collections import Counter
import csv
import hashlib
import json


# MetroDriver::surface returns the road elevation plus this wheel datum.
WHEEL_DATUM_M = 0.137


def load(path):
    return json.loads(path.read_bytes())


def sha(path):
    h=hashlib.sha256()
    with path.open("rb") as f:
        for part in iter(lambda:f.read(1024*1024),b''):
            h.update(part)
    return h.hexdigest()


def rows(path):
    with path.open(encoding='utf-8-sig',newline='') as stream:
        yield from csv.DictReader(stream)


def verify_lanes(data,comparison,inputs=None):
    from pilot_layer_records import verify as verify_layers
    verify_layers(data,inputs)
    lanes=load(data/'LaneAudit.json')
    if (lanes['evidence']!=comparison['sha256'] or lanes['segments']!=comparison['edges']
            or lanes['graph']!=load(data/'Rules.json')['graph_sha256']
            or (inputs and lanes['lanes_sha']!=inputs['Content/Metro/PilotLanes.bin'])
            or lanes['restripe_sha']!=sha(data/'Restriping.json')
            or lanes['lanes_sha']!=load(data/'Restriping.json')['after_sha']
            or lanes['files']['LaneAudit.csv']!=sha(data/'LaneAudit.csv')):
        raise ValueError('Lane evidence differs from the selected routes')
    return lanes


def lane_rows(data,expected):
    """Reject a lane report reordered onto another road, even if counts match."""
    from pilot_width_records import verify as verify_widths
    measured_widths=verify_widths(data)
    statuses=Counter()
    corrected=0
    for r,v in zip(rows(data/'Evidence.csv'),rows(data/'LaneAudit.csv'),strict=True):
        if (r['edge']!=v['edge'] or r['osm_way']!=v['osm_way'] or r['lanes']!=v['modeled_lanes']
                or int(v['one_way'])!=bool(int(r['flags'])&8)):
            raise ValueError(f'Lane registration mismatch at edge {r["edge"]}')
        section=measured_widths.get(int(v['edge']))
        if section and (v['lane_basis']!=section['basis'] or int(v['previous_lanes'])!=section['old']
                        or int(v['modeled_lanes'])!=2 or abs(float(r['width_m'])-6.4)>.002
                        or int(r['osm_way'])!=section['way']):
            raise ValueError('Through lane survey disagrees with road evidence')
        statuses[v['lane_status']]+=1
        corrected+=int(bool(v['lane_basis']))
        yield r,v
    if dict(statuses)!=expected['by_status'] or corrected!=expected['adjusted_edges']:
        raise ValueError('Incomplete lane comparison')


def verify_samples(data,out,report,comparison,deep=False):
    xy=load(out/'Positions.json')
    z=load(out/'Levels.json')
    if (xy['measurements']!=z['measurements'] or xy['samples']!=z['samples']
            or xy['count']!=z['count'] or z['graph']!=load(data/'Rules.json')['graph_sha256']):
        raise ValueError('Vertical and horizontal surveys use different samples')
    for meta,keys in ((xy,['Positions.csv','Tracks.z','Deviations.csv']),
                      (z,['Levels.csv','LevelExceptions.csv'])):
        if (meta['partial'] or meta['evidence']!=comparison['sha256'] or meta['starts']!=sha(data/'Starts.csv')
                or (report and meta['inputs']!=report['inputs'])):
            raise ValueError('Incomplete or stale car measurements')
        for key in keys:
            if (deep or key in ('Positions.csv','Levels.csv')) and sha(out/key)!=meta['files'][key]:
                raise ValueError('Changed '+key)
    if deep:
        count=samples=0
        for start,a,b in zip(rows(data/'Starts.csv'),rows(out/'Positions.csv'),rows(out/'Levels.csv'),strict=True):
            if (a['samples']!=b['samples'] or a['index']!=b['index'] or int(a['index'])!=count or
                    start['id']!=a['id'] or a['id']!=b['id']):
                raise ValueError(f'Wrong position or grade summary at {count}')
            count+=1
            samples+=int(a['samples'])
        if count!=z['count'] or samples!=z['samples']:
            raise ValueError('Incorrect number of position samples')
    return xy,z
