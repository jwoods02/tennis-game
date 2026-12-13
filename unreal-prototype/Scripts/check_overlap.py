"""Check near-player skin intersections in raw 60 Hz captures.
blender -b --python-exit-code 1 --python Scripts/check_overlap.py -- Saved/Play [catalog challenge rally]
"""
import argparse
from collections import defaultdict
from itertools import product
import json
from pathlib import Path
import struct
import sys

from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np


def region(a, b, blend):
    bone = b if blend > 32767 else a
    if bone < 5:
        return 'trunk' if bone < 3 else 'head'
    side, link = divmod(bone-5, 28)
    names = ('upper_arm',)*3 + ('forearm',)*2 + ('hand',) + ('thigh',)*3 + ('shin',)*2 + ('shoe',)*2
    return ('left_', 'right_')[side] + (names[link] if link < len(names) else 'hand')


def checks():
    arms = [s+p for s in ('left_', 'right_') for p in ('hand', 'forearm')]
    legs = [s+p for s in ('left_', 'right_') for p in ('thigh', 'shin', 'shoe')]
    yield from product(arms+['racket'], ['trunk', 'head']+legs)
    yield from product(['racket'], arms+['left_upper_arm', 'right_upper_arm'])
    yield from product(['left_shin', 'left_shoe'], ['right_shin', 'right_shoe'])
    yield 'left_forearm', 'right_forearm'
    for side, other in [('left_', 'right_'), ('right_', 'left_')]:
        yield side+'forearm', other+'upper_arm'
        yield side+'hand', other+'upper_arm'
        yield side+'hand', other+'forearm'


def geometry(raw):
    skin = (Path(__file__).resolve().parents[1] / 'Content/Player/Athlete.skin').read_bytes()
    magic, groups, size, corners = struct.unpack_from('<4sIII', skin)
    start = 16+4*groups
    vertices, indices, parts = struct.unpack_from('<III', raw)
    if magic != b'SKN1' or vertices <= size or raw[12:12+16*size] != skin[start:start+16*size]:
        raise ValueError('Expected a capture of the current Athlete.skin with a racket')
    bind = np.frombuffer(raw, '<f4', 4*vertices, 12).reshape(-1, 4)
    transform = bind[:, 3].astype(int)
    faces = np.frombuffer(raw, '<u4', indices, 12+20*vertices)
    if not np.array_equal(faces[:corners], np.frombuffer(skin, '<u2', corners, start+24*size)):
        raise ValueError('Player topology differs from Athlete.skin')
    data = np.frombuffer(raw, '<f4', offset=12+20*vertices+4*indices).reshape(-1, parts*12+6)
    if not len(data) or not np.isfinite(data).all():
        raise ValueError('Missing or nonfinite pose data')
    groups = [region(*g) for g in struct.iter_unpack('<BBH', skin[16:start])]
    # DrawRacket emits the grip and wrap first. Ignore intentional finger contact there.
    groups += ['handle']*2 + ['racket']*(parts-len(groups)-2)
    labels = np.array(groups)[transform]
    faces = faces.reshape(-1, 3)
    a, b, c = labels[faces].T
    owner = np.where(b == c, b, a)
    meshes = {}
    for name in set(labels)-{'handle'}:
        # The stored Y is mirrored from Blender. Restore outward winding for depth probes.
        ids, local = np.unique(faces[owner == name, ::-1], return_inverse=True)
        meshes[name] = ids, local.reshape(-1, 3).tolist()
    return bind[:, :3], transform, meshes, data


class Surface:
    def __init__(self, points, faces):
        self.points = points
        self.faces = faces
        self.low = points.min(axis=0)
        self.high = points.max(axis=0)
        self.tree = None

    def bvh(self):
        if self.tree is None:
            self.tree = BVHTree.FromPolygons(self.points.tolist(), self.faces, all_triangles=True)
        return self.tree

    def depth(self, probes):
        inside = np.all((probes >= self.low) & (probes <= self.high), axis=1)
        peak = 0.
        for point in probes[inside].tolist():
            nearest, normal, _, distance = self.tree.find_nearest(point)
            # Reject tangential projections onto the open boundary between labelled regions.
            if nearest is not None and distance > peak and (nearest-Vector(point)).dot(normal) > .9*distance:
                peak = distance
        return peak


def racket_points(frame, crossings):
    # Endpoints alone miss the middle of long strings and throat tubes.
    faces = np.array([frame.faces[i] for i in {a for a, _ in crossings}])
    points = frame.points[faces]
    longest = np.argmax(np.linalg.norm(points-np.roll(points, 1, axis=1), axis=2), axis=1)
    start = points[np.arange(len(points)), longest]
    end = points[np.arange(len(points)), longest-1]
    return np.linspace(start, end, 17).reshape(-1, 3)


def intersections(points, meshes, pairs):
    parts = {key: Surface(points[ids], faces) for key, (ids, faces) in meshes.items()}
    for first, second in pairs:
        a, b = parts[first], parts[second]
        if any(a.high < b.low) or any(b.high < a.low):
            continue
        hits = a.bvh().overlap(b.bvh())
        if not hits:
            continue
        if first == 'racket':
            depth = b.depth(racket_points(a, hits))
        else:
            depth = max(a.depth(b.points), b.depth(a.points))
        yield f'{first}/{second}', len(hits), depth


def summary(cases, length):
    severe = [case for case in cases if case['severe']]
    run = longest = adjacent = 0
    prev = -2
    for case in severe:
        frame = case['frame']
        follows = frame == prev+1 and frame//length == prev//length
        adjacent += follows
        run = run+1 if follows else 1
        longest = max(longest, run)
        prev = frame
    peak = max(cases, key=lambda c: c['depth_cm'])
    return dict(touch_or_cross_frames=len(cases), severe_frames=len(severe), adjacent_pairs=adjacent,
                longest_run=longest, worst=peak, examples=sorted(severe, key=lambda c: -c['depth_cm'])[:3])


def audit(path, args):
    coords, transform, meshes, frames = geometry(path.read_bytes())
    pairs = list(checks())
    cases = defaultdict(list)
    length = {'catalog': 174, 'challenge': 192}.get(path.stem.split('-')[0], len(frames))
    severe = []
    for index, row in enumerate(frames):
        basis = row[:-6].reshape(-1, 4, 3)[transform]
        points = basis[:, 0]+np.einsum('ij,ijk->ik', coords, basis[:, 1:])
        for pair, hits, depth in intersections(points, meshes, pairs):
            event = dict(frame=index, log_frame=index+1, take=index//length, sample=index%length,
                         triangle_pairs=hits, depth_cm=round(depth, 3),
                         severe=depth >= args.depth_cm and hits >= args.min_pairs)
            cases[pair].append(event)
            if event['severe']:
                severe.append(dict(pair=pair, **event))
    stats = {pair: summary(rows, length) for pair, rows in sorted(cases.items())}
    count = len({case['frame'] for case in severe})
    print(f'{path} · {count}/{len(frames)} frames above thresholds')
    for pair, row in stats.items():
        worst = row['worst']
        print(f"  {pair:<27} {row['severe_frames']:4} frames · longest {row['longest_run']:3} · "
              f"peak {worst['depth_cm']:5.2f} cm at {worst['frame']}")
    return dict(frames=len(frames), severe_frames=count, pairs=stats, severe=severe)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('captures', nargs='*', help='Capture names, with or without .bin')
    parser.add_argument('--output', type=Path, help='Defaults to overlap.json in the capture folder')
    parser.add_argument('--depth-cm', type=float, default=1., help='Minimum estimated penetration in cm')
    parser.add_argument('--min-pairs', type=int, default=8, help='Minimum crossing triangle pairs')
    parser.add_argument('--strict', action='store_true', help='Fail after saving if any severe overlap remains')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    if not 0 < args.depth_cm < float('inf') or args.min_pairs < 1:
        parser.error('Depth and pair thresholds must be positive')
    names = args.captures or [n for n in ('catalog', 'challenge', 'rally') if (args.folder/f'{n}.bin').exists()]
    if not names:
        parser.error('No catalog, challenge or rally capture found')
    results = {}
    for name in names:
        path = args.folder / (name if name.endswith('.bin') else name+'.bin')
        results[path.stem] = audit(path, args)
    report = dict(depth_cm=args.depth_cm, min_pairs=args.min_pairs,
                  indexing='Raw frames, takes and samples are zero-based. Log frames are one-based.',
                  method='Crossing triangles and sampled inward distances. Excludes grip, hand-to-hand and adjacent joints.',
                  captures=results)
    out = args.output or args.folder/'overlap.json'
    out.write_text(json.dumps(report, indent=2)+'\n')
    print(f'Wrote {out}')
    if args.strict and any(r['severe_frames'] for r in results.values()):
        raise ValueError('Severe mesh intersections detected')


if __name__ == '__main__':
    main()
