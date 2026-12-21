"""Fit a path envelope to the sampled Unreal colliders. Never discard a real building to clear a route."""
from itertools import groupby
import struct
import zlib

import numpy as np

BLOCKED = 128


def preferred(mask):
    # Keep a margin inside a clear band. Bias toward the original lane.
    candidates = [i for i in range(1, 64) if (mask >> i) & 1]
    def cost(i):
        room = ((mask >> (i-1)) & 7).bit_count()
        return abs(i-32) + 1.1*(3-room)
    return min(candidates, key=cost)-32


def measure(output, nodes, arcs, flags):
    source = output/'RoadSpace.z'
    if not source.exists():
        return []
    data = zlib.decompress(source.read_bytes())
    header, count = struct.unpack_from('<II', data)
    assert header in (0x314A4C50,0x324A4C50) and count == len(arcs)
    table = np.frombuffer(data, offset=8, dtype=[('edge', '<i4'), ('at', '<u2'), ('mask', '<u8')])
    assert (table['edge'] >= 0).all() and (table['edge'] < len(arcs)).all()
    table = table[np.lexsort((table['at'], table['edge']))]
    lengths = np.linalg.norm(nodes['p'][arcs['a']] - nodes['p'][arcs['b']], axis=1)
    pitch = .60 if header == 0x324A4C50 else 2.
    spacing = lengths / np.ceil(lengths/pitch)
    bands = []
    for edge, group in groupby(table, lambda v: int(v[0])):
        rows = [(int(i), int(mask)) for _, i, mask in group]
        # Abstain when a passenger car has no measured position on this link.
        if any(mask == 0 for _, mask in rows):
            flags[edge] |= BLOCKED
            continue
        start, shared = rows[0]
        prev = start
        offset = len(bands)
        for i, mask in rows[1:]:
            if (i-prev)*pitch > 10. or not (mask & shared):
                bands.append((edge, start*spacing[edge], (prev+1)*spacing[edge], .5*preferred(shared)))
                start, shared = i, mask
            else:
                shared &= mask
            prev = i
        bands.append((edge, start*spacing[edge], (prev+1)*spacing[edge], .5*preferred(shared)))
        # Two incompatible lateral shifts in quick succession would require a swerve.
        for i in range(offset+1, len(bands)):
            if (bands[i][1] - bands[i-1][2]) < 1.7*abs(bands[i][3]-bands[i-1][3]):
                flags[edge] |= BLOCKED
                del bands[offset:]
                break
    return bands
