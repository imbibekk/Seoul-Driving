"""Export the game's actual bus map as an offline stop and drivable route finder."""
from pathlib import Path
import json
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
META = ROOT / "Reference"
DATA = ROOT / "Content/Metro/Field"


def load(rel):
    return json.loads((META / rel).read_bytes())


def cards(*, full_archive=False):
    packed = (DATA / "Bus.bin").read_bytes()
    raw = zlib.decompress(packed[4:])
    assert len(raw) == struct.unpack_from("<I", packed)[0]
    glyphs = load("Metro/Shopfronts.json")["glyphs"]
    book = load("Field/Bus.json")
    ptr = 0

    def take(fmt):
        nonlocal ptr
        spec = struct.Struct("<" + fmt)
        fields = spec.unpack_from(raw, ptr)
        ptr += spec.size
        return fields

    def text():
        return "".join(glyphs[g] for g in take(f"{take('B')[0]}H"))

    magic, count = take("ii")
    assert magic == 0x42555333 and count == len(book["lines"])
    result, keys, first_line = [], set(), {}
    for number, title, expected, links, legs in book["lines"]:
        route, size, n = take("iii")
        assert route == number and size == expected
        digits = take(f"{n}s")[0].decode("ascii")
        assert digits.isdigit()
        text()  # Use the unabridged public route title in the browser.
        first_line.setdefault(digits, route)
        rows, seen = [], set()
        for _ in range(size):
            seq, node, ars, gu, x, y, leg, distance, flags, bis, n = take("4i2f5i")
            place = text()
            # Keep every point of the game's verified trace. No synthetic gaps.
            xy = [round(v) for v in take(f"{n*2}f")]
            pace, = take("i")
            take(f"{pace * 12}x")
            assert (route, seq) not in keys and bool(n) == bool(distance)
            keys.add((route, seq))
            if flags & 16:
                assert title.startswith("한강버스") and leg < 0
                if not full_archive:
                    continue
            # coachJumpTo selects the first matching numeric route and the
            # first call with this ARS. Do not give false deep links for loops.
            direct = (ars >= 0 and ars not in seen and first_line[digits] == route
                      and str(int(digits)) == digits and not flags & 8)
            seen.add(ars)
            rows.append([seq, node, ars, gu, x if full_archive else round(x), y if full_archive else round(y), place, leg,
                         distance, flags, bis, int(pace > 0), int(direct), xy])
        if rows:
            assert len(rows) == size and sum(r[7] >= 0 for r in rows) == legs
            assert sum(bool(r[13]) for r in rows) == links
            result.append([number, title, digits, rows])
    assert ptr == len(raw)
    return result


def check(lines):
    rows = [r for *_, calls in lines for r in calls if not r[9] & 8]
    rides = [r for r in rows if r[7] >= 0]
    fits = [r for r in rides if r[9] & 1]
    assert len(lines) == 712 and len(rows) == 37404
    assert len(set(r[1] for r in rows)) == 11009
    assert len(rides) == 4293 and len(set(r[7] for r in rides)) == 4293
    assert len(fits) == 3818 and len(set(r[3] for r in fits)) == 25
    assert sum(r[11] for r in fits) == 3391
    assert all(r[13] and r[8] > 0 and r[10] for r in fits)
    e = next(calls for _, n, _, calls in lines if n == "273")
    s = next(r for r in e if r[2] == 14015)
    assert s[6] == "홍대입구역" and s[7] == 1394 and s[8] == 544 and s[12]
    print(f"{len(lines)} routes, {len(rows)} street calls, {len(fits)} matched rides, "
          f"{sum(r[12] for r in rides)} rides also selectable by route digits and ARS")


def build(dest):
    lines = cards()
    check(lines)
    towns = [g["name"] for g in load("Atlas/Bounds.json")]
    bundle = json.dumps(dict(towns=towns, lines=lines), ensure_ascii=False,
                        separators=(",", ":")).replace("<", r"\u003c")
    dest.mkdir(exist_ok=True, parents=True)
    template = (ROOT / "Tools/field_bus_guide.html").read_text(encoding="utf-8")
    (dest / "Buses.html").write_text(template.replace("__BUS_BUNDLE__", bundle), encoding="utf-8")


if __name__ == "__main__":
    build(Path(sys.argv[1]))
