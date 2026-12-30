"""Project paired OSM platform ways onto the actual three elevated tracks.

The stop nodes in the timetable identify stations but often sit at the end
of a platform. Use both sides, and leave the timetable/route identifiers
alone. Daerim retains its point because it lacks a matching pair.

Only --extract needs pyosmium. The small ODbL subset is kept with the game
so --check and the carriage envelope test work without access to a service.
"""

import argparse
import hashlib
import json
import math
from pathlib import Path

import numpy as np
import shapely as g
from rail_alignment import BASE, alignment, alignments, load

SOURCE = BASE / "Reference/Metro/Platforms.json"
OUTPUT = BASE / "Source/Seoul/Private/MetroPlatformData.inl"
PBF_HASH = "21a7e527aeca7ceccc4f5da287d2cb5393255d9784e7b63cf41604415ecf2604"
# Lines 2 east and south-west, then Line 4. IDs have no sequential meaning.
PAIRS = (
    (
        628519392,
        628519393,
        628519394,
        628519395,
        628519397,
        628519398,
        628519404,
        628519405,
        625534086,
        625534087,
        625534084,
        625534085,
        628671360,
        628671361,
    ),
    (0, 0, 640443226, 640443227, 640443228, 640443229),
    (
        626515824,
        626515825,
        626515821,
        626515822,
        626515818,
        626515819,
        626515816,
        626515817,
    ),
)


def source(pbf):
    import osmium

    assert hashlib.sha256(pbf.read_bytes()).hexdigest() == PBF_HASH
    ids = set(sum(PAIRS, ())) - {0}
    coords = {}
    sx = 111320 * math.cos(math.radians(37.574))
    items = (
        osmium.FileProcessor(pbf)
        .with_locations("flex_mem")
        .with_filter(osmium.filter.EntityFilter(osmium.osm.WAY))
        .with_filter(osmium.filter.IdFilter(ids))
    )
    for way in items:
        assert way.tags.get("railway") == "platform"
        coords[str(way.id)] = [
            [round(sx * (n.lon - 126.977), 2), round(111320 * (37.574 - n.lat), 2)]
            for n in way.nodes
        ]
    assert len(coords) == len(ids)
    return {
        "source": "OpenStreetMap contributors, ODbL 1.0. https://www.openstreetmap.org/copyright",
        "plan": "Seoul.osm.pbf. East and south in the local metre frame.",
        "sha256": PBF_HASH,
        "ways": coords,
    }


def fit(n, data):
    pts, arc = alignment(n)
    # The last metres of Hanyang lie inside the covered termination beyond
    # the drivable rail. Extend only the measuring axis along its tangent.
    tangent = pts[-1, :2] - pts[-2, :2]
    tangent /= np.linalg.norm(tangent)
    axis = g.LineString(np.vstack((pts[:, :2], pts[-1, :2] + tangent * 32)))
    stops = list(alignments[n]["stops"])
    if n == 0:
        stops.append({"label": "Hanyang Univ.", "chainage": 7666.65})
    assert len(PAIRS[n]) == 2 * len(stops)
    for j, stop in enumerate(stops):
        left, right = PAIRS[n][2 * j : 2 * j + 2]
        pin = stop["chainage"]
        if not left:
            assert stop["label"] == "Daerim" and not right
            yield (n, j, 0, 0, pin, pin, 72.0, 0.0, 0.0, 0.0, stop["label"])
            continue
        ends = []
        for i in [left, right]:
            trace = g.LineString(data["ways"][str(i)])
            xy = g.points(g.get_coordinates(trace))
            d = g.line_locate_point(axis, xy) + arc[0]
            assert g.distance(xy, axis).max() < 18
            ends.append((d.min(), d.max()))
        # Keep the full-length deck on the overlap. End bays finish at
        # the shorter side, with the same centre for opposing trains.
        assert np.max(np.abs(np.diff(ends, axis=0))) < 3
        x, y = max(a for a, b in ends), min(b for a, b in ends)
        mid, half = round((x + y) * 0.5, 3), round((y - x) * 0.5, 3)
        assert 84 < half < 112 and abs(mid - pin) < 108
        if j == 6:
            half = min(half, math.floor(arc[-1] - mid - 9))
        assert mid - half > arc[0] + 8 and mid + half < arc[-1] - 8
        rail = round(float(np.interp(mid, arc, pts[:, 2])), 4)
        # The game has a synthetic vertical alignment from terrain. Level
        # the boarding deck and feather into the approaches in metres.
        blend = 182.0
        if n == 2 and not j:
            # Keep the crown above the Buramsan street crossing. The
            # western ramp has a longer run down to the old track.
            rail = round(float(np.max(pts[abs(arc - mid) <= half, 2])), 4)
            blend = 250.0
        if n == 1 and j == 2:
            # The surveyed bridge clearance starts 23 m after this deck.
            # Match the track height at that join. Keep its ramp intact.
            rail = alignments[1]["track_xyz"][-1][2]
        if j == 6:
            # Hanyang has an already-level bespoke hall. Keep its grade.
            blend = 0.0
        yield (n, j, left, right, pin, mid, half, rail, blend, y - x, stop["label"])


def profile(n, data):
    pts, arc = alignment(n)
    entries = list(fit(n, data))
    for _, _, _, _, _, s, h, z, blend, _, _ in entries:
        if blend <= 0:
            continue
        length = blend
        if n == 1 and s == entries[-1][5]:
            end = len(pts) - len(load(3)[0]) - 1
            length = np.where(arc > s, arc[end] - s - h - 6, blend)
            assert np.min(length) > 16
        t = np.clip((np.abs(arc - s) - h - 6) / length, 0.0, 1.0)
        start = pts[0, 2]
        initial = (pts[1, 2] - start) / (arc[1] - arc[0])
        pts[:, 2] += (z - pts[:, 2]) * ((2 * t + 1) * (1 - t) ** 2)
        if n == 2 and s == entries[0][5]:
            # Preserve both the terminal position and slope. A single
            # cubic avoids lowering the approach below the road envelope.
            span = s - h - 6 - arc[0]
            u = np.clip((arc - arc[0]) / span, 0.0, 1.0)
            join = (
                start
                + (z - start) * u * u * (3 - 2 * u)
                + initial * span * u * (1 - u) ** 2
            )
            pts[arc < s, 2] = join[arc < s]
    return pts, arc, entries


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--extract", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    if args.extract:
        data = source(args.extract)
        if args.check:
            assert json.loads(SOURCE.read_text()) == data
        else:
            SOURCE.write_text(json.dumps(data, sort_keys=True, indent=2) + "\n")
    data = json.loads(SOURCE.read_text())
    assert data["sha256"] == PBF_HASH
    lines = [
        "// Generated by Tools/realism_platforms.py. OpenStreetMap contributors, ODbL 1.0.",
        "#pragma once",
        "namespace SeoulPlatforms {",
        "struct Stop {int line,index,wayA,wayB;double pin,s,half,z,blend;};",
        "inline constexpr Stop decks[]={",
    ]
    for n in range(3):
        pts, arc, entries = profile(n, data)
        for line, j, left, right, pin, s, h, z, blend, length, name in entries:
            lines.append(
                f" {{{line},{j},{left},{right},{pin:.3f},{s:.3f},{h:.3f},{z:.4f},{blend:.1f}}}, // {name}"
            )
            print(
                name,
                "move",
                round(s - pin, 2),
                "pair",
                round(length, 2),
                "deck",
                round(2 * h, 2),
            )
        grade = np.max(abs(np.diff(pts[:, 2]) / np.diff(arc)))
        print("peak grade", round(grade, 5))
        assert grade < 0.045
    expected = "\n".join(lines + ["};", "}", ""])
    if args.check:
        assert expected == OUTPUT.read_text()
    else:
        OUTPUT.write_text(expected)


if __name__ == "__main__":
    main()
