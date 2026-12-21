"""Verify the packaged access sweeps against the exact game IDs, then export small CSVs."""
import csv
import json
import math
import re
import statistics
import sys
from pathlib import Path

from field_bus_guide import cards, load


def results(paths):
    found = {name: {} for name in ("BOARD", "TRAVEL", "SITE")}
    endings = {
        "BOARD_END visits 11101 pass 11101 street 11009 ferry 8 virtual 84",
        "TRAVEL_END exits 326 areas 120",
        "TRAVEL_PLANS 1625 across 5 clocks",
        "SITE_END visits 1698 pass 1698"
    }
    token = re.compile(r"\b(BOARD|TRAVEL|SITE)_(OK|ERR|PLANS|END) (.+)")
    for path in dict.fromkeys(paths):
        with path.open(errors="replace") as log:
            for line in log:
                m = token.search(line)
                if not m:
                    continue
                mode, state, details = m.groups()
                if state == "ERR":
                    raise ValueError(f"{mode} failure in {path.name}")
                if state != "OK":
                    endings = {required for required in endings if not m[0].startswith(required)}
                    continue
                fields = details.split()
                if mode != "TRAVEL":
                    assert int(fields.pop(0)) == len(found[mode]) + 1
                key = int(fields.pop(0))
                assert key not in found[mode]
                found[mode][key] = fields
    if endings:
        raise ValueError(f"Missing full sweep results for {sorted(endings)}")
    return found


def summary(values):
    data = sorted(float(v) for v in values)
    return dict(n=len(data), median_m=round(statistics.median(data), 3),
                p95_m=data[math.ceil(len(data)*.95)-1], max_m=data[-1])


def export(dest, paths):
    checks = results(paths)
    towns = [t["name"] for t in load("Atlas/Bounds.json")]
    labels = {}
    for _, _, _, calls in cards():
        for _, node, ars, gu, _, _, name, *_ in calls:
            labels.setdefault(node, (f"{ars:05d}", name, towns[gu]))
    excluded = {int(k): v for k,v in load("Field/Bus.json")["special"].items()}
    assert set(checks["BOARD"]) == (labels.keys() | excluded.keys())
    stops, ferry, waypoints = [], [], []
    for node, entry in checks["BOARD"].items():
        if node in excluded:
            if excluded[node] == 16:
                assert entry == ["ferry"]
                ferry.append(node)
            else:
                assert excluded[node] == 8 and entry == ["waypoint"]
                waypoints.append(node)
        else:
            delta, x, y = entry
            assert 0 <= float(delta) <= 31
            stops.append([node, *labels[node], delta, x, y])
    assert (len(stops), len(ferry), len(waypoints)) == (11009, 8, 84)
    assert len(set(r[3] for r in stops)) == 25

    sites = {row[1]: (row[2], towns[row[3]]) for row in load("Field/Junctions.json")["sites"]}
    assert sites.keys() == checks["SITE"].keys() and len(sites) == 1698
    roads = []
    for site, (dist, step) in checks["SITE"].items():
        assert 0 <= float(dist) <= 96 and float(step) >= .85
        roads.append([site, *sites[site], dist, step])
    assert len(set(r[2] for r in roads)) == 25

    metro = load("Field/Metro.json")["platforms"]
    zones = load("Field/Places.json")
    reachable = {i for i,r in enumerate(metro) if r[4] >= 0}
    reachable.update(1000+i for i,r in enumerate(zones["zones"]) if zones["access"].get(str(r[0])))
    assert checks["TRAVEL"].keys() == reachable
    travel = []
    for ix, (x, y, delta, label, step) in checks["TRAVEL"].items():
        assert float(step) >= .22 and float(delta) >= 0 and label == "step"
        if ix >= 1000:
            point, name, *_ = zones["zones"][ix-1000]
            service = f"POI{point:03d}"
        else:
            line, name, *_ = metro[ix]
            service = f"Line {line}"
        travel.append([ix, service, name, x, y, delta, step])
    assert len(travel) == 446

    dest.mkdir(parents=True, exist_ok=True)
    def write(name, columns, rows):
        with (dest/(name+".csv")).open("w", encoding="utf-8-sig", newline="") as out:
            writer = csv.writer(out)
            writer.writerow(columns.split())
            writer.writerows(sorted(rows))
    write("Stops", "node ars name district from_pin_m east_m south_m", stops)
    write("Driving", "site name district from_junction_m forward_m", roads)
    write("Travel", "test_id service name east_m south_m from_access_point_m forward_m", travel)
    stats = dict(stop_pin=summary(r[4] for r in stops), junction_start=summary(r[3] for r in roads),
                 platform_exit=summary(r[5] for r in travel if r[0]<1000),
                 city_entry=summary(r[5] for r in travel if r[0]>=1000),
                 virtual_nodes_excluded=sorted(waypoints), pier_tests=sorted(ferry), itineraries=1625)
    (dest/"Access.json").write_text(json.dumps(stats, indent=2)+"\n")
    print({k:v if isinstance(v, dict) else len(v) if isinstance(v,list) else v for k,v in stats.items()})


if __name__ == "__main__":
    if len(sys.argv) < 3:
        raise SystemExit("Usage: field_access.py output_dir test_log [test_log ...]")
    export(Path(sys.argv[1]), list(map(Path, sys.argv[2:])))
