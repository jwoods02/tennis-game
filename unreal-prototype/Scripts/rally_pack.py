"""Build the live rally's root-relative motion library from the first court drill per player."""
import argparse
import struct

import numpy as np

from continuous_capture import points, rate
from court_capture import cache, first_trial, root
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
    frames = np.column_stack((trial.pose[start:end].reshape(-1, points*3)*10,
                              axes[start:end].reshape(-1, 6)*30000, trial.velocity[start:end]))
    if not np.all(np.abs(frames) < 32767):
        raise ValueError(f"Invalid motion in {trial.name}")
    data = bytearray(struct.pack("<II", len(frames), len(contacts)))
    data.extend(np.rint(frames).astype("<i2").tobytes())
    for index, side in contacts:
        data.extend(struct.pack("<ii", index-start, side))
    return data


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
    args = parser.parse_args()
    result = build()
    if args.check:
        if pack.read_bytes() != result:
            raise SystemExit(f"{pack.name} differs")
    else:
        pack.write_bytes(result)
    print(f"{pack.name} · {len(result):,} bytes")
