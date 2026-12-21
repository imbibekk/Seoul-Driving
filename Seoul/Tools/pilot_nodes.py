"""Record OSM node identity at public underpasses and their neighboring roads."""
import argparse
import json
from pathlib import Path
import osmium
from pilot_osm import xy


class Portals(osmium.SimpleHandler):
    def __init__(self, portal_ways, include):
        super().__init__()
        self.portal_ways = portal_ways
        self.include = include
        self.pins = {}
        self.used = {}
        self.links = {}

    def way(self, w):
        if w.id in self.include and w.tags.get('highway','').endswith('_link'):
            fields = ('width','width:carriageway','maxwidth','maxwidth:physical','lanes','lanes:forward',
                      'oneway','maxheight','motorcar','bicycle','vehicle','access')
            self.links[w.id] = [[n.ref for n in w.nodes], {k:w.tags[k] for k in fields if k in w.tags}]
            for ref in w.nodes:
                self.pins[ref.ref] = xy(ref.location)
        if w.id in self.portal_ways:
            for ref in (w.nodes[0], w.nodes[-1]):
                self.pins[ref.ref] = xy(ref.location)
        if w.id in self.include:
            self.used[w.id] = [n.ref for n in w.nodes]


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache', type=Path)
    p.add_argument('pbf', type=Path)
    args = p.parse_args()
    tubes, highway = set(), set()
    for row in (args.cache/'ways.jsonl').open():
        way, tags, shape = json.loads(row)
        if tags.get('tunnel') == 'yes':
            tubes.add(way)
        highway.add(way)
    job = Portals(tubes, highway)
    job.apply_file(str(args.pbf), locations=True)
    adjacency = {node: [] for node in job.pins}
    for way, nodes in job.used.items():
        for i, node in enumerate(nodes):
            if node in adjacency:
                adjacency[node].append((way, i))
    (args.cache/'ramp_nodes.json').write_text(json.dumps(job.links,separators=(',',':')))
    (args.cache/'portals.json').write_text(json.dumps(
        [[k, job.pins[k], v] for k,v in adjacency.items()], separators=(',',':')))
    print(len(job.used), 'roads,', len(adjacency), 'portal nodes')
