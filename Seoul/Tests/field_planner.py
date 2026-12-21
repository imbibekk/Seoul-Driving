"""Check every step of the browser timetable against the game's C++ planner. Requires Node."""
import json
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "Tools"))
from field_transport import Packet, network, schedule


def compare():
    stations, arcs = network()
    ports = [i for i,s in enumerate(stations) if s[2] >= 0]
    assert len(ports) == 326 and 144 in ports
    cases = []
    for day, second in [(1,29220), (3,43200), (4,84720), (364,86340), (0,0)]:
        cases.extend((144, v, day, second) for v in ports if v != 144)
    rng = random.Random(145)
    district = [[i for i in ports if stations[i][2] == gu] for gu in range(25)]
    for group in district:
        for target in district:
            a = rng.choice(group)
            b = rng.choice(target)
            cases.append((a,b,rng.randrange(365),60*rng.randrange(1440)))
    cases.extend([(144,317,127,29700),(48,31,60,86340),(317,137,10,19980),(0,0,1,0)])
    binary = bytearray(struct.pack("<ii",len(stations),len(arcs)))
    for a,b,metres,*_ in arcs:
        binary.extend(struct.pack("<iii",a,b,metres))
    binary.extend(Packet("Timetable").data)
    binary.extend(struct.pack("<i",len(cases)))
    for case in cases:
        binary.extend(struct.pack("<4i",*case))
    with tempfile.TemporaryDirectory() as tmp:
        executable = Path(tmp)/"planner"
        subprocess.run(["clang++","-O2","-std=c++20","-Wall","-Wextra","-Werror",
                        str(root/"Tests/field_planner.cpp"),"-o",str(executable)],check=True)
        data = subprocess.run([str(executable)], input=binary, capture_output=True, check=True).stdout
    reference = [json.loads(row) for row in data.splitlines()]
    template = (root/"Tools/field_transport.html").read_text()
    js = ('const {stations,arcs,trips,patterns,calendar,cases}=JSON.parse(require("fs").readFileSync(0,"utf8"));\n'
          + template[template.index("const walks="):template.index("const format=")]
          + "console.log(JSON.stringify(cases.map(q=>journey(...q))))")
    payload = dict(stations=stations, arcs=arcs, cases=cases, **schedule())
    result = subprocess.run(["node","-e",js],input=json.dumps(payload).encode(),stdout=subprocess.PIPE,check=True)
    measured = json.loads(result.stdout)
    assert len(reference) == len(measured) == len(cases)
    for query, expected, actual in zip(cases,reference,measured):
        assert expected == actual and (expected or query[0] == query[1]), query
    print("Matched",len(measured),"journeys including all 625 district pairs and",sum(map(len,reference)),"steps")


if __name__ == "__main__":
    compare()
