"""Offline PATH.NYA/TCOL asphalt audit for rail-lane planning.

Checks waypoint center and two lateral samples. This is a diagnostic, not a
certification of the full lane-change corridor or a runtime permission mask.
"""
import json
import math
import struct
from pathlib import Path

import numpy as np


def load_triangles(path):
    data = path.read_bytes()
    if struct.unpack_from('<IHH', data) != (0x314C4354, 1, 34):
        raise ValueError('TCOL invalido')
    count = struct.unpack_from('<H', data, 20)[0]
    directory = struct.unpack_from('<I', data, 30)[0]
    triangles = []
    for i in range(count):
        entry = directory + i * 56
        _, vertex_count, ground_count = struct.unpack_from('<3H', data, entry)
        voff, goff = struct.unpack_from('<II', data, entry + 28)
        vertices = np.frombuffer(data, dtype='<i4', count=vertex_count * 3,
                                 offset=voff).reshape(vertex_count, 3).astype(np.float64) / 65536.0
        for f in range(ground_count):
            off = goff + f * 16
            ids = struct.unpack_from('<4H', data, off)
            surface, n = data[off + 10], data[off + 11]
            if surface != 1 or n not in (3, 4) or max(ids[:n]) >= vertex_count:
                continue
            triangles.append(vertices[[ids[0], ids[1], ids[2]]])
            if n == 4:
                triangles.append(vertices[[ids[0], ids[2], ids[3]]])
    if not triangles:
        raise ValueError('TCOL sem triangulos de asfalto')
    return np.asarray(triangles)


def load_paths(path):
    data = path.read_bytes()
    version, count = struct.unpack_from('>II', data)
    if version != 1 or count < 3:
        raise ValueError('PATH invalido')
    lines = []
    for i in range(count):
        n, off = struct.unpack_from('>II', data, 8 + i * 8)
        if off + n * 12 > len(data):
            raise ValueError('PATH truncado')
        lines.append(np.frombuffer(data, dtype='>i4', count=n * 3,
                                   offset=off).reshape(n, 3).astype(np.float64) / 65536.0)
    return lines


def surface_present(tri, x, y, z):
    # Filter by bounding box before barycentric inclusion and height test.
    xz = tri[:, :, [0, 2]]
    mask = ((xz[:, :, 0].min(axis=1) <= x) & (xz[:, :, 0].max(axis=1) >= x) &
            (xz[:, :, 1].min(axis=1) <= z) & (xz[:, :, 1].max(axis=1) >= z))
    t = tri[mask]
    if not len(t):
        return False
    a, b, c = t[:, 0], t[:, 1], t[:, 2]
    den = (b[:, 2] - c[:, 2]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 2] - c[:, 2])
    valid = np.abs(den) > 1e-9
    den = np.where(valid, den, 1.0)
    u = ((b[:, 2] - c[:, 2]) * (x - c[:, 0]) + (c[:, 0] - b[:, 0]) * (z - c[:, 2])) / den
    v = ((c[:, 2] - a[:, 2]) * (x - c[:, 0]) + (a[:, 0] - c[:, 0]) * (z - c[:, 2])) / den
    w = 1.0 - u - v
    height = u * a[:, 1] + v * b[:, 1] + w * c[:, 1]
    return bool(np.any(valid & (u >= -1e-6) & (v >= -1e-6) & (w >= -1e-6) & (np.abs(height - y) <= 32.0)))


def main():
    tri = load_triangles(Path('cd/data/TCOL.BIN'))
    paths = load_paths(Path('cd/data/PATH.NYA'))
    report = {'note': 'Waypoint samples only; not a validated lane-change corridor.',
              'height_tolerance': 32, 'half_width': 22, 'lanes': {}}
    for lane in (0, 2):
        path = paths[lane]
        failed = []
        for i, point in enumerate(path):
            direction = path[(i + 1) % len(path)] - path[i - 1]
            length = math.hypot(direction[0], direction[2])
            if length < 1e-6:
                failed.append(i)
                continue
            right_x, right_z = -direction[2] / length, direction[0] / length
            if not all(surface_present(tri, point[0] + side * right_x * 22,
                                       point[1], point[2] + side * right_z * 22)
                       for side in (-1, 0, 1)):
                failed.append(i)
        report['lanes'][str(lane)] = {'points': len(path), 'failed': len(failed), 'indices': failed}
    output = Path('BuildDrop/rail_lane_safety_audit.json')
    output.write_text(json.dumps(report, indent=2), encoding='utf-8')
    for lane, values in report['lanes'].items():
        print(f"linha {lane}: {values['failed']}/{values['points']} pontos sem asfalto confirmado")
    print(output)


if __name__ == '__main__':
    main()
