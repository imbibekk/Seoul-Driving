"""Correct inferred two-lane residential one-ways without changing road IDs.

The project import assigned 5.76 m to roads of unknown width in this class.
All lane counts here are estimates except where independently measured.
--check needs the committed game tiles. Optional --pbf, --atlas and --hd
also check original source inputs and reproduce the junction review queue.
The last step, --log and --widths, uses -StreetScan -AlleyProbe and -AlleyWidths after
all earlier mesh fixes. It is an offline measurement, never a runtime input.
"""
import argparse
from collections import Counter, defaultdict
import csv
import hashlib
import json
from pathlib import Path

import numpy as np
from connection_build import EDGE, FROM, XYZ
from pilot_samil import meshes
from realism_navigation import PBF_SHA

BASE = Path(__file__).resolve().parents[1]
REF = BASE / "Reference/Pilot/Grounding"
OUT = BASE / "Source/Seoul/Private/MetroAlleyData.inl"
SOURCES = REF / "Alley sources.csv"
FITS = REF / "Alley clearance.csv"
INPUT = json.loads((REF / "Alley inputs.json").read_bytes())
SOURCE_ROWS = list(csv.DictReader(SOURCES.open()))
WAYS = {int(r["osm_way"]): r for r in SOURCE_ROWS}
ORIGINAL = (EDGE["f3"] == 8) & (EDGE["f4"] == 2) & (abs(EDGE["f1"] - 5.76) < .005)
REVIEW = {int(r["review"]): k for k, r in WAYS.items() if r["review"]}


def require(test, message):
    if not test:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def source_checks(pbf, atlas):
    require(INPUT["osm_sha256"] == PBF_SHA, "Unexpected OSM source")
    if pbf:
        import osmium
        require(digest(pbf) == PBF_SHA, "Wrong extract")
        found = set()
        stream = osmium.FileProcessor(pbf).with_filter(
            osmium.filter.EntityFilter(osmium.osm.WAY))
        for obj in stream:
            if obj.id not in WAYS:
                continue
            row = WAYS[obj.id]
            t = dict(obj.tags)
            require(t.get("highway") == "residential" and t.get("oneway") == "yes"
                    and not any(k in t for k in ("width", "lanes", "lanes:forward", "lanes:backward"))
                    and row["lane_markings"] == t.get("lane_markings", "")
                    and row["junction"] == t.get("junction", ""), f"Tag change {obj.id}")
            found.add(obj.id)
        require(found == WAYS.keys(), "Missing OSM roads")
    if atlas:
        require(digest(atlas) == INPUT["atlas_sha256"], "Atlas changed")
        src = {}
        with atlas.open() as f:
            for tile, i, k, width, n, _, flags, kind, _, pts in map(json.loads, f):
                if flags == 8 and n == 2 and abs(width - 5.76) < .005:
                    require(kind == "residential", f"Unexpected class {tile} {i}")
                    src[tile, i] = k
        require(src == {(r["tile_x"] + "_" + r["tile_y"], int(r["mesh"])): int(r["osm_way"])
                        for r in SOURCE_ROWS}, "Road index changed")


def hd_checks(hd):
    """Recover ambiguous sections where a second lane may be present.

    Probe normal cross sections of OSM chords. Junction pockets, a parallel
    main road or two segments of one curve can also intersect a probe.
    Review such roads manually, without inferring lane legality from this.
    """
    import shapely as geom
    o = INPUT["origin"]
    scale = np.array([111320 * np.cos(np.deg2rad(37.574)), 111320.])
    offset = scale * [o["lon"] - 126.977, 37.574 - o["lat"]]
    scale /= [o["kx"], o["kz"]]
    parts = [], []
    for tile, expected in INPUT["used_tile_hashes"].items():
        path = hd / (tile + ".bin")
        require(digest(path) == expected, f"Wrong HD tile {tile}")
        buf = path.read_bytes()
        counts = np.frombuffer(buf, offset=4, count=6, dtype="<u4")
        require(buf[:4] == b"HDR1" and len(buf) == 28 + 2 * (counts @ [4, 3, 5, 5, 6, 6]),
                f"Wrong HD schema {tile}")
        start = 28 + 2 * int(counts[:4] @ [4, 3, 5, 5])
        chunk = np.frombuffer(buf, offset=start, dtype="<i2").reshape(-1, 6).astype(float)
        corner = np.array(tile.split("_"), int) * 2000
        for side in (0, 2):
            field = chunk[:, side:side + 2]
            field[:] = offset + (corner + field * .1) * scale
        parts[0].append(chunk[:counts[4]])
        parts[1].append(chunk[counts[4]:])
    ids = np.flatnonzero(ORIGINAL)
    a, b = XYZ[FROM[ids], :2], XYZ[EDGE["f0"][ids], :2]
    axis = (b - a) / np.linalg.norm(b - a, axis=1)[:, None]
    normal = np.stack([-axis[:, 1], axis[:, 0]], axis=1) * 3.3
    p = (a + b) * .5
    probes = geom.linestrings(np.stack([p - normal, p + normal], axis=1))
    candidate = set()
    for index, tiles in enumerate(parts):
        lines = np.vstack(tiles)
        tree = geom.STRtree(geom.linestrings(lines[:, :4].reshape(-1, 2, 2)))
        i, j = tree.query(probes, predicate="intersects")
        u = lines[j, 2:4] - lines[j, :2]
        dot = np.sum(axis[i] * u, axis=1) / np.maximum(1e-8, np.linalg.norm(u, axis=1))
        if index == 0:
            hits = Counter(i[(dot > .91) & (lines[j, 4] > 0) & (lines[j, 4] < 80)])
            match = [k for k, count in hits.items() if count >= 2]
        else:
            match = i[abs(dot) > .91]
        candidate.update(map(int, EDGE["f5"][ids[match]]))
    require(candidate == set(REVIEW.values()), "Review set has changed")

def street_checks():
    """Require the original graph, mesh keys and individual reviewed decisions."""
    active = sorted(k for k, r in WAYS.items() if r["travel_lanes"] == "1")
    require(len(SOURCE_ROWS) == 1784 and len(WAYS) == 1486, "Incomplete road set")
    require(sorted(REVIEW) == list(range(1, 39)), "Missing junction references")
    # Beotkkot-ro 56-gil already has a 3.2 m signed section in the
    # tile and in the section overlay applied after the original graph.
    outside = set(map(int, EDGE["f5"][ORIGINAL])) - WAYS.keys()
    require(ORIGINAL.sum() == 7839 and outside == {37398159}, "Original graph changed")
    for r in csv.DictReader((REF / "Alley lane records.csv").open()):
        i, k = int(r["link"]), int(r["osm_way"])
        require(EDGE["f5"][i] == k and k in active and r["directional_lanes"] == "1"
                and int(r["matched_probes"]) >= 4, f"Lane record {i}")
    keys = defaultdict(dict)
    for r in SOURCE_ROWS:
        k = int(r["osm_way"])
        require(r["travel_lanes"] in {"1", "2"} and r["travel_lanes"] == WAYS[k]["travel_lanes"]
                and r["review"] == WAYS[k]["review"], f"Inconsistent decision {k}")
        require(k in active or r["review"], f"Missing review for {k}")
        tile = int(r["tile_x"]), int(r["tile_y"])
        i = int(r["mesh"])
        require(i not in keys[tile], f"Duplicate {tile} {i}")
        keys[tile][i] = k
    pieces = []
    for (x, y), table in sorted(keys.items()):
        m = meshes(f"{x}_{y}")
        for i, k in sorted(table.items()):
            w, flags, n, pts = m[i]
            require(abs(w - 5.76) < .005 and flags == 8 and n == 2, f"Mesh change {x} {y} {i}")
            require(-32 <= x < 32 and -32 <= y < 32 and 0 <= i < 32768, "Mesh ID overflow")
            if k in active:
                pieces.append(((x + 32) * 64 + y + 32) * 32768 + i)
    require(pieces == sorted(set(pieces)), "Unsorted mesh IDs")
    return active, pieces


def clearance_measurements(log, allow):
    """Capture collision-free displacement including the full lead-in and tail."""
    records = {}
    complete = False
    with log.open() as f:
        for line in f:
            if "STREET_SCAN_FAIL" in line:
                raise ValueError("Incomplete scan")
            if "STREET_SCAN_RESULT" in line:
                complete = "checked=556832" in line and "closed=0" in line
            if " STREET_FIT " not in line:
                continue
            edge, way, start, end, delta, extra, prior, *_ = line.split(" STREET_FIT ")[1].split()
            require(int(way) in allow and not int(prior) and float(delta) != 0, "Review road " + edge)
            require(edge not in records, "Duplicate fit")
            records[edge] = ",".join((edge, way, start, end, delta, extra))
    require(complete and records, "No complete street scan")
    return ("link,osm_way,begin_m,end_m,offset_m,extra_m\n"
            + "".join(records[k] + "\n" for k in sorted(records, key=int)))


def numbers(name, values):
    parts = [f"inline constexpr uint32_t {name}[]={{"]
    parts.extend(" " + ",".join(map(str, values[i:i+10])) + "," for i in range(0, len(values), 10))
    return "\n".join(parts) + "\n};\n"


def measure_corridors(raw, original):
    """Prefer room for the overhang and a modest tracking error at bends.

    Look for a constant offset over the full affected interval, to avoid
    steering left and right between individual doorways. Use the first
    pass's tapered solution if opposite constraints rule that out.
    """
    import struct
    raw = memoryview(raw)
    before = {int(r["link"]): r for r in csv.DictReader(original.splitlines())}
    changes = {}
    cursor, visited = 0, set()
    while cursor < len(raw):
        i, count, length = struct.unpack_from("<iid", raw, cursor)
        cursor += 16
        require(i not in visited and 0 < count < 5000, "Invalid street section")
        visited.add(i)
        values = np.frombuffer(raw, dtype="u1", count=count*79, offset=cursor).reshape(count, 79)
        cursor += values.size
        floor = values.min(axis=0)
        best = floor.max()
        if floor[39] == 4:
            continue
        k = int(EDGE["f5"][i]) if i < len(EDGE) else int(before[i]["osm_way"])
        require(abs(span(i, k) - length) < .006, f"Length mismatch on {i}")
        if not best:
            require(i in before, f"Needs a local taper on {i}")
            changes[i] = ",".join(before[i].values())
            continue
        if best == floor[39]:
            continue
        # Choose the best contiguous range closest to centre. Hold back
        # from its very edge when space allows, up to another 15 cm.
        good = np.flatnonzero(floor == best) - 39
        nearest = int(good[np.argmin(abs(good))])
        sign = 1 if nearest > 0 else -1
        far = nearest
        while far + sign in good:
            far += sign
        pick = nearest + sign*min(3, abs(far-nearest)//2)
        conflict = np.flatnonzero(values[:, 39] < best)
        a = max(0., length * conflict[0] / count - .45)
        b = min(length, length * (conflict[-1]+1) / count + .45)
        margin = (0, 0, .08, .24, .43)[best]
        changes[i] = f"{i},{k},{a:.3f},{b:.3f},{pick*.05:.3f},{margin:.2f}"
    require(len(visited) == 7467 and set(before) <= visited, "Incomplete alley coverage")
    return original.splitlines()[0] + "\n" + "".join(changes[i] + "\n" for i in sorted(changes))


def span(i, k):
    if i < len(ORIGINAL):
        require(ORIGINAL[i] and EDGE["f5"][i] == k, f"Unexpected link {i}")
        return np.linalg.norm(XYZ[FROM[i], :2] - XYZ[EDGE["f0"][i], :2])
    # Restored boundary streets retain their original supplementary IDs.
    buf = (BASE / "Content/Metro/PilotLinks.bin").read_bytes()
    sig, n, m, v, e = map(int, np.frombuffer(buf, "<u4", 5))
    require(sig == 0x3158504c and m <= i < m+e, f"Supplementary link {i}")
    pts = np.frombuffer(buf, "<f4", v*3, 20).reshape(-1, 3).astype(float)
    links = np.frombuffer(buf, "<i4,i4,f4,f4,i4,i4,u8", e, 20 + v*12)
    a, b, w, _, flags, count, source = links[i-m]
    require(source == k and flags == 8 and count == 2 and abs(w - 5.76) < .005, f"Wrong feeder {i}")
    def xy(idx):
        return XYZ[idx,:2] if idx < len(XYZ) else pts[idx-n,:2]
    require(all(idx < len(XYZ) or n <= idx < n+v for idx in (a, b)), "Feeder joins unverified node")
    return np.linalg.norm(xy(a)-xy(b))


def generate(ways, pieces, fits):
    out = "// Generated offline by Tools/realism_alleys.py. Do not edit.\n"
    out += numbers("ways", ways)
    out += numbers("pieces", pieces)
    out += "inline constexpr Fit fits[]={\n"
    prev = -1
    for row in csv.DictReader(fits.splitlines()):
        i, k = int(row["link"]), int(row["osm_way"])
        require(i > prev and k in ways, "Unexpected link")
        prev = i
        a, b, d = (float(row[c]) for c in ("begin_m", "end_m", "offset_m"))
        length = span(i, k)
        require(0 <= a < b <= length + .005 and 0 < abs(d) <= 1.96, f"Bad fit {i}")
        out += f" {{{i},{k}U,{a:g},{b:g},{d:g}}},\n"
    return out + "};\n"


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--check", action="store_true")
    for key in ["hd", "atlas", "pbf", "log", "widths"]:
        cli.add_argument("--" + key, type=Path)
    args = cli.parse_args()
    source_checks(args.pbf, args.atlas)
    if args.hd:
        hd_checks(args.hd)
    ways, pieces = street_checks()
    require(bool(args.log) == bool(args.widths), "Supply both --log and --widths for a refit")
    fits = measure_corridors(args.widths.read_bytes(), clearance_measurements(args.log, ways)) if args.log else FITS.read_text()
    code = generate(ways, pieces, fits)
    if args.check:
        require(fits == FITS.read_text() and code == OUT.read_text(), "Generated files differ")
    else:
        if args.log:
            FITS.write_text(fits)
        OUT.write_text(code)
    print(len(ways), "one-way streets,", len(pieces), "tile pieces,", fits.count("\n") - 1, "fits")


if __name__ == "__main__":
    main()
