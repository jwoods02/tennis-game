"""Build the live rally's root-relative motion library from the first court drill per player."""
import argparse
import struct

import numpy as np

from continuous_capture import points, rate
from court_capture import cache, first_trial, root, smooth
import racket
from stitch import SHOE_PITCH, Trial

pack = root / "Content/Player/Rally.opt"


def encode(trial):
    hits = [(peak, side) for peak, side in trial.hits if side][:8]
    axes = racket.track(trial.pose, hits)
    strings = racket.hand(trial.pose)+axes[:, 0]*racket.PALM_TO_CENTER
    contacts = [(racket.crossing(axes, strings, peak, side), side) for peak, side in hits]
    racket.recover(trial.pose, axes, [i for i, _ in contacts])
    start = contacts[0][0]-int(.75*rate)
    end = contacts[-1][0]+int(.75*rate)
    if start < 0 or end > len(trial.pose):
        raise ValueError(f"Incomplete stroke in {trial.name}")
    return interval(trial, axes, contacts, start, end)


def interval(trial, axes, contacts, start, end):
    return struct.pack("<II", end-start, len(contacts))+frames_for(trial, axes, start, end)+b"".join(
        struct.pack("<ii", index-start, side) for index, side in contacts)


def frames_for(trial, axes, start, end):
    frames = np.column_stack((trial.pose[start:end].reshape(-1, points*3)*10,
                              axes[start:end].reshape(-1, 6)*30000, trial.velocity[start:end]))
    if not np.all(np.abs(frames) < 32767):
        raise ValueError(f"Invalid motion in {trial.name}")
    return np.rint(frames).astype("<i2").tobytes()


def build_runs():
    players = range(1, 16)
    data = bytearray(struct.pack("<4sII", b"RUN1", rate, len(players)))
    for player in players:
        trial = Trial(cache / f"P{player:02d}-{first_trial(player, 0):02d}.trc", player in (3, 6))
        start, end = trial.hits[-1][0]+rate//2, trial.last
        pose = trial.pose
        right = racket.unit(smooth(pose[:, 4]-pose[:, 3], 12)*[1, 1, 0])
        front = np.cross(right, racket.UP)
        # Racket markers are absent. Carry low outside the running arm and follow its swing.
        reach = racket.unit(smooth(pose[:, 8]-pose[:, 6], 14))
        shaft = front*.66+right*.46+reach*.67
        axes = racket.orthogonal(np.stack((shaft, right), axis=1))
        if end-start < rate or np.max(np.linalg.norm(trial.velocity[start:end], axis=1)) > 800:
            raise ValueError(f"Invalid sprint in {trial.name}")
        data += struct.pack("<I", end-start)+frames_for(trial, axes, start, end)
    return bytes(data)


# Distinct high-to-low strokes selected by hand trajectory. These trials have no spin labels.
cuts = (("P02-06", 3879, 1), ("P02-06", 3481, -1), ("P01-05", 4316, -1), ("P13-02", 3459, -1))


def build_slices():
    data = bytearray(struct.pack("<4sIIIf", b"RLY2", rate, points, len(cuts), SHOE_PITCH))
    for name, hit, side in cuts:
        trial = Trial(cache / f"{name}.trc", False)
        pose = trial.pose
        hands = racket.hand(pose)
        if hands[hit-20, 2]-hands[hit+10, 2] < 22 or hands[hit+10, 0] < hands[hit-20, 0]+30:
            raise ValueError(f"Expected a descending swing in {name} at {hit}")
        # These recordings include the wrist and fingers but no racket markers.
        shaft = racket.unit(smooth(pose[:, 20]-pose[:, 8], 5))
        face = side*np.cross(shaft, racket.UP)+.22*racket.UP
        axes = racket.orthogonal(np.stack((shaft, face), axis=1))
        racket.recover(pose, axes, [hit])
        if axes[hit, 1, 0] < 0:
            axes[:, 1] *= -1
        data.extend(interval(trial, axes, [(hit, side)], hit-150, hit+151))
    return bytes(data)


def build():
    players = range(1, 16)
    data = bytearray(struct.pack("<4sIIIf", b"RLY2", rate, points, len(players), SHOE_PITCH))
    for player in players:
        path = cache / f"P{player:02d}-{first_trial(player, 0):02d}.trc"
        data.extend(encode(Trial(path, player in (3, 6))))
    return bytes(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--runs", action="store_true", help="Build the end-of-drill sprint recordings")
    group.add_argument("--slices", action="store_true", help="Build the separate slice recordings")
    args = parser.parse_args()
    if args.runs:
        pack = pack.with_name("Runs.opt")
        result = build_runs()
    elif args.slices:
        pack = pack.with_name("Slices.opt")
        result = build_slices()
    else:
        result = build()
    if args.check:
        if pack.read_bytes() != result:
            raise SystemExit(f"{pack.name} differs")
    else:
        pack.write_bytes(result)
    print(f"{pack.name} · {len(result):,} bytes")
