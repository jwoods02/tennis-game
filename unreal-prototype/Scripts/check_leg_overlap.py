"""Fail on serious near-player shoe or shin intersections across raw 60 Hz captures.
blender -b --python-exit-code 1 --python Scripts/check_leg_overlap.py -- Saved/Play/*.bin
"""
import argparse
from itertools import product
import json
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_overlap import geometry, intersections


PAIRS = tuple(product(('left_shin', 'left_shoe'), ('right_shin', 'right_shoe')))


def audit(path, args):
    coords, transform, meshes, frames = geometry(path.read_bytes())
    names = {name for pair in PAIRS for name in pair}
    ids = np.unique(np.concatenate([meshes[name][0] for name in names]))
    legs = {name: (np.searchsorted(ids, meshes[name][0]), meshes[name][1]) for name in names}
    coords, transform = coords[ids], transform[ids]
    severe = []
    peak = 0.
    for index, row in enumerate(frames):
        basis = row[:-6].reshape(-1, 4, 3)[transform]
        points = basis[:, 0]+np.einsum('ij,ijk->ik', coords, basis[:, 1:])
        for pair, hits, depth in intersections(points, legs, PAIRS):
            peak = max(peak, depth)
            if depth >= args.depth_cm and hits >= args.min_pairs:
                severe.append(dict(log_frame=index+1, pair=pair, triangle_pairs=hits, depth_cm=round(depth, 3)))
    count = len({event['log_frame'] for event in severe})
    print(f'{path} · {count}/{len(frames)} severe frames · peak {peak:.2f} cm')
    for event in sorted(severe, key=lambda e: -e['depth_cm'])[:5]:
        print(f"  log frame {event['log_frame']} · {event['pair']} · {event['depth_cm']:.2f} cm")
    return dict(frames=len(frames), severe_frames=count, peak_cm=round(peak, 3), severe=severe)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('captures', type=Path, nargs='+')
    parser.add_argument('--output', type=Path, help='Save all severe intersections as JSON')
    parser.add_argument('--depth-cm', type=float, default=1.)
    parser.add_argument('--min-pairs', type=int, default=8)
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    if not 0 < args.depth_cm < float('inf') or args.min_pairs < 1:
        parser.error('Depth and pair thresholds must be positive')
    results = {str(path): audit(path, args) for path in args.captures}
    if args.output:
        report = dict(depth_cm=args.depth_cm, min_pairs=args.min_pairs, captures=results)
        args.output.write_text(json.dumps(report, indent=2)+'\n')
    if any(row['severe_frames'] for row in results.values()):
        raise ValueError('Severe shoe or shin intersections detected')


if __name__ == '__main__':
    main()
