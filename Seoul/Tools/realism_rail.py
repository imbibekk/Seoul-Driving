"""Regenerate the outer viaducts from the game OSM station links.

Supply the seoul-drive root and the --fitted text output of Tests/LevelSources.cpp.
Kakao Roadview is used for cross-section review only. Heights, support locations,
offsets between the two tracks, terminal roofs and sound barriers are model fits.
"""

import argparse
import hashlib
import json
import struct
import zlib
from pathlib import Path

import numpy as np
import shapely as g

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("atlas", type=Path)
parser.add_argument("fitted", type=Path)
parser.add_argument("--check", action="store_true")
args = parser.parse_args()
BASE = Path(__file__).resolve().parents[1]
DB = BASE / "Content/Metro"
source_file = (args.atlas / "public/data/seoul-subway.json").read_bytes()
net = json.loads(source_file)
ref = json.loads((BASE / "Reference/Metro/Rail.json").read_bytes())
assert hashlib.sha256(source_file).hexdigest() == ref["sha256"]
world = (DB / "world.bin").read_bytes()
dem = np.frombuffer(world, "<f4", offset=len(world) - 841 * 721 * 4).reshape(721, 841)
x0, y0, step, _, _ = struct.unpack_from("<5i", world, len(world) - 841 * 721 * 4 - 20)


def ground(xy):
    a = (xy[:, 0] - x0) / step
    b = (xy[:, 1] - y0) / step
    i, j = a.astype(int), b.astype(int)
    a -= i
    b -= j
    return (1 - b) * ((1 - a) * dem[j, i] + a * dem[j, i + 1]) + b * (
        (1 - a) * dem[j + 1, i] + a * dem[j + 1, i + 1]
    )


def smooth(x, sd):
    r = int(3 * sd)
    w = np.exp(-0.5 * (np.arange(-r, r + 1) / sd) ** 2)
    return np.convolve(
        np.pad(x, r, mode="reflect", reflect_type="odd"), w / w.sum(), "valid"
    )


def length(x):
    return np.r_[0.0, np.cumsum(np.linalg.norm(np.diff(x[:, :2], axis=0), axis=1))]


def normals(xy):
    axis = np.gradient(xy, axis=0)[:, ::-1] * [-1, 1]
    return axis / np.linalg.norm(axis, axis=1)[:, None]


def centreline(data, line):
    s = length(data)
    t = np.arange(0, s[-1], 1.0)
    xy = np.stack([smooth(np.interp(t, s, col), 15) for col in data.T[:2]], axis=1)
    side = normals(xy)
    points = g.points(xy)
    offset = np.zeros(len(xy))
    for pair in net["tracks"]:
        if pair["line"] != line or pair["kind"] != 2:
            continue
        track = g.LineString(np.asarray(pair["points"])[:, :2])
        dist = g.distance(track, points)
        ids = np.flatnonzero((dist > 2.8) & (dist < 5.8))
        if not len(ids):
            continue
        pr = g.get_coordinates(
            g.line_interpolate_point(track, g.line_locate_point(track, points[ids]))
        )
        v = ((pr - xy[ids]) * side[ids]).sum(axis=1)
        fit = abs(v) > 2.6
        offset[ids[fit]] = v[fit] * 0.5
    return xy + smooth(offset, 29)[:, None] * side, np.interp(t, s, data[:, 3])


def source(n):
    line = "2" if n < 4 else "4"
    links = net["lines"][line]["links"]
    segment = [
        "잠실나루|잠실",
        "뚝섬|한양대",
        "대림|신도림",
        "신대방|신림",
        "불암산|별내별가람",
        "창동|쌍문",
    ][n]
    q = ref["corridors"][n // 2]
    k = 0 if n % 2 == 0 else -1
    station = q["stops"][k]
    data = links[segment]
    if n == 1:
        # The north end of the Hanyang platform is inside the station
        # footprint. Continue the platform under its roof as far as the
        # transition to the covered way.
        station_link = links["한양대|왕십리"]
        data = (
            data + station_link[1:2] + [station_link[2][:2] + [0, 0]] + station_link[2:]
        )
    if n == 4:
        data = [station["input_xy"] + [2, 13]] + data
    raw = np.array(data[: next(i for i, p in enumerate(data) if p[2] == 1)])
    axis, up = centreline(raw, line)
    existing = np.array(q["track_xyz"])[:: 1 if k else -1]
    cut = 22 if n == 1 else 0
    if cut:
        existing = existing[:-cut]
    origin = existing[-1, :2]
    axis0 = existing[-1, :2] - existing[-2, :2]
    axis0 /= np.linalg.norm(axis0)
    idx = np.linalg.norm(axis - origin, axis=1).argmin()
    xy = axis[idx:].copy()
    # Buramsan has a real gap between consecutive OSM links. Anchor
    # both sections on their measured alignments. Limit the short extrapolation
    # on the Ssangmun side to the last section clear of the service street.
    if n == 1:
        xy = xy[:-22]
        up = up[:-22]
    if n == 4:
        xy = xy[:-8]
        up = up[:-8]
    if n == 5:
        xy = xy[:-13]
        up = up[:-13]
        xy += (
            normals(xy)
            * np.interp(length(xy), [0, 165, 250, 300], [0, 0, 0.7, 0.7])[:, None]
        )
    s = length(xy)
    w = np.minimum(1.0, s / np.minimum(112.0, s[-1] * 0.67))
    # Distribute the difference in position and tangent over the first span.
    v = (xy[3] - xy[0]) / s[3]
    xy += (origin - xy[0]) * ((1 - w) * (1 - w) * (1 + 2 * w))[:, None] + (
        axis0 - v
    ) * (s * (1 - w) ** 2)[:, None]
    # The two-track model is slightly wider than the centreline pair.
    # Bend away from the narrow road that runs alongside the falling slab
    # near Sillim, retaining the original end and the source portal direction.
    if n == 3:
        delta = np.interp(
            s, [0, 838, 961, 1022, 1080, 1142, 1200], [0, 0, 2.81, 2.78, 2.16, 0.6, 0]
        )
        xy += normals(xy) * smooth(delta, 19)[:, None]
        xy = xy[:-5]
        up = up[:-5]
    return segment, existing, cut, xy, up[idx:]


roads = np.loadtxt(args.fitted)
assert len(roads) > 550000 and roads.shape[1] == 16


def localRoads(xy):
    lo, hi = xy.min(0) - 100, xy.max(0) + 100
    sel = roads[
        np.all((roads[:, 4:6] >= lo) & (roads[:, 4:6] <= hi), axis=1)
        & ((roads[:, 11].astype(int) & 1) == 0)
    ]
    pos = sel[:, [4, 5, 7, 8]].reshape(-1, 2, 2)
    cr = g.linestrings(pos)
    line = g.LineString(xy)
    keep = (g.distance(line, cr) < sel[:, 10] * 0.5 + 38.0) & (g.length(cr) > 0.02)
    return sel[keep], cr[keep]


def buildings(xy):
    shape = g.LineString(xy)
    items = []
    geo = []
    asphalt = []
    for f in sorted(DB.glob("*[0-9]_*[0-9].bin")):
        i, j = map(int, f.stem.split("_"))
        x, y = i * 1000, j * 1000
        if g.distance(shape, g.box(x, y, x + 1000, y + 1000)) > 100:
            continue
        data = zlib.decompress(f.read_bytes()[4:])
        off = 50816
        (count,) = struct.unpack_from("<i", data, off)
        off += 4
        for a in range(count):
            h, kind, n, verts, tri, outline = struct.unpack_from("<fiiiii", data, off)
            off += 20 + 4 * n
            pts = np.frombuffer(data, "<f4", count=outline * 2, offset=off).reshape(
                -1, 2
            )
            off += verts * 8 + tri * 4
            p = (pts.min(0) + pts.max(0)) * 0.5
            if np.any(p < xy.min(0) - 250) or np.any(p > xy.max(0) + 250):
                continue
            poly = g.Polygon(pts)
            if g.distance(poly, shape) > 40.0:
                continue
            items.append((i, j, a, h, kind, *p))
            geo.append(poly)
        (count,) = struct.unpack_from("<i", data, off)
        off += 4
        for _ in range(count):
            w, flags, _lanes, n = struct.unpack_from("<fiii", data, off)
            off += 16
            pts = np.frombuffer(data, "<f4", count=n * 3, offset=off).reshape(-1, 3)
            off += 12 * n
            if len(pts) < 2:
                continue
            edge = g.LineString(pts[:, :2])
            if edge.distance(shape) < 44:
                asphalt.append(edge.buffer(w * 0.5 + (1.76 if flags & 1 else 2.24)))
    return np.asarray(items), np.asarray(geo), asphalt


def deckFloor(xy, sel, rails):
    pt = g.points(xy)
    edge = sel[:, 10] * 0.5
    q, k = g.STRtree(pt).query(rails, predicate="dwithin", distance=edge + 5.32)
    t = g.line_locate_point(rails[q], pt[k], normalized=True)
    z = sel[q, 6] * (1.0 - t) + sel[q, 9] * t
    deck = np.full(len(xy), -999.0)
    np.maximum.at(deck, k, z + 7.68)
    return deck, sel[q, 1].astype(int), k


def vertical_curve(step, pick, guide, minimum, initial, end):
    """Fit only Z. Limit changes in grade across a 19.8 m coach.

    Match the supplied alignment, subject to clearance of each intervening
    road sample and the previous approach tangent. Absolute deviation keeps
    flat platform lengths flat instead of changing the whole corridor.
    """
    from scipy.optimize import linprog
    from scipy.sparse import coo_matrix

    at = step[pick]
    size = len(at)
    rows, cols, values, rhs = [], [], [], []

    def rule(high, *weights):
        for j, coefficient in weights:
            rows.append(len(rhs))
            cols.append(j)
            values.append(coefficient)
        rhs.append(high)

    for j, z in enumerate(guide[pick]):
        for sign in [-1.0, 1.0]:
            rule(sign * z, (j, sign), (j + size, -1.0))
            if j == 0:
                continue
            length = at[j] - at[j - 1]
            rule(0.042 * length, (j, sign), (j - 1, -sign))
            if j == 1:
                rule(0.0015 + sign * initial, (1, sign / length), (0, -sign / length))
            else:
                left = at[j - 1] - at[j - 2]
                rule(
                    0.0009 * 0.5 * (left + length),
                    (j, sign / length),
                    (j - 1, -sign * (1 / left + 1 / length)),
                    (j - 2, sign / left),
                )
    for i, height in enumerate(minimum):
        j = max(1, np.searchsorted(at, step[i]))
        f = (step[i] - at[j - 1]) / (at[j] - at[j - 1])
        rule(-height, (j - 1, f - 1), (j, -f))
    bounds = [(guide[0], guide[0])] + [(None, None)] * (size - 1) + [(0, None)] * size
    if end == 1:
        for i in np.flatnonzero(at >= 845):
            bounds[i] = (-10.26, -10.26)
    matrix = coo_matrix((values, (rows, cols)), shape=(len(rhs), 2 * size)).tocsr()
    cost = np.r_[np.zeros(size), 1.0 + np.arange(size) * 1.0e-5]
    outcome = linprog(cost, A_ub=matrix, b_ub=rhs, bounds=bounds, method="highs-ds")
    if not outcome.success:
        raise ValueError((end, outcome.message))
    return np.interp(step, at, outcome.x[:size])


def profile(n):
    segment, old, cut, xy, up = source(n)
    terrain = ground(xy)
    rr, geo = localRoads(xy)
    floor, _ways, _pos = deckFloor(xy, rr, geo)
    step = length(xy)
    # The source carries categorical bridge and tunnel heights, not a
    # continuous vertical profile. Fit to the terrain and the top of every
    # nearby carriageway, including grade separated road intersections.
    bound = np.maximum(terrain + 0.32, floor)
    z = terrain + up
    if n == 0:
        # Start the descent after the last road crossing.
        z = np.minimum(z, terrain[-1] + 0.76 + 0.040 * (step[-1] - step))
    if n == 1:
        # Platform in the mapped station shell, protected from the rise
        # in the hillside DEM and under the approaching campus.
        z[step > 829] = -10.26
        bound[step > 845] = np.maximum(bound[step > 845], -10.26)
    # Keep the join and its initial gradient. Smooth the envelope, then
    # re-apply the bounds at full resolution before decimating to four metres.
    start = old[-1, 2]
    slope = (start - old[-2, 2]) / np.linalg.norm(old[-1, :2] - old[-2, :2])
    change = np.clip(step / 84, 0.0, 1.0)
    z += ((start + slope * step) - z) * (1.0 - change) ** 2

    def spread(top):
        for run in [1, -1]:
            s = step[::run] * run
            u = top[::run]
            u[:] = np.maximum.accumulate(u + 0.042 * s) - 0.042 * s
        return top

    lower = spread(bound.copy())
    assert lower[0] < start + 0.005
    z = spread(np.maximum(z, lower))
    z = np.minimum(z, start + step * 0.042)
    z[0] = start
    z = smooth(z, 24)
    z = spread(np.maximum(z, lower))
    z = np.minimum(z, start + step * 0.042)
    assert abs(z[0] - start) < 0.02
    pick = np.unique(np.r_[0 : len(xy) - 1 : 4, len(xy) - 1])
    if pick[-1] - pick[-2] < 2:
        pick = np.delete(pick, -2)
    z = vertical_curve(step, pick, z, bound, slope, n)
    data = np.column_stack((xy, z))[pick]
    q = length(data)
    step[-1]
    at = np.interp(step, step[pick], data[:, 2])
    bend = np.diff(
        np.unwrap(
            np.arctan2(
                *np.diff(np.vstack((old[-2:, :2], data[1:, :2])), axis=0).T[::-1]
            )
        )
    )
    assert min(np.diff(q) / np.maximum(1e-8, abs(bend))) > 85.0
    print(
        segment,
        len(data),
        "profile",
        np.round([z[0], z[-1], z[-1] - terrain[-1], z.max()], 1),
        "room",
        round(min(at - floor) + 7.68, 2),
        "Rmin",
        round(min(np.diff(q) / np.maximum(1e-8, abs(bend)))),
    )
    return segment, old, cut, xy, terrain, rr, geo, data


def fit(n):
    segment, old, cut, xy, _terrain, rr, geo, data = profile(n)
    b, p, surface = buildings(xy)
    ss = length(data)
    d = np.arange(0, ss[-1], 0.4)
    q = np.column_stack([np.interp(d, ss, k) for k in data.T])
    # Require headroom across the full slab. Check the actual piecewise
    # linear track, not a straight chord joining the two stops.
    floor, _ways, _k = deckFloor(q[:, :2], rr, geo)
    if min(q[:, 2] - floor) < -0.2:
        raise ValueError((segment, min(q[:, 2] - floor), d[(q[:, 2] - floor).argmin()]))
    gap = q[:, 2] - ground(q[:, :2])
    # Bound the existing station on the Hanyang approach. On Buramsan
    # the first few metres are below the last platform of the old track.
    hit, sample = g.STRtree(g.points(q[:, :2])).query(
        p, predicate="dwithin", distance=5.38
    )
    heights = ground(b[:, 5:7]) + b[:, 3]
    low = set(hit[heights[hit] + 2.6 >= q[sample, 2]])
    assert {tuple(row[:3].astype(int)) for row in b[sorted(low)]} == (
        {(5, 2, 4)} if n == 1 else set()
    )
    # Place either a single column or a transverse bent. Protect the full
    # road and footway envelope, also the surveyed walking routes and every
    # building. A column is only accepted off the carriageway.
    routes = json.loads((BASE / "Reference/Metro/Shift.json").read_bytes())
    routes = [g.LineString(r["path"]) for r in routes]
    route = g.LineString(xy)
    limits = [poly.buffer(1.75) for poly in p] + surface
    limits.extend(road.buffer(row[10] * 0.5 + 2.24) for road, row in zip(geo, rr))
    limits.extend(line.buffer(3.2) for line in routes if g.distance(route, line) < 50.0)
    blocked = g.STRtree(limits)
    u = normals(q[:, :2])

    def free(j, x):
        pt = g.Point(q[j, :2] + x * u[j])
        return not len(blocked.query(pt, predicate="intersects"))

    start = 19 if n != 1 else 23
    end = d[gap > 3.42][-1]
    if n == 1:
        end = min(836.0, end)
    posts = []
    for a in np.arange(start, end, 34.5):
        choices = []
        for shift in [0, -2, 2, -5, 5, -8, 8, -11, 11, -14, 14]:
            j = round((a + shift) / 0.4)
            if (
                j < 0
                or j >= len(d)
                or d[j] > end
                or gap[j] < 3.4
                or (posts and d[j] - posts[-1][0] < 17)
            ):
                continue
            for offset in [0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6]:
                if free(j, offset):
                    choices.append((abs(shift) + abs(offset) * 1.8, j, offset, offset))
                    break
            if gap[j] > 8.5:
                pair = [
                    next((m * sign for m in range(5, 23) if free(j, m * sign)), None)
                    for sign in [-1, 1]
                ]
                if all(pair):
                    choices.append(
                        (12 + 0.55 * (pair[1] - pair[0]) + abs(shift), j, *pair)
                    )
        if choices:
            _, j, left, right = min(choices)
            posts.append((d[j], left, right))
    gaps = np.diff([0] + [a for a, x, y in posts] + [end])
    print(
        "  piers",
        len(posts),
        "max span",
        int(max(gaps)),
        "from",
        round(sum(gaps[: np.argmax(gaps)])),
        "min height",
        round(min(gap), 2),
    )
    assert posts and max(gaps) < 70 and min(gap) > 0.15
    assert min(np.diff(length(data))) >= 1.0
    assert max(abs(np.diff(data[:, 2]) / np.diff(length(data)))) < 0.044

    return segment, old, cut, data, posts


def compile_all():
    out = [
        "// Generated by Tools/realism_rail.py. Coordinates in the local metre frame.",
        "// The OSM source is pinned by Reference/Metro/Rail.json.",
        "#pragma once",
        "namespace SeoulRailEnds {",
        "struct Vector {double x,y,z;};",
        "struct Section {int index,remove,points,bents;Vector start;const Vector* path;const Vector* columns;};",
    ]
    ends = []
    total = 0
    for n in range(6):
        name, prior, remove, p, posts = fit(n)

        def point(row):
            return "{" + ",".join(f"{v:.4f}" for v in row) + "}"

        out.extend(["// " + name, f"inline constexpr Vector track{n}[]={{"])
        out.extend(" " + point(row) + "," for row in p[1:])
        out.extend(["};", f"inline constexpr Vector piers{n}[]={{"])
        out.extend(" " + point(row) + "," for row in posts)
        out.append("};")
        total += length(p)[-1] - 4 * remove
        ends.append(
            " {"
            + f"{n},{remove},{len(p) - 1},{len(posts)},{point(prior[-1])},track{n},piers{n}"
            + "},"
        )
    out += ["inline constexpr Section endRuns[]={"] + ends + ["};", "}"]
    print(f"Added {total:.1f} track metres")
    path = BASE / "Source/Seoul/Private/MetroRailEndData.inl"
    data = ("\n".join(out) + "\n").encode()
    if args.check:
        if path.read_bytes() != data:
            raise SystemExit("Stale track export")
    else:
        path.write_bytes(data)


if __name__ == "__main__":
    compile_all()
