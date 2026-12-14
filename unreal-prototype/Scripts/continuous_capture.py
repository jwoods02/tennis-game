"""Pack continuous court motion from Emmerson et al. (2026), CC BY 4.0.
https://doi.org/10.6084/m9.figshare.32085123.v1
"""
import argparse
import struct

import numpy as np

from court_capture import cache, download, norm, read, root

pack = root / "Content/Player/Continuous.opt"
takes = [(7, 1460, 4040), (5, 1190, 4560), (14, 1690, 4640)]
rate = 200
points = 21


def convert(markers):
    hips = markers[:, 11:13]
    knees = markers[:, 13:15]
    ankles = markers[:, 15:17]
    scale = 82.769 / np.median(norm(hips-knees) + norm(knees-ankles))
    pelvis = hips.mean(axis=1)
    center = (pelvis[:, :2].min(axis=0) + pelvis[:, :2].max(axis=0)) / 2
    floor = np.percentile(ankles[:, :, 2], 8)
    origin = np.array([*center, floor - 13.4657 / scale])
    toes = markers[:, [17, 20]]
    heels = markers[:, [19, 22]]
    shoe = toes - heels
    low = ankles[:, :, 2] < floor + 1.5
    pitch = np.degrees(np.arctan2(shoe[:, :, 2], norm(shoe[:, :, :2])))
    neutral = np.median(pitch[low])
    palms = markers[:, 23:33].reshape(len(markers), 2, 5, 3).mean(axis=2)
    joints = np.concatenate((markers[:, :1], markers[:, 3:17], toes, heels, palms), axis=1)
    xyz = np.rint((joints-origin)*scale*10)
    if xyz.shape != (len(markers), points, 3) or not np.all(np.abs(xyz) < 32768):
        raise ValueError("Invalid marker data")
    return float(neutral), xyz.astype("<i2")


def build():
    data = bytearray(struct.pack("<4sIII", b"CTN1", rate, points, len(takes)))
    for player, start, end in takes:
        markers = read(cache / f"P{player:02}-01.trc")[start:end]
        if len(markers) != end-start:
            raise ValueError(f"Incomplete trial for player {player}")
        pitch, xyz = convert(markers)
        data.extend(struct.pack("<IIIf", player, start, len(xyz), pitch))
        data.extend(xyz.tobytes())
    return bytes(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--download", action="store_true")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    if args.download:
        download([player for player, _, _ in takes], 1)
    data = build()
    if args.check:
        if pack.read_bytes() != data:
            raise SystemExit(f"{pack.name} differs")
    else:
        pack.write_bytes(data)
    print(f"{pack.name} · {len(takes)} takes · {len(data):,} bytes")
