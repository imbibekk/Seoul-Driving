"""Verify the independent lane and grade checks on the frozen Seoul graph.

The ground tolerances are metres in the simulated world. Do not use these
values for route planning or height clearances outside this game.
"""
import csv
import math
from pathlib import Path
import sys


def read(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def measure(ledger, key):
    number = float(ledger[key])
    require(math.isfinite(number), f"Nonfinite {key} in {ledger}")
    return number


def streets(folder):
    """Audit every directed link assigned to a district by its midpoint."""
    by_gu = {}
    links = set()
    with (folder / "StreetScan.csv").open(encoding="utf-8-sig", newline="") as stream:
        for r in csv.DictReader(stream):
            link, district = int(r["link"]), r["district"]
            require(0 <= int(r["gu"]) < 25 and district and link not in links,
                    f"Repeated link or missing district {r}")
            links.add(link)
            count = int(r["samples"])
            distance = measure(r, "length_m")
            require(count > 0 and 0 < distance <= count * .235 + .001,
                    f"Invalid sample spacing {r}")
            require(int(r["tight"]) == int(r["closed"]) == 0 and r["reason"] == "clear",
                    f"Check static road clearance {r}")
            row = by_gu.setdefault(district, [int(r["gu"]), 0, 0, 0.])
            require(row[0] == int(r["gu"]), f"Inconsistent region index {r}")
            row[1] += 1
            row[2] += count
            row[3] += distance
    require(len(by_gu) == 25 and {r[0] for r in by_gu.values()} == set(range(25)),
            "Missing city districts")
    require(len(links) == 556832, f"Changed directed link count {len(links)}")
    points = sum(r[2] for r in by_gu.values())
    require(points == 58312585, f"Changed number of road samples {points}")
    with (folder / "Street coverage.csv").open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(["district", "gu", "directed_links", "static_samples", "directed_km"])
        for district, (gu, count, positions, length) in sorted(by_gu.items()):
            writer.writerow([district, gu, count, positions, round(length / 1000, 3)])
    print(f"Static road clearance at {points} positions on {len(links)} links in 25 districts")


def joints(folder):
    data = read(folder / "Joints.csv")
    keys = {(r["incoming"], r["outgoing"]) for r in data}
    require(len(data) == len(keys) == 1751, "Changed set of permitted turns on the approaches")
    for r in data:
        require(int(r["samples"]) > 1 and int(r["blocked"]) == 0, f"Blocked joint {r}")
        require(0 <= measure(r, "max_step_m") <= .30, f"Check road height {r}")
        require(0 <= measure(r, "edge_m") <= .55, f"Check road contact {r}")
    print(f"Clear at {len(keys)} turns ({sum(int(r['samples']) for r in data)} positions)")


def verify(folder):
    pairs = read(folder / "Crossing levels.csv")
    lanes = read(folder / "Landings.csv")
    keys = {(r["upper"], r["lower"]) for r in pairs}
    require(len(pairs) == len(keys) == 1154, "Incomplete crossing set")
    for r in pairs:
        require(r["decision"] == "meets model target" and
                measure(r, "minimum_m") >= 5.75 and
                int(r["blocked"]) == int(r["missed_support"]) == 0 and
                int(r["samples"]) == 5 * int(r["lanes"]) > 0, f"Check crossing {r}")
    samples = sum(int(r["samples"]) for r in pairs)
    require(samples == 29030, f"Changed span sample count {samples}")
    require(len({r["link"] for r in lanes}) == 1801, "Changed link coverage")
    require(len({(r["link"], r["lane"]) for r in lanes}) == len(lanes) == 3393,
            "Missing or duplicated landing lanes")
    for r in lanes:
        require(int(r["poses"]) >= 2 and int(r["obstructed"]) == 0, f"Check lane {r}")
        # Account for the crossfall across a lane and the trajectory of a
        # car coming from the previous contact, rather than snapping to a deck.
        for key, tolerance in (("support_m", .30), ("step_m", .30), ("tracking_m", .34)):
            require(0 <= measure(r, key) <= tolerance, f"Check {key} at {r}")
    visits = sum(int(r["poses"]) for r in lanes)
    require(visits == 69788, f"Changed lane positions {visits}")
    require({int(r["link"]) for r in lanes if r["way"] == "927484774"}
            == {585042, 586123, 586124, 586125}, "Check the Jeonnong side street")
    require({int(r["lane"]) for r in lanes if r["link"] == "336362"} == {0, 1, 2},
            "Check the Jamsil pickup lanes")
    print(f"Clear at {len(pairs)} crossings ({samples} positions), "
          f"{len(lanes)} landing lanes ({visits} positions)")


if __name__ == "__main__":
    root = Path(sys.argv[1])
    verify(root)
    joints(root)
    streets(root)
