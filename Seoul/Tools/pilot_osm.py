"""Extract the road rules and rail points from the same unsimplified OSM extract as the game.
Run with pyosmium. No API credentials or network access required.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path

import osmium

EAST = 111320 * math.cos(math.radians(37.574))


def xy(p):
    return [round((p.lon - 126.977) * EAST, 3), round((37.574 - p.lat) * 111320, 3)]


def restriction(tags):
    return next((tags[key] for key in ("motorcar", "motor_vehicle", "vehicle", "access") if key in tags), "")


class Rules(osmium.SimpleHandler):
    def __init__(self, output, ids=None):
        self.ids = ids
        super().__init__()
        self.output = output
        self.turns = []
        self.stations = []
        self.barriers = {}
        self.exits = {}
        self.nodes_needed = set()

    def node(self, node):
        t = node.tags
        if "railway" in t:
            if t["railway"] in ("station", "halt") and "name" in t:
                self.stations.append([node.id, t["name"], t.get("name:en", ""), xy(node.location),
                                      t.get("station", ""), t.get("operator", ""), t.get("ref", "")])
            if t["railway"] == "subway_entrance":
                self.exits[node.id] = [xy(node.location), t.get("ref", "")]
        if "barrier" in t:
            key = restriction(t)
            if key in {"private", "no", "permit"} or (
                not key and t["barrier"] in {"bollard", "block", "jersey_barrier", "cycle_barrier", "sump_buster", "bus_trap", "wall", "fence"}
            ):
                self.barriers[node.id] = [xy(node.location), t["barrier"], key, []]

    def way(self, way):
        t = way.tags
        if "highway" not in t or len(way.nodes) < 2:
            return
        if t["highway"] in ("footway", "path", "cycleway", "steps", "pedestrian", "bridleway"):
            return
        for n in way.nodes:
            if n.ref in self.barriers:
                self.barriers[n.ref][3].append(way.id)
        keys = ("highway", "name", "name:en", "lanes", "maxspeed", "junction", "oneway", "oneway:motor_vehicle",
                "oneway:motorcar", "bridge", "tunnel", "layer", "service", "access:conditional", "motor_vehicle:conditional")
        meta = {k: t[k] for k in keys if k in t}
        meta["car"] = restriction(t)
        pts = [xy(n.location) for n in way.nodes if n.location.valid()]
        if len(pts) >= 2:
            if self.ids is not None:
                refs = [n.ref for n in way.nodes if n.location.valid()]
                self.ids.write(json.dumps([way.id, refs], separators=(",", ":"))+"\n")
            self.output.write(json.dumps([way.id, meta, pts], ensure_ascii=False, separators=(",", ":")) + "\n")

    def relation(self, rel):
        t = rel.tags
        if t.get("type") != "restriction":
            return
        rule = t.get("restriction:motorcar", t.get("restriction:motor_vehicle", t.get("restriction", "")))
        members = [[m.role, m.type, m.ref] for m in rel.members]
        self.turns.append([rel.id, rule, members, t.get("except", ""), t.get("restriction:conditional", "")])
        self.nodes_needed.update(ref for role, kind, ref in members if role == "via" and kind == "n")


class Via(osmium.SimpleHandler):
    def __init__(self, needed):
        super().__init__()
        self.needed = needed
        self.points = {}

    def node(self, node):
        if node.id in self.needed:
            self.points[node.id] = xy(node.location)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("pbf", type=Path)
    p.add_argument("cache", type=Path)
    args = p.parse_args()
    args.cache.mkdir(exist_ok=True, parents=True)
    with (args.cache / "ways.jsonl").open("w") as output, (args.cache / "refs.jsonl").open("w") as ids:
        db = Rules(output, ids)
        db.apply_file(str(args.pbf), locations=True)
    via = Via(db.nodes_needed)
    via.apply_file(str(args.pbf))
    with args.pbf.open("rb") as raw:
        digest = hashlib.file_digest(raw, "sha256").hexdigest()
    out = dict(pbf_sha256=digest, stations=db.stations, entrances=db.exits, turns=db.turns, via=via.points,
               barriers={k: v for k, v in db.barriers.items() if v[-1]})
    (args.cache / "tags.json").write_text(json.dumps(out, ensure_ascii=False, separators=(",", ":")))
    print({k: len(v) for k, v in out.items() if isinstance(v, (dict, list))})


if __name__ == "__main__":
    main()
