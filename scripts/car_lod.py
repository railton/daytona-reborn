#!/usr/bin/env python3
"""A custom car's reduced bodies, for the other players' screens online.

    docker build -t daytona-car-lod docker/car-lod
    docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/src" -w /src daytona-car-lod \\
        python3 scripts/car_lod.py cars/FOLDER [cars/OTHER ...]

Reads the car's first body (bodies.m2car, docs/CUSTOM-CARS.md) and writes
lod.m2car beside it, in the same M2CAR1 format: its three bodies are about
7,000 triangles (near), 1,200 (mid distance) and the 1,200 again. Another
player's car is drawn whole when it is the nearest, with the first body when
near, the second at mid distance and as the game's car far away
(src/app/gpu/opponent_bodies.h, replace_remote): a whole body of 20,000 faces
cost the renderer about 5 ms at the 99th percentile for each such car near
(planos ledger, 2026-12-01).

How: only the faces seen from outside the car, from above the ground (the
interior, inner shells and underside go: rays cast with Embree), then each
surface reduced on its own (pymeshlab's quadric edge collapse on the shape,
its corners merged by position); each new face takes its texture, shade and
winding from the surface's original face nearest its centre (its corners
projected on that face's plane, barycentric), so no face spans a seam. Models
made of many small loose pieces (the custom-car workflow's output) do not
keep their boundaries through a collapse; the result is meant to be seen
small.
"""
import sys
from pathlib import Path

import numpy as np
import pymeshlab
from scipy.spatial import cKDTree

TARGETS = (7000, 1200)  # near, mid distance
KEEP_WHOLE = 12


def read_body(path):
    words = Path(path).read_text().split()
    if not words or words[0] != "M2CAR1":
        raise SystemExit(f"{path}: not M2CAR1")
    i = 1
    count = int(words[i]); i += 1
    faces = []
    for _ in range(count):
        n, surface, shade = int(words[i]), int(words[i + 1]), float(words[i + 2]); i += 3
        corners = [[float(w) for w in words[i + 5 * k:i + 5 * k + 5]] for k in range(n)]
        i += 5 * n
        faces.append((surface, shade, corners))
    return faces


def visible(faces, rays=96):
    """The faces seen from outside, from above the ground: a face is kept
    when any of `rays` directions over its front (y below -0.2 left out)
    leaves the car without meeting a face."""
    import trimesh
    tris, owner = [], []
    for n, (_, _, corners) in enumerate(faces):
        for k in range(1, len(corners) - 1):
            tris.append([corners[0][:3], corners[k][:3], corners[k + 1][:3]])
            owner.append(n)
    tris, owner = np.array(tris), np.array(owner)
    mesh = trimesh.Trimesh(**trimesh.triangles.to_kwargs(tris), process=False)
    golden = np.pi * (3 - np.sqrt(5))
    i = np.arange(rays) + 0.5
    y = 1 - 2 * i / rays
    r = np.sqrt(1 - y * y)
    dirs = np.stack([r * np.cos(golden * i), y, r * np.sin(golden * i)], axis=1)
    dirs = dirs[dirs[:, 1] > -0.2]
    normals, centres = mesh.face_normals, mesh.triangles_center
    seen = np.zeros(len(tris), dtype=bool)
    for d in dirs:
        idx = np.nonzero(((normals @ d) > 0.05) & ~seen)[0]
        if not len(idx):
            continue
        origins = centres[idx] + normals[idx] * 1e-4 + d * 1e-4
        hit = mesh.ray.intersects_any(origins, np.repeat(d[None], len(idx), axis=0))
        seen[idx[~hit]] = True
    keep = np.zeros(len(faces), dtype=bool)
    keep[owner[seen]] = True
    return [f for f, k in zip(faces, keep) if k]


def reduce(tris, target):
    """One surface's triangles (F, 3, 5: x y z u v) in about `target`."""
    if len(tris) <= max(target, KEEP_WHOLE):
        return tris
    xyz = tris[:, :, :3].reshape(-1, 3)
    unique, index = np.unique(np.round(xyz, 5), axis=0, return_inverse=True)
    face_matrix = index.reshape(-1, 3).astype(np.int32)
    good = (face_matrix[:, 0] != face_matrix[:, 1]) & (face_matrix[:, 1] != face_matrix[:, 2]) & \
           (face_matrix[:, 0] != face_matrix[:, 2])
    ms = pymeshlab.MeshSet()
    ms.add_mesh(pymeshlab.Mesh(vertex_matrix=unique, face_matrix=face_matrix[good]))
    ms.meshing_decimation_quadric_edge_collapse(
        targetfacenum=int(target), qualitythr=0.3, preserveboundary=False, preservenormal=True,
        optimalplacement=True, planarquadric=True, autoclean=True)
    m = ms.current_mesh()
    v, f = m.vertex_matrix(), m.face_matrix()
    new = v[f]
    _, nearest = cKDTree(tris[:, :, :3].mean(axis=1)).query(new.mean(axis=1))
    ref = tris[nearest]
    a, b, c = ref[:, 0, :3], ref[:, 1, :3], ref[:, 2, :3]
    e0, e1 = b - a, c - a
    d00 = (e0 * e0).sum(1); d01 = (e0 * e1).sum(1); d11 = (e1 * e1).sum(1)
    den = d00 * d11 - d01 * d01
    den = np.where(np.abs(den) < 1e-14, 1e-14, den)
    out = np.zeros((len(f), 3, 5))
    out[:, :, :3] = new
    for k in range(3):
        p = new[:, k] - a
        d20 = (p * e0).sum(1); d21 = (p * e1).sum(1)
        wb = np.clip((d11 * d20 - d01 * d21) / den, -0.25, 1.25)
        wc = np.clip((d00 * d21 - d01 * d20) / den, -0.25, 1.25)
        uv = (1 - wb - wc)[:, None] * ref[:, 0, 3:5] + wb[:, None] * ref[:, 1, 3:5] + wc[:, None] * ref[:, 2, 3:5]
        out[:, k, 3:5] = np.clip(uv, 0.0, 1.0)
    flip = (np.cross(new[:, 1] - new[:, 0], new[:, 2] - new[:, 0]) * np.cross(e0, e1)).sum(1) < 0
    out[flip] = out[flip][:, [0, 2, 1]]
    return out


def lod(faces, target):
    groups = {}
    for surface, shade, corners in faces:
        for k in range(1, len(corners) - 1):
            g = groups.setdefault(surface, ([], []))
            g[0].append([corners[0], corners[k], corners[k + 1]])
            g[1].append(shade)
    total = sum(len(t) for t, _ in groups.values())
    body = []
    for surface in sorted(groups):
        tris, shades = np.array(groups[surface][0], dtype=np.float64), np.array(groups[surface][1])
        reduced = reduce(tris, max(KEEP_WHOLE, round(target * len(tris) / total)))
        _, nearest = cKDTree(tris[:, :, :3].mean(axis=1)).query(reduced[:, :, :3].mean(axis=1))
        body += [(surface, shades[n], tri) for tri, n in zip(reduced, nearest)]
    return body


def write(path, bodies):
    """M2CAR1 with three bodies: the given ones, the last repeated."""
    bodies = list(bodies) + [bodies[-1]] * (3 - len(bodies))
    blocks = []
    for body in bodies:
        lines = [f"{len(body)}"]
        for surface, shade, tri in body:
            corners = " ".join(f"{x:.5f} {y:.5f} {z:.5f} {u:.5f} {v:.5f}" for x, y, z, u, v in tri)
            lines.append(f"3 {surface} {shade:.4f} {corners}")
        blocks.append("\n".join(lines) + "\n")
    Path(path).write_text("M2CAR1\n" + "".join(blocks))


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    for folder in sys.argv[1:]:
        whole = read_body(Path(folder) / "bodies.m2car")
        faces = visible(whole)
        bodies = [lod(faces, target) for target in TARGETS]
        write(Path(folder) / "lod.m2car", bodies)
        print(f"{folder}: {len(whole)} faces, {len(faces)} seen from outside -> " +
              ", ".join(str(len(b)) for b in bodies))


if __name__ == "__main__":
    main()
