"""Measure the carriage envelope on the six additional track approaches.

Rail.json and rail.bin are preserved for the original alignment audit.
Read the new points from the same generated include file as the game.
"""

import json
import re
from pathlib import Path

import numpy as np

BASE = Path(__file__).resolve().parents[1]
encoded = (BASE / "Source/Seoul/Private/MetroRailEndData.inl").read_text()
alignments = json.loads((BASE / "Reference/Metro/Rail.json").read_text())["corridors"]


def distance(p):
    return np.r_[0.0, np.cumsum(np.linalg.norm(np.diff(p[:, :2], axis=0), axis=1))]


def xyz(src):
    return np.array(
        [
            [float(v) for v in triple.split(",")]
            for triple in re.findall(r"\{([-\d.,]+)\}", src)
        ]
    )


def load(n):
    cols = encoded.split("Section endRuns[]={")[1].split("};")[0].strip().splitlines()
    which, cut, size, pier = map(int, cols[n].strip(" {").split(",")[:4])
    assert which == n
    path = xyz(encoded.split(f"Vector track{n}[]={{")[1].split("};")[0])
    supports = xyz(encoded.split(f"Vector piers{n}[]={{")[1].split("};")[0])
    assert len(path) == size and len(supports) == pier
    return path, cut


def audit(i, geo):
    a, pre = load(2 * i)
    b, post = load(2 * i + 1)
    old = np.array(geo["track_xyz"])
    assert not pre
    points = np.vstack((a[::-1], old[: len(old) - post], b))
    arc = distance(points)
    arc -= arc[len(a)]
    stops = [v["chainage"] for v in geo["stops"]]
    if i == 0:
        delta = np.linalg.norm(points[:, :2] - [5883.4, 2034.1], axis=1)
        stop = np.argmin(delta)
        assert delta[stop] <= 2.8
        stops.append(arc[stop])

    def at(s):
        return np.array([np.interp(s, arc, c) for c in points.T]).T

    def right(s):
        direction = at(s + 5) - at(s - 5)
        return (
            direction[:, [1, 0, 2]]
            * [-1, 1, 0]
            / np.linalg.norm(direction, axis=1)[:, None]
        )

    stations = np.arange(arc[0] + 13.0, arc[-1] - 13.0, 0.25)
    margin = [(1e6, 0.0)] * 3
    for side in (-1, 1):

        def rail(s, side=side):
            return at(s) + side * right(s) * 2.32

        start, end = rail(stations - 6.54), rail(stations + 6.54)
        centre = (start + end) * 0.5
        direction = (end - start) / np.linalg.norm(end - start, axis=1)[:, None]
        for offset in (-9.72, -6.42, -2.14, 0.0, 2.14, 6.42, 9.72):
            pos = centre + direction * offset
            s = stations + offset
            track = at(s)
            radial = ((pos - track) * right(s)).sum(axis=1) * side
            platform = np.min(np.abs(s[:, None] - stops), axis=1) < 72.3
            outer = np.where(platform, 4.09, 4.69) - radial - 1.585
            mast = radial - 1.585 - 0.095
            vertical = 0.05 - abs(pos[:, 2] - track[:, 2])
            for k, trial in enumerate([outer, mast, vertical]):
                j = trial.argmin()
                margin[k] = min(margin[k], (float(trial[j]), float(s[j])))
    print(
        i,
        len(stations) * 2,
        "centres, outer and inner margins, vertical residual at chainage",
        np.round(margin, 4).tolist(),
    )
    return np.array([x[0] for x in margin])


sweeps = [audit(i, item) for i, item in enumerate(alignments)]
assert np.all(np.asarray(sweeps) > [0.015, 0.38, 0.0])
