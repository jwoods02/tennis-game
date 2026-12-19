"""Prepare short contact, landing and footwork passages from the cached court trials."""
import argparse
from collections import Counter
import struct
import zlib

import numpy as np

from court_capture import cache, norm, root, smooth
import racket
from rally_pack import cuts, frames_for
from stitch import Trial

pack = root / "Content/Player/Athlete.opt"
DRIVE, CUT, TURN, SPLIT, STRIDE, GATHER = range(6)
radius = 144


def passage(trial, axes, key, kind, side):
    if key < radius or key+radius >= len(trial.pose):
        return None
    first, end = key-radius, key+radius+1
    frames = np.frombuffer(frames_for(trial, axes, first, end), "<i2").reshape(-1, 71)[::2].copy()
    if np.any(norm(frames[:, -2:].astype(float)) > 800):
        return None
    p = frames[:, :63].astype(float).reshape(-1, 21, 3)/10
    if (np.max(norm(np.diff(p[:, 9:15], axis=0))) > 35 or
            np.min(p[:, 9:11, 2]) < 35 or np.min(p[:, 13:15, 2]) < 2):
        return None
    player, drill = map(int, trial.name[1:].split('-'))
    header = struct.pack("<BbBBI", kind, side, player, drill, key)
    # Store first differences to compress adjacent poses without losing marker precision.
    frames[1:] = np.diff(frames, axis=0)
    return header+frames.tobytes()


def strokes(trial):
    hits = [(f, s) for f, s in trial.hits if s][:8]
    axes = racket.track(trial.pose, hits)
    hands = racket.hand(trial.pose)
    strings = hands+axes[:, 0]*racket.PALM_TO_CENTER
    contacts = [(racket.crossing(axes, strings, f, s), s) for f, s in hits]
    racket.recover(trial.pose, axes, [f for f, s in contacts])
    for f, side in contacts:
        if side*hands[f, 1] < 8 or side*axes[f, 0, 1] < .6:
            continue
        if side < 0 and norm(trial.pose[f, 19]-trial.pose[f, 20]) > 40:
            continue
        yield passage(trial, axes, f, DRIVE, side)
    for (a, _), (b, _) in zip(contacts, contacts[1:]):
        if not 310 < b-a < 600:
            continue
        p = trial.pose
        mid = (a+b)//2
        if b-a >= 345 and p[mid, 4, 1]-p[mid, 3, 1] > 22:
            yield passage(trial, axes, mid, GATHER, 0)
        height = p[:, 13:15, 2].min(axis=1)
        for f in range(a+110, b-110, 2):
            if (height[f] < 16 or norm(trial.velocity[f]) > 165 or p[f, 4, 1]-p[f, 3, 1] < 27
                    or height[f] < max(height[f-16:f+17])-.05 or p[f, 9, 2]-p[f+24, 9, 2] < 4
                    or p[f+24, 14, 1]-p[f+24, 13, 1] < 54):
                continue
            yield passage(trial, axes, f, SPLIT, 0)
            break


def slice_passages(trial):
    for name, f, side in cuts:
        if trial.name != name:
            continue
        p = trial.pose
        shaft = racket.unit(smooth(p[:, 20]-p[:, 8], 5))
        face = side*np.cross(shaft, racket.UP)+.22*racket.UP
        axes = racket.orthogonal(np.stack((shaft, face), axis=1))
        racket.recover(p, axes, [f])
        if axes[f, 1, 0] < 0:
            axes[:, 1] *= -1
        yield passage(trial, axes, f, CUT, side)


def runs(trial):
    start, end = trial.hits[-1][0]+100, trial.last
    p, velocity = trial.pose, trial.velocity
    right = racket.unit(smooth(p[:, 4]-p[:, 3], 12)*[1, 1, 0])
    reach = racket.unit(smooth(p[:, 8]-p[:, 6], 14))
    shaft = np.cross(right, racket.UP)*.66+right*.46+reach*.67
    axes = racket.orthogonal(np.stack((shaft, right), axis=1))
    for f in range(start+100, end-100):
        side = 1 if velocity[f, 1] >= 0 else -1
        foot = 14 if side > 0 else 13
        if (side*velocity[f+1, 1] < 0 and side*velocity[f-60, 1] > 145 and side*velocity[f+60, 1] < -115
                and side*p[f, foot, 1] > 36 and p[f, foot, 2] < 16 and right[f, 1] > .48
                and min(right[f-55:f+56, 1]) > -.38):
            yield passage(trial, axes, f, TURN, side)
    for f in range(start+radius, end-radius, 130):
        segment = velocity[f-52:f+53]
        if (norm(segment.mean(axis=0)) > 285 and norm(segment).min() > 195
                and min(right[f-72:f+73, 1]) > -.35):
            yield passage(trial, axes, f, STRIDE, 0)


def build():
    paths = sorted(cache.glob('P*.trc'))
    if len(paths) != 93:
        raise ValueError("Expected all 93 full-resolution court trials")
    records = []
    for path in paths:
        trial = Trial(path, int(path.stem[1:3]) in (3, 6))
        if not trial.usable:
            continue
        records.extend(runs(trial))
        if path.stem in {name for name, _, _ in cuts}:
            records.extend(slice_passages(Trial(path, False)))
        records.extend(strokes(trial))
    records = [r for r in records if r is not None]
    print(Counter((kind, side) for kind, side in (struct.unpack_from('<Bb', r) for r in records)))
    return struct.pack("<4sIII", b"ATH1", 100, radius+1, len(records))+zlib.compress(b''.join(records), 9)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    payload = build()
    if args.check:
        original = pack.read_bytes()
        if payload[:16] != original[:16] or zlib.decompress(payload[16:]) != zlib.decompress(original[16:]):
            raise SystemExit("Athlete.opt differs")
    else:
        pack.write_bytes(payload)
    print(f"{pack.name} · {len(payload):,} bytes")
