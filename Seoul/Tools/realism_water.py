"""Cross-check occupied pixels, open stream axes and river columns.

Supply the atlas-cache directory and the Seoul.osm.pbf snapshot used by
the platform survey. A discrepancy is a review candidate, never an automatic
removal. A raster alone cannot distinguish a station roof from a shop.
"""

import argparse
import hashlib
import json
import math
import zlib
from functools import lru_cache
from pathlib import Path

import numpy as np
import osmium
import shapely as g
from realism_platforms import BASE, PBF_HASH, SOURCE, profile


def extract(pbf):
    assert hashlib.sha256(pbf.read_bytes()).hexdigest() == PBF_HASH
    ways = (
        osmium.FileProcessor(pbf)
        .with_locations("flex_mem")
        .with_filter(osmium.filter.EntityFilter(osmium.osm.WAY))
        .with_filter(osmium.filter.KeyFilter("waterway", "highway"))
    )
    sx = 111320 * math.cos(math.radians(37.574))
    channels, paths = {}, {}
    for way in ways:
        t = way.tags
        water = t.get("waterway") in ("river", "canal", "stream")
        trail = t.get("highway") in ("path", "steps", "footway", "cycleway")
        if not water and not trail:
            continue
        if water and (
            any(
                k in t
                for k in (
                    "tunnel",
                    "covered",
                    "culvert",
                    "intermittent",
                    "underground",
                    "location",
                )
            )
            or t.get("layer", "").startswith("-")
        ):
            continue
        pts = [
            (round(sx * (n.lon - 126.977), 2), round(111320 * (37.574 - n.lat), 2))
            for n in way.nodes
            if n.location.valid()
        ]
        if len(pts) <= 1:
            continue
        if water:
            channels[way.id] = g.LineString(pts)
        if trail:
            paths[way.id] = g.LineString(pts)
    return channels, paths


@lru_cache(maxsize=12)
def wet_grid(tile):
    data = (BASE / "Content/Metro/Ground" / (tile + ".bin")).read_bytes()
    return (
        np.frombuffer(zlib.decompress(data[4:]), np.uint8).reshape(1024, 1024, 4)[
            :, :, 1
        ]
        > 0
    )


def wet(polygon):
    # Sample the same 1 m texture lattice as the game. The 12 m boundary
    # overlap occupies the outside of each 1024 x 1024 texture.
    lo, top, hi, bottom = polygon.bounds
    count = 0
    for tx in range(math.floor(lo / 1000), math.floor(hi / 1000) + 1):
        for ty in range(math.floor(top / 1000), math.floor(bottom / 1000) + 1):
            key = f"{tx}_{ty}"
            x, y = tx * 1000, ty * 1000
            east = np.arange(max(math.floor(lo), x), min(math.ceil(hi), x + 1000))
            south = np.arange(max(math.floor(top), y), min(math.ceil(bottom), y + 1000))
            if len(east) == 0 or len(south) == 0:
                continue
            mask = wet_grid(key)[np.ix_(south - y + 12, east - x + 12)]
            i, j = np.nonzero(mask)
            count += np.count_nonzero(
                g.contains_xy(polygon, east[j] + 0.5, south[i] + 0.5)
            )
    return count


def footprints(root, channels):
    raw = root / "blocks.jsonl"
    pin = json.loads((BASE / "Reference/Pilot/Footprints.json").read_text())
    with raw.open("rb") as f:
        assert hashlib.file_digest(f, "sha256").hexdigest() == pin["blocks_sha256"]
    axes = list(channels.values())
    ids = list(channels)
    tree = g.STRtree(axes)
    cases = set()

    def batch(rows):
        coords = np.array([p for row in rows for p in row[9]])
        ring = np.repeat(np.arange(len(rows)), [len(row[9]) for row in rows])
        simple = g.polygons(g.linearrings(coords, indices=ring))
        found = 0
        for j, i in zip(*tree.query(simple, predicate="intersects")):
            row = rows[j]
            tile, serial, identity = row[:3]
            polygon = g.Polygon(row[9], row[10])
            if not polygon.is_valid:
                polygon = g.make_valid(polygon)
            length = axes[i].intersection(polygon).length
            if length < 0.1:
                continue
            found += 1
            pixels = wet(polygon)
            if pixels:
                if tile == "2_0":
                    assert row[4] == 5 and row[8] == "roof"
                cases.add((tile, serial, identity, ids[i]))
                print(
                    "Review",
                    tile,
                    serial,
                    identity,
                    ids[i],
                    round(length, 2),
                    "m",
                    pixels,
                    "wet cells",
                )
        return found

    count, crossings = 0, 0
    rows = []
    with raw.open() as f:
        for line in f:
            rows.append(json.loads(line))
            count += 1
            if len(rows) == 16000:
                crossings += batch(rows)
                rows = []
    if rows:
        crossings += batch(rows)
    print(count, "footprints", crossings, "stream overlaps", len(cases), "also wet")
    assert count == 708822 and cases == {
        ("-6_9", 1595, "g14605-14", 389628717),
        ("-7_9", 2216, "g27984-12", 877773357),
        # The covered market bridge spans Cheonggyecheon. Its two roofs
        # are appropriate. Neither encodes a closed wall at ground level.
        ("2_0", 201, "w1552154898-0", 368276771),
        ("2_0", 202, "w1552154899-0", 368276771),
    }


def columns(paths):
    points, arc, stops = profile(1, json.loads(SOURCE.read_text()))
    trace = g.LineString(points[:, :2])
    tree = g.STRtree(list(paths.values()))
    for stop in stops[1:]:
        mid, half = stop[5:7]
        stations = mid + half * (2 * (np.arange(13) + 0.5) / 13 - 1) - arc[0]
        centre = g.get_coordinates(g.line_interpolate_point(trace, stations))

        def interp(s):
            return np.column_stack([np.interp(s + arc[0], arc, c) for c in points.T])

        delta = interp(stations + 5) - interp(stations - 5)
        cross = delta[:, [1, 0]] * [-1, 1] / np.linalg.norm(delta, axis=1)[:, None]
        posts = g.points(np.vstack([centre + side * 5.47 * cross for side in (-1, 1)]))
        _, dist = tree.query_nearest(posts, return_distance=True)
        print(
            stop[-1], len(posts), "piers, nearest path axis", round(dist.min(), 3), "m"
        )
        assert len(posts) == 26 and dist.min() > 3.5


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("atlas", type=Path)
    parser.add_argument("pbf", type=Path)
    args = parser.parse_args()
    channels, paths = extract(args.pbf)
    columns(paths)
    footprints(args.atlas, channels)
