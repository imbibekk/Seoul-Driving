"""Validate metro entrance identity and run the portable hall, audio and save tests."""
import argparse
import csv
import json
import math
from pathlib import Path
import os
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]


def station_keys():
    metadata = json.loads((ROOT / "Reference/Field/Metro.json").read_text(encoding="utf-8"))
    glyphs = json.loads((ROOT / "Reference/Metro/Shopfronts.json").read_text(encoding="utf-8"))["glyphs"]
    cues = {"호선": (1741, 902), "타는곳": (1547, 344, 129), "나가는곳": (260, 70, 344, 129),
            "교통카드충전": (144, 1588, 1458, 439, 1436, 1256), "승차권": (987, 1374, 155)}
    assert glyphs[5:15] == "0123456789"
    model = (ROOT / "Source/Seoul/Private/MetroHallModel.inl").read_text(encoding="utf-8")
    for caption, indices in cues.items():
        assert "".join(glyphs[c] for c in indices) == caption
        assert ",".join(map(str, indices)) + "})" in model
    blob = (ROOT / "Content/Metro/Field/Metro.bin").read_bytes()
    data = zlib.decompress(blob[4:])
    assert len(data) == struct.unpack_from("<I", blob)[0]
    offset = 0

    def take(fmt):
        nonlocal offset
        fields = struct.Struct("<" + fmt)
        values = fields.unpack_from(data, offset)
        offset += fields.size
        return values

    tag, n, arcs = take("III")
    assert tag == 0x524C5932 and n == len(metadata["platforms"]) == 341 and arcs == len(metadata["arcs"])
    keys, by_node, towns = [], {}, set()
    total = accessible = 0
    for route, name, xy, code, district, entrances in metadata["platforms"]:
        line, sensor, town, x, y, length = take("iii2fi")
        assert (line, sensor, town) == (route, code, district)
        assert math.dist([x, y], xy) < 0.002 and 1 <= line <= 9
        assert take(f"{length}s")[0].decode("utf-8") == name
        letters, = take("B")
        assert "".join(glyphs[c] for c in take(f"{letters}H")) == name
        count, = take("i")
        assert count == len(entrances) <= 12 and len(set(entrances)) == count
        if town >= 0:
            assert count > 0
            accessible += 1
            towns.add(town)
        for osm_id in entrances:
            door = take("ff")
            assert door == by_node.setdefault(osm_id, door)
            assert math.dist(door, xy) <= 300.01
            total += 1
        keys.append(f"{line} {round(x * 10)} {round(y * 10)}\n")
    for arc in metadata["arcs"]:
        assert take("iiiii") == tuple(arc)
    assert towns == set(range(25)) and accessible == 326 and len(keys) == len(set(keys))
    print(f"{accessible} city platforms in {len(towns)} districts, {len(by_node)} mapped doors, {total} associations.")
    return "".join(keys)


def review(log, dest):
    """Cross-check -HallAll visits, midnight departures and entrance selection."""
    atlas = json.loads((ROOT / "Reference/Atlas/Bounds.json").read_text(encoding="utf-8"))
    data = json.loads((ROOT / "Reference/Field/Metro.json").read_text(encoding="utf-8"))
    targets = {index for index, p in enumerate(data["platforms"]) if p[4] >= 0}
    served = {(a, b) for a, b, _, _, source in data["arcs"] if source}
    visited = {}
    text = log.read_text(encoding="utf-8")
    assert "HALL_OK" in text and "HALL_FAIL" not in text
    for line in text.splitlines():
        if "HALL_SITE " not in line:
            continue
        values = dict(token.split("=") for token in line.split("HALL_SITE ")[1].split())
        i, door, nxt = (int(values[k]) for k in ("id", "door", "service"))
        route, label, _, _, district, doors = data["platforms"][i]
        assert i in targets and i not in visited and 0 <= door < len(doors)
        assert (i, nxt) in served and 28800 <= int(values["at"]) <= 115200
        assert int(values["line"]) == route and int(values["district"]) == district
        riders = int(values["riders"])
        up, down = int(values["board"]), int(values["alight"])
        assert (up == down == -1) or min(up, down) >= 0
        assert riders == (min(6, int(1 + math.sqrt(up + down) * .068)) if up + down > 0 else 0)
        assert int(values["visits"]) == 1 and 0 <= float(values["gap"]) <= 30
        visited[i] = [i, atlas[district]["name"], route, label, doors[door], values["gap"],
                      data["platforms"][nxt][1], int(values["at"]), up if up >= 0 else "",
                      down if down >= 0 else "", riders]
    assert set(visited) == targets
    if dest:
        with dest.open("w", encoding="utf-8", newline="") as output:
            records = csv.writer(output, lineterminator="\n")
            records.writerow(["platform", "district", "line", "name", "osm_door", "street_offset_m",
                              "next_station", "departure_sec", "board_08", "alight_08", "modeled_riders"])
            records.writerows(visited[key] for key in sorted(visited))
    print(len(visited), "walks and trip board mappings passed.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--review", type=Path, help="Log from a packaged -HallAll run")
    parser.add_argument("--output", type=Path, help="Optional journey summary CSV")
    args = parser.parse_args()
    keys = station_keys()
    if args.review:
        review(args.review, args.output)
    with tempfile.TemporaryDirectory() as scratch:
        executable = Path(scratch) / "hall"
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2",
                        "-I", ROOT / "Source/Seoul/Public", ROOT / "Tests/StationHall.cpp",
                        "-o", executable], check=True)
        subprocess.run([executable], text=True, input=keys, check=True)
