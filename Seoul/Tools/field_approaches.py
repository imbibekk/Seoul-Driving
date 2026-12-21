"""Compare game road choices with the actual snapped link at each tested start."""
import csv
from pathlib import Path
import re
import sys

from field_bus_guide import load


def report(logfile, output):
    towns = [g["name"] for g in load("Atlas/Bounds.json")]
    sites = {r[1]: (towns[r[3]],r[2]) for r in load("Field/Junctions.json")["sites"]}
    streets = load("Field/Speeds.json")["profiles"]
    offered = {(int(k),p) for k,values in load("Field/Roads.json")["approaches"].items() for _,p in values}
    checks, driving = {}, {}
    passed = False
    with logfile.open(errors="replace") as f:
        for line in f:
            if "SITE_ERR " in line:
                raise ValueError("One or more approach drives failed")
            if "SITE_END visits 2471 pass 2471" in line:
                passed = True
            m = re.search(r"PROFILE_TEST (\d+) (\d+) (\d+) (-?\d+)",line)
            if m:
                idx,site,p,actual = map(int,m.groups())
                assert idx not in checks and -1 <= actual < len(streets)
                checks[idx] = (site,p,actual)
            m = re.search(r"SITE_OK (\d+) (\d+) ([0-9.]+) ([0-9.]+)",line)
            if m:
                idx,site = map(int,m.group(1,2))
                assert idx not in driving and float(m[3]) < 96 and float(m[4]) >= .85
                driving[idx] = (site,m[3],m[4])
    assert passed and len(checks) == len(offered) == 2471 and checks.keys() == driving.keys()
    assert {(k,p) for k,p,actual in checks.values()} == offered
    rows = []
    for idx,(site,p,actual) in checks.items():
        assert driving[idx][0] == site
        wanted, name = streets[p][:2]
        picked, used = streets[actual][:2] if actual >= 0 else ("","")
        rows.append([site,*sites[site],wanted,name,picked,used,int(actual == p),*driving[idx][1:]])
    exact = [r for r in rows if r[7]]
    assert len(set(r[1] for r in exact)) == 25
    assert len([r for r in exact if r[0]==1813]) == 2
    output.mkdir(exist_ok=True,parents=True)
    with (output/"Approaches.csv").open("w",encoding="utf-8-sig",newline="") as f:
        writer=csv.writer(f)
        writer.writerow("site district junction selected_id selected_name start_id start_name exact from_junction_m forward_m".split())
        writer.writerows(sorted(rows))
    print(len(exact),"direct starts at",len(set(r[0] for r in exact)),"sites,",len(rows)-len(exact),
          "fallbacks including",sum(not r[5] for r in rows),"without a measured start link")


if __name__ == "__main__":
    report(Path(sys.argv[1]), Path(sys.argv[2]))

