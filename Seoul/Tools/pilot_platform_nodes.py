"""Extract mapped bus platforms from the same original Seoul OSM PBF as driving."""
import argparse
import hashlib
import json
from pathlib import Path
import osmium
from pilot_osm import xy


class Platforms(osmium.SimpleHandler):
    def __init__(self):
        super().__init__()
        self.rows = []

    def way(self, way):
        t = way.tags
        if not (t.get('public_transport')=='platform' or t.get('highway')=='platform' or
                (t.get('amenity')=='shelter' and (t.get('shelter_type')=='public_transport' or t.get('bus')=='yes'))):
            return
        if t.get('railway') or t.get('train')=='yes':
            return
        if len(way.nodes)<2 or not all(p.location.valid() for p in way.nodes):
            return
        self.rows.append([way.id,{k:v for k,v in t if k in ('name','ref','bus','highway','public_transport','shelter_type')},
                          [xy(p.location) for p in way.nodes]])


if __name__=='__main__':
    p = argparse.ArgumentParser()
    p.add_argument('pbf',type=Path)
    p.add_argument('cache',type=Path)
    args = p.parse_args()
    with args.pbf.open('rb') as raw:
        if hashlib.file_digest(raw,'sha256').hexdigest()!=json.loads((args.cache/'tags.json').read_bytes())['pbf_sha256']:
            raise ValueError('PBF source mismatch')
    db = Platforms()
    db.apply_file(str(args.pbf),locations=True)
    (args.cache/'osm-platform-ways.json').write_text(json.dumps(db.rows,ensure_ascii=False,separators=(',',':')))
    print(len(db.rows),'OSM bus platforms or shelters')
