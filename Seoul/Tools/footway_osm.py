"""Extract local paths and explicit access tags from a Seoul OSM PBF, via pyosmium.
Data © OpenStreetMap contributors under ODbL 1.0. This step needs no API keys.
"""
import collections
import hashlib
import json
import math
import sys
from pathlib import Path

import osmium

ORIGIN = (126.977, 37.574)
SCALE = (111320 * math.cos(math.radians(ORIGIN[1])), -111320)
KEYS = set("""highway sidewalk sidewalk:left sidewalk:right sidewalk:both footway foot
access barrier natural railway public_transport area:highway crossing crossing:island
bridge tunnel layer level indoor covered area route service cycleway landuse surface
width width:sidewalk lanes oneway name kerb pedestrian plaza construction""".split())


def extract(source, target):
    target.mkdir(exist_ok=True, parents=True)
    counts = collections.Counter()
    with osmium.io.Reader(str(source)) as data:
        timestamp = data.header().get('osmosis_replication_timestamp')
    objects = osmium.FileProcessor(str(source)).with_locations('flex_mem').with_filter(
        osmium.filter.KeyFilter('highway', 'public_transport', 'railway', 'barrier',
                                'area:highway', 'natural', 'landuse'))
    with (target/'footways.jsonl').open('w', encoding='utf8') as out:
        for obj in objects:
            if obj.is_relation():
                continue
            tags = {k:v for k,v in obj.tags if k in KEYS}
            if obj.is_node():
                if tags.get('highway') not in ('crossing','bus_stop','traffic_island') and \
                        tags.get('public_transport') != 'platform' and tags.get('natural') != 'tree':
                    continue
                points = [obj.location]
                ref = -obj.id
            else:
                if not obj.nodes or not all(q.location.valid() for q in obj.nodes):
                    continue
                points = [q.location for q in obj.nodes]
                ref = obj.id
            xy = [[round((p.lon-ORIGIN[0])*SCALE[0],3), round((p.lat-ORIGIN[1])*SCALE[1],3)] for p in points]
            if not any(-23750 < x < 21500 and -16900 < y < 17500 for x,y in xy):
                continue
            item = [ref,tags,xy]
            out.write(json.dumps(item,ensure_ascii=False,separators=(',',':'))+'\n')
            counts[tags.get('highway') or 'other'] += 1
    with source.open('rb') as f:
        meta = dict(source=source.name,as_of=timestamp,sha256=hashlib.file_digest(f,'sha256').hexdigest(),
                    counts=counts)
    (target/'footways-osm.json').write_text(json.dumps(meta,indent=2,sort_keys=True)+'\n')
    print(timestamp, sum(counts.values()), counts.most_common(10))


if __name__ == '__main__':
    extract(*map(Path,sys.argv[1:]))
