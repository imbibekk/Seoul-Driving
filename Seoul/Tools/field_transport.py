"""Generate a local journey planner using only the shipped stop, shape and timetable files."""
from array import array
import base64
import json
from pathlib import Path
import struct
import sys
import zlib
from field_bus_guide import DATA, ROOT, load


class Packet:
    def __init__(self, name):
        b = (DATA/(name+".bin")).read_bytes()
        self.data = zlib.decompress(b[4:])
        assert len(self.data) == struct.unpack_from("<I", b)[0]
        self.at = 0

    def take(self, fmt):
        item = struct.Struct("<"+fmt)
        fields = item.unpack_from(self.data, self.at)
        self.at += item.size
        return fields

    def count(self):
        return self.take("I")[0]


def network():
    ref = load("Field/Metro.json")
    f = Packet("Metro")
    magic, n, m = f.take("3I")
    assert magic == 0x524c5932 and n == 341 and m == 774
    nodes = []
    for i in range(n):
        line, code, gu, x, y = f.take("3i2f")
        name = f.take(f"{f.count()}s")[0].decode("utf-8")
        f.take(f"{f.take('B')[0]}H")
        doors = f.count()
        f.take(f"{doors*2}f")
        assert [line, name] == ref["platforms"][i][:2]
        assert gu == ref["platforms"][i][4]
        nodes.append([line, name, gu, round(x), round(y)])
    arcs = [list(f.take("5i")) for _ in range(m)]
    assert arcs == ref["arcs"]
    for arc in arcs:
        size = f.count()
        assert bool(size) == bool(arc[2])
        arc.append([round(x) for x in f.take(f"{2*size}f")])
    assert sum(s[2] >= 0 for s in nodes) == 326
    assert sum(bool(a[5]) for a in arcs) == 662
    return nodes, arcs


def schedule():
    # Match the ordering in MetroSchedule.h, including its tie breaks.
    f = Packet("Timetable")
    magic, arc_count, trains = f.take("3I")
    assert magic == 0x53434831 and arc_count == 662
    calendar = list(f.take("367B"))
    patterns = [[], [], []]
    for arc in range(arc_count):
        for bucket in patterns:
            for _ in range(f.count()):
                start, end, run = f.take("3i")
                assert start < end and run < trains
                bucket.append((start, end, arc, run))
    assert f.at == len(f.data) and sum(map(len, patterns)) == 318034
    data = []
    for records in patterns:
        packed = array("i", (x for record in sorted(records) for x in record))
        assert packed.itemsize == 4
        if sys.byteorder == "big":
            packed.byteswap()
        data.append(base64.b64encode(packed.tobytes()).decode("ascii"))
    return dict(calendar=calendar, trips=trains, patterns=data)


def build(dest):
    nodes, arcs = network()
    source = load("Field/Places.json")
    areas = []
    for num, ko, en, area, center, rings in source["zones"]:
        paths = [[v for x, y in r for v in (round(x), round(y))] for r in rings]
        areas.append([num, ko, en, round(area), center, paths, bool(source["access"].get(str(num)))])
    towns = [t["name"] for t in load("Atlas/Bounds.json")]
    assert len(areas) == 121 and sum(a[-1] for a in areas) == 120
    bundle = dict(towns=towns, stations=nodes, arcs=arcs, areas=areas, **schedule())
    payload = json.dumps(bundle, ensure_ascii=False, separators=(",", ":")).replace("<", r"\u003c")
    html = (ROOT/"Tools/field_transport.html").read_text(encoding="utf-8")
    dest.mkdir(exist_ok=True, parents=True)
    (dest/"Transport.html").write_text(html.replace("__TRANSPORT_DATA__", payload), encoding="utf-8")
    print("Planner includes 326 playable platforms, 318034 scheduled segments and 121 city areas")


if __name__ == "__main__":
    build(Path(sys.argv[1]))
