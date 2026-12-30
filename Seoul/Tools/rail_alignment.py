"""Read the same rail alignment, pier and extension geometry as Unreal."""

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


def alignment(i):
    a, pre = load(2 * i)
    b, post = load(2 * i + 1)
    old = np.array(alignments[i]["track_xyz"])
    assert not pre
    points = np.vstack((a[::-1], old[: len(old) - post], b))
    arc = distance(points)
    arc -= arc[len(a)]
    return points, arc
