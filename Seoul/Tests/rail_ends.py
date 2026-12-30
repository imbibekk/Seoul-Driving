"""Measure the carriage envelope on the six additional track approaches.

Rail.json and rail.bin are preserved for the original alignment audit.
Read the new points from the same generated include file as the game.
"""

import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from realism_platforms import SOURCE, alignments, profile


def audit(i):
    points, arc, rows = profile(i, json.loads(SOURCE.read_text()))
    stops = np.array([q[5] for q in rows])
    halves = np.array([q[6] for q in rows])
    assert np.min(np.diff(stops)) > 720
    grade = abs(np.diff(points[:, 2]) / np.diff(arc))
    assert grade.max() < 0.045
    for deck in rows:
        _, _, a, b, _, station, half, _, _, _, _ = deck
        if not a:
            continue
        on = abs(arc - station) <= half + 3.0
        assert b and on.sum() >= 32 and np.ptp(points[on, 2]) <= 0.012, deck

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
            platform = np.any(np.abs(s[:, None] - stops) < halves + 0.30, axis=1)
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


sweeps = [audit(i) for i in range(len(alignments))]
assert np.all(np.asarray(sweeps) > [0.015, 0.38, 0.0])
