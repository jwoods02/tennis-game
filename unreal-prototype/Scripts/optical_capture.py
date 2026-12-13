"""Convert Lublin 3DTennisDS groundstroke trials to Baseline OPT1 clips."""

import argparse
import hashlib
import json
import math
import re
import struct
import subprocess
from pathlib import Path
from zipfile import ZipFile

import numpy as np

ROOT = Path(__file__).resolve().parents[1] / "Saved" / "Optical"
SOURCE = "https://tennisdb.cs.pollub.pl/wp-content/uploads/2022/12/"
CREDIT = ("The used tennis motion capture dataset was obtained from "
          "https://tennisdb.cs.pollub.pl at the Lublin University of Technology.")
RATE = 100
LENGTH = 68.5
CENTER = 50.74
SIDES = ("Left", "Right")
SEGMENTS = ("FEP", "FEO", "TIO", "HEE", "TOE", "CLO", "HUO", "RAO", "FIN")
LIMB = ("Hip", "Knee", "Ankle", "Heel", "Toe", "Shoulder", "Elbow", "Wrist")
FIELDS = ("Pelvis", "Head", "Chest", "HeadForward",
          *(side + bone for side in SIDES for bone in LIMB),
          "LeftKnuckle", "RightKnuckle", "RacketButt", "RacketTip", "RacketFace")
HEADER = struct.Struct("<4sii")
CLIP = struct.Struct("<4i2f")
CURATED = {
    "1F4", "2F2", "2F6", "2F7", "2F8", "3F2", "3F4", "4F3", "5F10", "7F7",
    "1B11", "2B1", "2B2", "2B3", "2B4", "2B9", "3B8", "4B7", "5B7", "7B1",
}


def read_c3d(data):
    """Read Intel float C3D point data and skip any interleaved analog samples."""
    block, magic, count, analog, first, last, _, scale, start, _, rate = struct.unpack_from("<BB5HfHHf", data)
    offset = (block - 1) * 512
    if magic != 80 or data[offset + 3] != 84 or scale >= 0 or rate != RATE:
        raise ValueError("expected a 100 Hz little-endian float C3D")
    offset += 4
    groups, strings = {}, {}
    while True:
        width, group = struct.unpack_from("<bb", data, offset)
        if not width or not group:
            break
        offset += 2
        name = data[offset:offset + abs(width)].decode("ascii").strip()
        offset += abs(width)
        step, = struct.unpack_from("<h", data, offset)
        if group < 0:
            groups[-group] = name
        elif name in ("UNITS", "LABELS", "LABELS2"):
            kind, ndim = struct.unpack_from("<bB", data, offset + 2)
            pos = offset + 4
            dims = data[pos:pos + ndim]
            if kind == -1 and dims and dims[0]:
                pos += ndim
                strings[group, name] = [
                    data[i:i + dims[0]].decode("latin1").strip()
                    for i in range(pos, pos + math.prod(dims), dims[0])
                ]
        if step == 0:
            break
        if step < 2:
            raise ValueError("invalid C3D parameter offset")
        offset += step
    points = {k: v for (g, k), v in strings.items() if groups.get(g) == "POINT"}
    names = points["LABELS"] + points.get("LABELS2", [])
    if len(names) != count or points["UNITS"] != ["mm"] or last - first < 4:
        raise ValueError("inconsistent POINT parameters")
    stride = count * 4 + analog
    raw = np.frombuffer(data, "<f4", (last - first + 1) * stride, (start - 1) * 512)
    samples = raw.reshape(-1, stride)[:, :count * 4].reshape(-1, count, 4)
    xyz = samples[:, :, :3] * [-.1, .1, .1]
    xyz[samples[:, :, 3] < 0] = np.nan
    aliases = {"Dol": "RH7", "Srodek": "RH6"}
    labels = [name.split(":")[-1].strip() for name in names]
    return {aliases.get(k, k): xyz[:, i] for i, k in enumerate(labels)}


def unit(x):
    lengths = np.linalg.norm(x, axis=-1, keepdims=True)
    if np.any(lengths < 1e-6):
        raise ValueError("degenerate direction")
    return x / lengths


def repair(track):
    good = np.isfinite(track).all(axis=1)
    if not good.all():
        valid = np.flatnonzero(good)
        if not good[0] or not good[-1] or np.diff(valid).max() > 4:
            raise ValueError("unbounded or long marker dropout")
        for axis in track.T:
            axis[~good] = np.interp(np.flatnonzero(~good), valid, axis[good])
    return int((~good).sum())


def rigid_racket(markers):
    tip, b1, b2, a1, a2, _, end = markers.transpose(1, 0, 2)
    axis = unit(tip - end)
    face = unit(np.cross(axis, b1 + b2 - a1 - a2))
    basis = np.stack([axis, np.cross(face, axis), face], axis=2)
    template = np.median((markers - end[:, None]) @ basis, axis=0)
    if not 65 < template[0, 0] < 75:
        raise ValueError("invalid racket length")
    # A single mistracked marker disagrees with most of its six rigid distances.
    distances = np.linalg.norm(markers[:, :, None] - markers[:, None], axis=-1)
    drift = abs(distances - np.median(distances, axis=0))
    inliers = np.median(drift, axis=2) < 1.5
    if inliers.sum(axis=1).min() < 5:
        raise ValueError("insufficient rigid markers")
    weights = inliers[:, None, :] / inliers.sum(axis=1)[:, None, None]
    pivot = weights @ template
    position = weights @ markers
    centered = template - pivot
    observed = markers - position
    u, _, vt = np.linalg.svd(centered.swapaxes(1, 2) @ (observed * inliers[:, :, None]))
    u[:, :, -1] *= np.sign(np.linalg.det(u @ vt))[:, None]
    rotation = u @ vt
    residual = np.linalg.norm(centered @ rotation - observed, axis=-1) * inliers
    axis, face = rotation[:, 0], rotation[:, 2]
    flips = (face[1:] * face[:-1]).sum(axis=1) < 0
    face[1:] *= np.cumprod(np.where(flips, -1., 1.))[:, None]
    mid = position + ((template[0] + template[-1]) / 2 - pivot) @ rotation
    return mid[:, 0] - axis * (LENGTH / 2), axis, face, residual.max(), int((~inliers).sum()), int(flips.sum())


def sample(values, frame):
    index = min(len(values) - 2, max(0, math.floor(frame)))
    return values[index] + np.clip(frame - index, 0, 1) * (values[index + 1] - values[index])


def strike_frame(axis, center):
    crossings = np.flatnonzero((axis[:-1, 0] < 0) & (axis[1:, 0] >= 0) & (abs(axis[:-1, 1]) > .5))
    if not len(crossings):
        raise ValueError("no forward shaft crossing")
    speed = np.diff(center[:, 0]) * RATE
    i = crossings[np.argmax(speed[crossings])]
    if speed[i] < 250:
        raise ValueError("no forward swing")
    return i - axis[i, 0] / (axis[i + 1, 0] - axis[i, 0])


def head_forward(points):
    forward = points["HEDA"] - points["HEDO"]
    up = points["HEDP"] - points["HEDO"]
    # Some source head frames have both anterior and superior axes inverted.
    if np.nanmedian(up[:, 2]) < 0:
        if np.nanmedian(forward[:, 0]) >= 0:
            raise ValueError("ambiguous head axes")
        return -forward, True
    return forward, False


def body_tracks(points, mirrored, gaze):
    sides = "RL" if mirrored else "LR"
    body = np.stack([
        points["PELO"], points["HEDO"], (points["LCLO"] + points["RCLO"]) / 2,
        gaze,
        *(points[s + key] for s in sides for key in SEGMENTS[:-1]),
        *(points[s + "FIN"] for s in sides)
    ], axis=1)
    if mirrored:
        body[:, :, 1] *= -1
    # Symmetric local quadratic fit keeps fast elbow motion in phase.
    body[2:-2] = (-3 * (body[:-4] + body[4:]) + 12 * (body[1:-3] + body[3:-1]) + 17 * body[2:-2]) / 35
    body[:, 3] = unit(body[:, 3])
    return body


def convert(points, wing):
    used = ["PELO", "HEDO", "HEDA", *(f"RH{i}" for i in range(1, 8))]
    used += [s + k for s in "LR" for k in SEGMENTS]
    gaps = sum(repair(points[k]) for k in used)
    markers = np.stack([points[f"RH{i}"] for i in range(1, 8)], axis=1)
    butt, axis, face, error, dropped, flips = rigid_racket(markers)
    strike = strike_frame(axis, butt + CENTER * axis)
    mirrored = bool(sample(axis, strike)[1] * wing < 0)
    gaze, corrected = head_forward(points)
    body = body_tracks(points, mirrored, gaze)
    if mirrored:
        for channel in (butt, axis, face):
            channel[:, 1] *= -1
    if sample(face, strike)[0] < 0:
        face *= -1
    origin = sample(body[:, 0], strike) * [1, 1, 0]
    body[:, :3] -= origin
    body[:, 4:] -= origin
    butt -= origin
    center = butt + axis * CENTER
    tracks = np.concatenate([body, np.stack([butt, butt + axis * LENGTH, face], axis=1)], axis=1)
    hit = sample(tracks, strike)
    near = np.abs(np.arange(len(tracks)) - strike) < .1 * RATE
    right = np.linalg.norm(body[:, 19] - butt, axis=1)
    left = np.linalg.norm(body[:, 11] - butt, axis=1)
    entry = hit[0] - sample(body[:, 0], strike - .25 * RATE)
    exit_delta = sample(body[:, 0], strike + .25 * RATE) - hit[0]
    speed = sample(np.gradient(center, axis=0), strike) * RATE
    links = np.array([(4, 5), (5, 6), (9, 10), (10, 11), (11, 20),
                      (12, 13), (13, 14), (17, 18), (18, 19), (19, 21)])
    lengths = np.linalg.norm(body[:, links[:, 0]] - body[:, links[:, 1]], axis=2)
    stretch = np.ptp(lengths, axis=0).max()
    acceleration = np.linalg.norm(np.diff(body, n=2, axis=0), axis=2).max()
    flags = []
    for condition, reason in (
        (min(strike, len(body) - 1 - strike) < 18, "short"),
        (error > 3, "nonrigid"),
        (np.max(np.linalg.norm(np.diff(face, axis=0), axis=1)) > .85, "face jump"),
        (stretch > 9, "limb length jump"),
        (acceleration > 6, "body jump"),
        (np.max(right[near]) > 14, "dominant wrist"),
        (wing < 0 and np.max(left[near]) > 23, "support wrist"),
        (hit[24, 0] < .7, "oblique face"),
        (sample(center, strike)[1] * wing < 40, "wrong side"),
    ):
        if condition:
            flags.append(reason)
    score = (100 - 5 * error - 30 * (1 - hit[24, 0]) - gaps - dropped - flips
             - max(0, 42 - strike) - max(0, 33 - (len(body) - 1 - strike))
             - max(0, 10 - speed[0] / 100))
    metadata = dict(frames=len(body), strike=round(float(strike), 5), mirrored=mirrored, head_reversed=corrected,
                    score=round(float(score), 1), flags=flags, repaired=gaps,
                    maxLimbVariationCm=round(float(stretch), 3), excludedMarkers=dropped,
                    faceSignChanges=flips, maxMarkerErrorCm=round(float(error), 3),
                    wristToButtCm=[round(float(v), 2) for v in (sample(left, strike), sample(right, strike))])
    for name, vector in dict(strings=sample(center, strike), face=unit(hit[24]), velocity=speed,
                             approach=entry, recovery=exit_delta, stance=hit[14] - hit[6],
                             pelvis=hit[0], leftAnkle=hit[6], rightAnkle=hit[14]).items():
        metadata[name] = vector.round(3).tolist()
    return tracks, strike, metadata


def collect(raw, selected, download):
    files, clips, rejected = {}, [], {}
    for player in range(1, 11):
        for wing, code in ((1, "F"), (-1, "B")):
            prefix = f"{player}{code}"
            if selected and not any(k.startswith(prefix) for k in selected):
                continue
            name = f"tp{player}_{code.lower()}hb"
            path = raw / (name + ".zip")
            if download and not path.exists():
                raw.mkdir(parents=True, exist_ok=True)
                subprocess.run(["curl", "-fsSL", "--retry", "2", "--remove-on-error", SOURCE + path.name,
                                "-o", str(path)], check=True)
            files[path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
            with ZipFile(path) as archive:
                # tp4_fhb/s5 is misnamed s4 inside the archive. Use the directory ID.
                trials = [(int(m[1]), p) for p in archive.namelist()
                          if (m := re.fullmatch(fr"{name}/s(\d+)/{name}_s\d+\.c3d", p))]
                if not trials or len({n for n, _ in trials}) != len(trials):
                    raise ValueError(f"missing or duplicate trials in {path}")
                for shot, member in sorted(trials):
                    key = prefix + str(shot)
                    if selected and key not in selected:
                        continue
                    try:
                        tracks, strike, meta = convert(read_c3d(archive.read(member)), wing)
                    except (KeyError, ValueError, struct.error) as exc:
                        rejected[key] = [str(exc)]
                        continue
                    if meta["flags"]:
                        rejected[key] = meta["flags"]
                        continue
                    header = CLIP.pack(player, wing, shot, len(tracks), RATE, strike)
                    clips.append((dict(id=key, **meta), header + tracks.round(5).astype("<f4").tobytes()))
    missing = selected - {meta["id"] for meta, _ in clips}
    if missing or not clips:
        raise ValueError(f"missing or rejected clips {sorted(missing)}: {rejected}")
    binary = HEADER.pack(b"OPT1", len(clips), len(FIELDS)) + b"".join(blob for _, blob in clips)
    manifest = dict(credit=CREDIT, source=SOURCE, archives=files, hz=RATE, fields=FIELDS,
                    sha256=hashlib.sha256(binary).hexdigest(), clips=[meta for meta, _ in clips], rejected=rejected)
    return binary, manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--raw", type=Path, default=ROOT / "raw")
    parser.add_argument("--output", type=Path, default=ROOT / "clips.bin")
    parser.add_argument("--download", action="store_true", help="fetch missing source archives")
    choice = parser.add_mutually_exclusive_group()
    choice.add_argument("--select", nargs="+", default=[], help="only the listed trials, e.g. 2F2 2B2")
    choice.add_argument("--curated", action="store_true", help="ten trials per wing for the runtime")
    args = parser.parse_args()
    binary, manifest = collect(args.raw, CURATED if args.curated else set(args.select), args.download)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(binary)
    args.output.with_suffix(".json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf8")
    print(f"{len(manifest['clips'])} clips, {len(manifest['rejected'])} rejected, {len(binary):,} bytes")


if __name__ == "__main__":
    main()
