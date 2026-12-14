"""Build a blind reel of capture clips, some with a fault planted on purpose.

Use it to check whether a video reviewer can find a pose pop, a sliding foot or a change of speed.
Writes the takes for `launch.command capture film` and a key that the reviewer opens last.
Needs NumPy and the three source trials cached by continuous_capture.py --download.
"""
import argparse
import json
from pathlib import Path
import random
import struct

import numpy as np

from continuous_capture import convert, points, rate, takes
from court_capture import cache, norm, read, root

LENGTH = int(3.5*rate)
SPARE = rate//2
# What is planted, and how strongly: seconds skipped, centimetres slid, playback rate for 0.8 s.
FAULTS = [("cut", .5), ("cut", .06), ("slide", 12), ("slide", 4), ("speed", 1.5), ("speed", 1.2)]
CLEAN = 4


def windows():
    for player, first, last in takes:
        for start in range(first, last-LENGTH-SPARE, LENGTH+SPARE):
            yield player, start


def planted_foot(clip, low, high):
    """The sample in a range where one shoe stays stillest for the next 0.3 s."""
    speed = norm(np.gradient(clip[:, 13:15, :2], axis=0)).min(axis=1)*rate
    held = [speed[a:a+60].max() for a in range(low, high)]
    return low+int(np.argmin(held))


def plant(clip, kind, amount, chance):
    """Returns the edited clip and the second at which the fault begins."""
    at = chance.randrange(rate, int(2.2*rate))
    if kind == "cut":
        skip = int(amount*rate)
        late = clip[at+skip:].copy()
        late[:, :, :2] += clip[at-1, 9:11, :2].mean(axis=0)-late[0, 9:11, :2].mean(axis=0)
        clip = np.concatenate((clip[:at], late))
    elif kind == "slide":
        at = planted_foot(clip, rate, int(2.2*rate))
        ease = np.clip((np.arange(len(clip))-at)/(.3*rate), 0, 1)
        clip = clip.copy()
        clip[:, :, 1] += (amount*10*ease*ease*(3-2*ease))[:, None]
    else:
        fast = int(.8*rate)
        source = np.concatenate((np.arange(at), at+np.arange(fast)*amount,
                                 at+fast*amount+np.arange(len(clip))))
        source = source[source < len(clip)-1]
        whole = source.astype(int)
        part = (source-whole)[:, None, None]
        clip = clip[whole]*(1-part)+clip[whole+1]*part
    return clip[:LENGTH], at/rate


def build(seed):
    chance = random.Random(seed)
    sources = list(windows())
    wanted = len(FAULTS)+CLEAN
    if len(sources) < wanted:
        raise ValueError(f"Only {len(sources)} separate clips are available")
    chance.shuffle(sources)
    plan = FAULTS+[(None, 0)]*CLEAN
    chance.shuffle(plan)
    data = bytearray(struct.pack("<4sIII", b"CTN1", rate, points, wanted))
    key = []
    for number, ((player, start), (kind, amount)) in enumerate(zip(sources, plan), 1):
        markers = read(cache / f"P{player:02}-01.trc")[start:start+LENGTH+SPARE]
        pitch, xyz = convert(markers)
        clip = xyz.astype(float)
        entry = {"clip": f"clip{number:02}.mp4", "player": player, "start": start, "fault": kind or "none"}
        if kind:
            clip, second = plant(clip, kind, amount, chance)
            entry |= {"amount": amount, "second": round(second, 2)}
        clip = np.rint(clip[:LENGTH])
        if clip.shape != (LENGTH, points, 3) or not np.all(np.abs(clip) < 32768):
            raise ValueError(f"Clip {number} is out of range")
        data.extend(struct.pack("<IIIf", player, start, LENGTH, pitch))
        data.extend(clip.astype("<i2").tobytes())
        key.append(entry)
    return bytes(data), key


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, help="Where to write reel.opt and key.json")
    parser.add_argument("--seed", type=int, default=20261214)
    args = parser.parse_args()
    data, key = build(args.seed)
    args.folder.mkdir(parents=True, exist_ok=True)
    (args.folder / "reel.opt").write_bytes(data)
    units = {"cut": "seconds skipped", "slide": "centimetres slid sideways", "speed": "playback rate for 0.8 s"}
    (args.folder / "key.json").write_text(json.dumps({"amounts": units, "clips": key}, indent=2)+"\n")
    print(f"{len(key)} clips · {len(data):,} bytes · {args.folder / 'reel.opt'}")
