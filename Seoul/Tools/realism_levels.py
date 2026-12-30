"""Fit elevated road profiles against Unreal lane-pair measurements.

Build Tests/LevelSources.cpp first. It emits the active graph just before
the offsets are loaded. All lengths are in metres. XY positions and traffic
permissions are immutable. These are model offsets, not survey elevations.
"""
from argparse import ArgumentParser
from collections import defaultdict
import csv
from heapq import heapify, heappop, heappush
from pathlib import Path

import numpy as np
from pilot_samil import meshes

BASE = Path(__file__).resolve().parents[1]
GROUND = BASE / "Reference/Pilot/Grounding"
HEADER = BASE / "Source/Seoul/Private/MetroLevelData.inl"
# A procedural road slab hangs below the drivable surface. This target is
# used to separate fully modelled traffic, never as a posted height limit.
SPACE, RESERVE = 5.75, .31


class Graph:
    def __init__(self, src):
        export = np.loadtxt(src)
        ids = export[:, 0].astype(int)
        assert np.all(np.diff(ids) > 0) and export.shape[1] == 16
        self.edges = np.zeros((ids[-1] + 1, 16))
        self.edges[ids] = export
        self.ends = self.edges[:, 2:4].astype(int)
        self.xy = self.edges[:, [4, 5, 7, 8]].reshape(-1, 2, 2)
        self.p = np.zeros((self.ends.max() + 1, 3))
        for i in range(2):
            self.p[self.ends[ids, i]] = export[:, 4+i*3:7+i*3]
        self.z = self.p[:, 2]
        self.length = np.linalg.norm(self.xy[:, 0] - self.xy[:, 1], axis=1)
        self.flags = self.edges[:, 11].astype(int)
        self.span = (self.flags & 2) != 0
        self.deck_keys = self.edges[:, 15] != 0

    def point(self, k, xy):
        i, j = self.ends[k]
        t = np.dot(xy - self.p[i, :2], self.p[j, :2] - self.p[i, :2]) / self.length[k]**2
        return np.clip(t, 0., 1.)

    def crossings(self):
        with (GROUND / "Span baseline.csv").open() as src:
            rows = list(csv.DictReader(src))
        assert len(rows) == 1154 and len(set((r["upper"], r["lower"]) for r in rows)) == len(rows)
        for r in rows:
            a = int(r["upper"])
            b = int(r["lower"])
            if a == 114739:
                b = {687901: 685217, 687902: 685303}[b]
            assert self.span[a] and not self.span[b]
            assert self.edges[a, 1] == int(r["way"]) and self.edges[b, 1] == int(r["below"])
            pos = np.array([float(r["east"]), float(r["south"])])
            f = self.point(a, pos)
            g = self.point(b, pos)
            h = self.z[self.ends[a]] @ np.array([1-f, f])
            low = self.z[self.ends[b]] @ np.array([1-g, g])
            # A deck clamped against the original ground may start below
            # its visible road. Include the hidden part before separating it.
            hidden = float(np.clip(float(r["center_m"]) - (h-low), 0., 3.))
            yield a, b, float(r["minimum_m"]), hidden, g

    def solve(self):
        targets = list(self.crossings())
        need = np.zeros_like(self.z)
        for top, bottom, gap, hidden, _ in targets:
            if gap < SPACE:
                ids = self.ends[top]
                need[ids] = np.maximum(need[ids], SPACE + RESERVE - gap + hidden)
        nearby = np.unique(np.floor(self.p[need > 0, :2]/250.).astype(int), axis=0)
        codes = [(a+i)*4096+b+j for a, b in nearby for i in range(-1, 2) for j in range(-1, 2)]
        selected = np.isin(np.floor(self.p[:, 0]/250)*4096 + np.floor(self.p[:, 1]/250), codes)
        neighbours = defaultdict(dict)
        valid = self.length > 1.e-5
        # Never increase an existing steep grade. Keep the new approach
        # gradient below 9.2%, measured on the source graph's centreline.
        # Two short, single-lane access ramps descend into the Hwanghak
        # parking structure. Keep the steeper limit off public roads.
        ramps = np.isin(self.edges[:, 1], [379730336, 899452746])
        allowed = np.maximum(self.length*np.where(ramps, .14, .092), np.abs(np.diff(self.z[self.ends], axis=1)[:, 0]))
        for k in np.flatnonzero(selected[self.ends].any(axis=1) & valid):
            a, b = self.ends[k]
            neighbours[a][b] = neighbours[b][a] = allowed[k]

        def spread(heights):
            queue = [(heights[i], i) for i in neighbours]
            heapify(queue)
            while queue:
                height, i = heappop(queue)
                if height > heights[i]:
                    continue
                for j, allowance in neighbours[i].items():
                    if heights[j] > height + allowance + 1.e-9:
                        heights[j] = height + allowance
                        heappush(queue, (heights[j], j))
            return heights

        # Keep the authored entrances to underground passages stationary.
        # For stacked interchanges allow a landing above a different
        # underpass to rise only as far as that underpass can accommodate.
        cap = self.z + 8.
        fixed = np.unique(self.ends[(self.flags & 64) != 0])
        cap[fixed] = self.z[fixed]
        for top, bottom, gap, hidden, _ in targets:
            if gap < SPACE:
                ids = self.ends[bottom]
                cap[ids] = self.z[ids]
        cap = spread(cap)
        for iteration in range(12):
            offset = -spread(-np.minimum(self.z + need, cap)) - self.z
            extra = False
            for top, bottom, gap, hidden, t in targets:
                u, v = self.ends[bottom]
                if not (offset[u] > .001 or offset[v] > .001):
                    continue
                approach = offset[u] + t*(offset[v]-offset[u])
                allowance = min(.5, (self.edges[top, 10]*.5+2.) / self.length[bottom])
                approach = min(max(offset[u], offset[v]), approach + allowance*abs(offset[u]-offset[v]))
                margin = SPACE + RESERVE + hidden + approach - gap
                ids = self.ends[top]
                if (np.minimum(margin, cap[ids]-self.z[ids]) > need[ids]+.005).any():
                    extra = True
                    need[ids] = np.maximum(need[ids], margin)
            if not extra:
                break
        else:
            raise ValueError("A stack has no grade-continuous solution")
        # Equality at shared road ends is essential, including tile edges.
        offset[np.abs(offset) < .00001] = 0.
        offset = np.round(offset, 5)
        assert offset.min() >= 0. and offset.max() <= 8. and offset[fixed].max() == 0.
        new = self.z + offset
        assert np.all(np.abs(new[self.ends[:, 0]]-new[self.ends[:, 1]])[valid] <= allowed[valid]+.00003)
        active = (offset[self.ends].max(axis=1) > 0) & valid
        return offset, active

    def mesh_keys(self, raised):
        """Find the exact rendered legs for decks without an existing binding."""
        def key(k):
            return tuple(np.rint(self.xy[k].ravel()*1000).astype(int))

        deck_ids = {key(k): k for k in np.flatnonzero(raised & self.span)}
        pending, bindings = {}, []
        for endpoints, k in deck_ids.items():
            reverse = endpoints[2:] + endpoints[:2]
            if self.deck_keys[k] or (reverse in deck_ids and self.deck_keys[deck_ids[reverse]]):
                continue
            pending.setdefault(tuple((self.xy[k].mean(axis=0)//1000).astype(int)), []).append(k)
        for tile, edges in sorted(pending.items()):
            todo = set(edges)
            pairs = self.xy[edges]
            # The original tile split on Songpa-daero differs by 1.95 cm
            # from the routing seam. Require both endpoints within 4 cm.
            for mesh, (_, flags, _, pts) in enumerate(meshes(f"{tile[0]}_{tile[1]}")):
                if flags & 3 != 2:
                    continue
                for j in range(1, len(pts)):
                    ends = pts[j-1:j+1, :2]
                    def near(line):
                        return np.flatnonzero(np.max(np.sum((pairs-line)**2, axis=2), axis=1) < .04**2)
                    forward, reverse = near(ends), near(ends[::-1])
                    if not len(forward)+len(reverse):
                        continue
                    assert len(forward) <= 1 and len(reverse) <= 1
                    for i in list(forward)+list(reverse):
                        todo.remove(edges[i])
                    signed = edges[forward[0]] if len(forward) else -1-edges[reverse[0]]
                    bindings.append((*tile, mesh, j, signed))
            if todo:
                raise ValueError(f"Unregistered roads in {tile}: {sorted(todo)}")
        return bindings

    def compile(self):
        offset, active = self.solve()
        bindings = self.mesh_keys(active)
        output = ["// Generated by Tools/realism_levels.py from Span baseline.csv and the local lane graph.",
                  "inline constexpr NodeShift shifts[]={"]
        for i in np.flatnonzero(offset):
            x, y, z = self.p[i]
            output.append(f" {{{i},{x:.4f},{y:.4f},{z:.5f},{offset[i]:.5f}}},")
        output.append("};\ninline constexpr MeshTie ties[]={")
        for row in bindings:
            output.append(" {" + ",".join(map(str, row)) + "},")
        output.append("};\ninline constexpr GroundBand ramps[]={")
        seen = set()
        for k in np.flatnonzero(active & ~self.span):
            a, b = self.ends[k]
            if (b, a) in seen:
                continue
            seen.add((a, b))
            output.append(f" {{{k},{a},{b},{int(self.edges[k,1])}ULL}},")
        output.append("};\ninline constexpr Underpass openings[]={")
        for a, b, gap, hidden, t in self.crossings():
            if self.flags[b] & 64:
                continue
            ceiling = max(0., gap + min(offset[self.ends[a]]) - hidden - SPACE - .22)
            if ceiling >= max(offset):
                continue
            distance = self.length[b]*t
            # Protect the full lower strip including the approach to the
            # underside. Walls and piers must not lift its pavement.
            pad = self.edges[a, 10]*.5 + 6.
            lo, hi = max(0., distance - pad), min(self.length[b], distance + pad)
            output.append(f" {{{b},{lo:.4f},{hi:.4f},{ceiling:.4f}}},")
        output.append("};")
        print(f"{np.count_nonzero(offset)} nodes, {np.count_nonzero(active)} directed links, "
              f"{len(bindings)} extra deck spans, {len(seen)} ground bands, peak {offset.max():.3f} m")
        return "\n".join(output) + "\n"


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("graph", type=Path)
    cli.add_argument("--generate", action="store_true")
    args = cli.parse_args()
    source = Graph(args.graph).compile()
    if args.generate:
        HEADER.write_text(source)
    elif HEADER.read_text() != source:
        cli.error("Vertical profile changed. Check the measurements before regenerating")
