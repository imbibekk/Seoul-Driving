"""Find OSM walking and cycling bridges dropped to water level by the atlas.

--check reproduces the compiled spans offline. --survey replays the wider
filter using the build inputs and pyosmium. Keep the candidates we pass over
in the report as well. Water pixels alone never authorize a new crossing.
"""

import argparse
import collections
import hashlib
import json
import math
import zlib
from functools import lru_cache
from pathlib import Path

import numpy as np
import shapely as g
from realism_platforms import BASE, PBF_HASH

REPORT = BASE / "Reference/Metro/WaterWalks.json"
OUT = BASE / "Source/Seoul/Private/MetroWaterData.inl"
ROADS_HASH = "2810b21b286dfa533b080d09bd1559025b87768c17c73970e3c7c0c94c870329"


@lru_cache(maxsize=12)
def water(key):
    data = (BASE / f"Content/Metro/Ground/{key}.bin").read_bytes()
    return np.frombuffer(zlib.decompress(data[4:]), np.uint8).reshape(1024, 1024, 4)[
        :, :, 1
    ]


def sample(row):
    key = row[0]
    tx, ty = np.array(key.split("_"), int) * 1000 - 12
    mask = water(key)
    if not mask.any():
        return 0.0
    xy = np.array(row[-1])
    X, Y = np.minimum(xy.min(axis=0), [tx + 1023, ty + 1023]).astype(int) - [tx, ty] - 1
    H, K = np.maximum(xy.max(axis=0), [tx, ty]).astype(int) - [tx, ty] + 2
    if not mask[max(0, Y) : K, max(0, X) : H].any():
        return 0.0
    line = g.LineString(xy)
    n = max(4, math.ceil(line.length / 0.75))
    pts = g.get_coordinates(
        g.line_interpolate_point(line, (np.arange(n) + 0.5) / n, normalized=True)
    )
    x, y = np.clip((pts - [tx, ty]).astype(int), 0, 1023).T
    return np.count_nonzero(mask[y, x]) * line.length / n


def bank(q):
    x, y = map(math.floor, q)
    try:
        return not water(f"{x // 1000}_{y // 1000}")[y % 1000 + 12, x % 1000 + 12]
    except FileNotFoundError:
        return False


def source(rows, pbf):
    import osmium

    assert hashlib.sha256(pbf.read_bytes()).hexdigest() == PBF_HASH
    picked = (
        osmium.FileProcessor(pbf)
        .with_filter(osmium.filter.EntityFilter(osmium.osm.WAY))
        .with_filter(osmium.filter.IdFilter(set(rows)))
    )
    result = {w.id: dict(w.tags) for w in picked}
    assert result.keys() == rows.keys()
    return result


def road_test(fitted):
    d = np.loadtxt(fitted, usecols=(0, 4, 5, 7, 8, 10, 11))
    d = d[(d[:, 0] >= 0) & ((d[:, -1].astype(int) & 1) == 0)]
    widths = d[:, 5] / 2
    edges = g.linestrings(d[:, 1:5].reshape(-1, 2, 2))
    tree = g.STRtree(edges)

    def clear(line, half):
        ids = tree.query(line, predicate="dwithin", distance=widths.max() + half + 1.0)
        return np.all(g.distance(edges[ids], line) - widths[ids] > half + 0.7)

    return clear


def classify(way, tag, parts, clear, trails):
    if tag.get("bridge") not in ("boardwalk", "yes"):
        return "no dedicated bridge"
    if (
        tag.get("access") in ("private", "no")
        or tag.get("foot") in ("no", "destination")
        or "access:conditional" in tag
        or "폐쇄" in tag.get("description", "")
    ):
        return "access"
    if (
        "돌다리" in tag.get("name", "")
        or tag.get("highway") not in ("footway", "cycleway", "path", "pedestrian")
        or tag.get("footway") in ("crossing", "sidewalk")
    ):
        return "other crossing"
    if any(row[6] not in (1, 9) for row in parts):
        return "other level"
    half = float(tag.get("width", parts[0][3])) * 0.5
    if not 0.55 <= half <= 2.75:
        return "width"
    lines = [g.LineString(row[-1]) for row in parts]
    merged = g.line_merge(g.MultiLineString(lines), directed=True)
    if merged.geom_type != "LineString" or not merged.is_simple or merged.is_ring:
        return "multiple runs"
    if not clear(merged, max(half, max(row[3] for row in parts) / 2)):
        return "road overlap"
    if merged.length > 240.0 or merged.length < 3.0:
        return "separate design"
    xy = g.get_coordinates(merged)
    if not (bank(xy[0]) and bank(xy[-1])):
        return "wet landing"
    delta = np.diff(xy, axis=0)
    sizes = np.hypot(*delta.T)
    if sizes.min() < 0.08:
        return "kink"
    axes = delta / sizes[:, None]
    if np.any(np.sum(axes[1:] * axes[:-1], axis=1) < 0.55):
        return "kink"
    # Never rail over a mapped connection into the side of a span.
    inner = g.line_interpolate_point(merged, np.arange(1.6, merged.length - 1.59, 0.25))
    tree, ids = trails
    _i, j = tree.query(inner, predicate="dwithin", distance=half + 0.18)
    if np.any(ids[j] != way):
        return "branch"
    return "fit"


def survey(atlas, pbf, fitted):
    data = atlas / "roads.jsonl"
    assert hashlib.sha256(data.read_bytes()).hexdigest() == ROADS_HASH
    foot = [r for r in map(json.loads, data.open()) if r[6] & 1]
    lengths = collections.defaultdict(float)
    for row in foot:
        if row[6] & 3 == 1 and (wet := sample(row)) >= 0.2:
            lengths[row[2]] += wet
    tags = source(lengths, pbf)
    groups = collections.defaultdict(list)
    for r in foot:
        if r[2] in tags:
            groups[r[2]].append(r)
    trails = (
        g.STRtree([g.LineString(r[-1]) for r in foot]),
        np.array([r[2] for r in foot]),
    )
    clear = road_test(fitted)
    choices = []
    for way in sorted(groups):
        tag, parts = tags[way], groups[way]
        why = classify(way, tag, parts, clear, trails)
        record = [way, round(lengths[way], 2), tag.get("bridge", ""), why]
        if why == "fit":
            record.append(
                {
                    k: tag[k]
                    for k in (
                        "name",
                        "highway",
                        "surface",
                        "width",
                        "layer",
                        "lit",
                        "bridge:structure",
                    )
                    if k in tag
                }
            )
            record.append(
                [
                    [key, i, flag, width, c]
                    for key, i, _, width, n, speed, flag, kind, name, c in parts
                ]
            )
        choices.append(record)
    return {
        "osm": PBF_HASH,
        "roads": ROADS_HASH,
        "columns": [
            "osm_way",
            "wet_m",
            "bridge",
            "decision",
            "tags_if_fit",
            "tile_mesh_flags_width_xy_if_fit",
        ],
        "paths": choices,
    }


def arrange(rows):
    pool = {tuple(r[-1][0]): r for r in rows}
    foot = set(pool) - {tuple(r[-1][-1]) for r in rows}
    assert len(foot) == 1 and len(pool) == len(rows)
    p = foot.pop()
    result = []
    while pool:
        r = pool.pop(p)
        result.append(r)
        p = tuple(r[-1][-1])
    return result


def merge_parallel(rows):
    # A cycleway and a footway closer than their combined half-widths share
    # a deck. Keep both alignments and place just the two outer handrails.
    # Do not infer a new way at either end of the combined footprint.
    paths = {
        r[0]: g.LineString(r[5][0][-1])
        for r in rows
        if r[3] == "fit" and len(r[5]) == 1 and len(r[5][0][-1]) == 2
    }
    found = {}
    ids = list(paths)
    tree = g.STRtree(list(paths.values()))
    for i, k in enumerate(ids):
        line = paths[k]
        for j in tree.query(line, predicate="dwithin", distance=2.25):
            if j <= i:
                continue
            m = ids[j]
            assert k not in found and m not in found
            a, b = np.array(line.coords), np.array(paths[m].coords)
            if (a[1] - a[0]) @ (b[1] - b[0]) < 0:
                b = b[::-1]
            u = a[1] + b[1] - a[0] - b[0]
            u = u / np.linalg.norm(u)
            s = np.array([-u[1], u[0]])
            both = np.concatenate((a, b))
            side = both @ s
            start, end = (both @ u).min() - 0.025, (both @ u).max() + 0.025
            half = float(np.ptp(side)) * 0.5 + 0.937
            assert half < 2.8 and line.distance(paths[m]) > 1.3
            centre = s * (side.max() + side.min()) * 0.5
            first, last = u * start + centre, u * end + centre
            assert (a[0] @ s < b[0] @ s) == (a[1] @ s < b[1] @ s)
            assert line.length > 0.74 * (end - start)
            found[k] = (m, *first, *last, half)
            found[m] = (k, *last, *first, half)
    assert set(found) == {
        816366015,
        816366016,
        820179931,
        820179938,
        820179936,
        820179939,
    }
    return found


def borders():
    import struct

    data = (BASE / "Content/Metro/world.bin").read_bytes()
    p = 4 + 20 * struct.unpack_from("<i", data)[0]
    p += 4 + 24 * struct.unpack_from("<i", data, p)[0]
    n = struct.unpack_from("<i", data, p)[0]
    return g.Polygon(np.frombuffer(data, "<f4", 2 * n, p + 4).reshape(-1, 2))


def generate(data):
    assert data["osm"] == PBF_HASH and data["roads"] == ROADS_HASH
    runs = []
    doubles = merge_parallel(data["paths"])
    city = borders()
    positions = []
    total = 0.0
    count = collections.Counter()
    for way, wet, bridge, why, *info in data["paths"]:
        count[why] += 1
        if why != "fit":
            continue
        tag, rows = info
        assert bridge in ("yes", "boardwalk")
        rows = arrange(rows)
        assert abs(sum(x for r in rows if (x := sample(r)) >= 0.2) - wet) < 0.00501
        assert bank(rows[0][-1][0]) and bank(rows[-1][-1][-1])
        surface = tag.get("surface")
        style = (
            "Amber"
            if way == 64931654
            else "Timber"
            if surface == "wood" or (surface is None and bridge == "boardwalk")
            else "Pavers"
            if surface in ("paving_stones", "sett", "cobblestone")
            else "Asphalt"
            if surface == "asphalt"
            else "Slab"
        )
        length = sum(g.LineString(r[-1]).length for r in rows)
        total += length
        alignment = g.line_merge(g.MultiLineString([r[4] for r in rows]))
        reach = (
            0 if city.disjoint(alignment) else (1 if city.contains(alignment) else 2)
        )
        pair, *shared = doubles.get(way, (0, 0.0, 0.0, 0.0, 0.0, 0.0))
        offset = 0.0
        for tile, i, flags, width, xy in rows:
            x, y = map(int, tile.split("_"))
            first = len(positions)
            positions.extend(xy)
            half = float(tag.get("width", width)) * 0.5
            runs.append(
                (
                    x,
                    y,
                    i,
                    flags,
                    width,
                    first,
                    len(xy),
                    way,
                    style,
                    half,
                    round(offset, 6),
                    round(length, 6),
                    reach,
                    pair,
                    *[round(float(v), 6) for v in shared],
                )
            )
            offset += g.LineString(xy).length
        assert abs(offset - length) < 1.0e-6
    print(
        "Water walks",
        len(data["paths"]),
        count,
        "ways.",
        len(runs),
        "tile parts,",
        round(total, 2),
        "metres",
    )
    out = [
        "// Generated by Tools/realism_streams.py. OpenStreetMap contributors, ODbL 1.0.",
        "#pragma once",
        "namespace SeoulStreams {",
        "enum Skin {Slab,Asphalt,Timber,Pavers,Amber};",
        "struct Vertex{double x,y;};",
        "struct Run{int x,y,mesh,flags;double width;int first,n;long long way;Skin style;double half,start,length;int reach;long long mate;double ax,ay,bx,by,across;};",
        "inline constexpr Vertex positions[]={",
    ]
    out.extend(" {" + str(x) + "," + str(y) + "}," for x, y in positions)
    out.extend(["};", "inline constexpr Run runs[]={"])
    out.extend(" {" + ",".join(map(str, r)) + "}," for r in sorted(runs))
    out.extend(["};", "}", ""])
    return "\n".join(out)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--survey", nargs=3, type=Path, metavar=("ATLAS", "PBF", "FITTED"))
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    data = survey(*a.survey) if a.survey else json.loads(REPORT.read_text())
    header = generate(data)
    if a.check:
        assert data == json.loads(REPORT.read_text())
        assert header == OUT.read_text()
    else:
        if a.survey:
            with REPORT.open("w") as out:
                out.write(
                    json.dumps(
                        {k: v for k, v in data.items() if k != "paths"}, indent=1
                    )[:-1].rstrip()
                    + ',\n "paths":[\n'
                )
                out.write(
                    ",\n".join(
                        "  " + json.dumps(r, ensure_ascii=False, separators=(",", ":"))
                        for r in data["paths"]
                    )
                )
                out.write("\n ]\n}\n")
        OUT.write_text(header)
