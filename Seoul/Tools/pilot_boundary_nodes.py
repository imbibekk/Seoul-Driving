"""Read raw OSM junction IDs along the Doksan/Anyangcheon access corridor."""
import argparse
import hashlib
import json
from pathlib import Path
import osmium
from pilot_osm import xy


class Crossings(osmium.SimpleHandler):
    def __init__(self):
        super().__init__()
        self.ways = {}

    def way(self, way):
        if not way.tags.get('highway'):
            return
        positions = []
        for node in way.nodes:
            if not node.location.valid():
                return
            loc = node.location
            if 126.879<loc.lon<126.906 and 37.447<loc.lat<37.466:
                positions.append((node.ref,*xy(loc)))
        if positions:
            self.ways[way.id] = positions


if __name__=='__main__':
    p = argparse.ArgumentParser()
    p.add_argument('pbf', type=Path)
    p.add_argument('cache', type=Path)
    a = p.parse_args()
    with a.pbf.open('rb') as raw:
        if hashlib.file_digest(raw,'sha256').hexdigest() != json.loads((a.cache/'tags.json').read_bytes())['pbf_sha256']:
            raise ValueError('The junction IDs and road rules must use the same OSM extract')
    matched = Crossings()
    matched.apply_file(str(a.pbf),locations=True)
    (a.cache/'boundary-nodes.json').write_text(json.dumps(matched.ways,separators=(',',':')))
    print(len(matched.ways),'ways around the city line')
