"""Assemble the offline stroke comparison from Unreal's evaluated player exports."""

import argparse
import base64
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess

from check_drives import impacts, playtest, require, samples, saved

scripts = Path(__file__).resolve().parent
folders = dict(A="Control", B="Raw", C="Fit", D="Play", E="Clear")
solo_rallies = dict(mixed="Mixed rally", paced="Court pace")
telemetry = struct.Struct("<50f")
footwork = {
    318: "Wide forehand",
    570: "Low forehand",
    780: "Backhand chase",
    895: "Backhand recovery",
    1250: "End of point",
    2040: "Backhand slice",
    2310: "Wide slice",
    2360: "Recovery steps",
}


def encode(data):
    return base64.b64encode(data).decode("ascii")


def markers():
    tracks = {}
    with (saved.parent / "Content/Player/Groundstrokes.opt").open("rb") as stream:
        magic, count, columns = struct.unpack("<4sii", stream.read(12))
        require(magic == b"OPT1" and columns == 25, "Unsupported optical pack")
        for _ in range(count):
            player, wing, trial, frames, hz, strike = struct.unpack("<4i2f", stream.read(24))
            key = f"{player}{'F' if wing > 0 else 'B'}{trial}"
            data = stream.read(frames*columns*12)
            require(len(data) == frames*columns*12, "Incomplete optical clip")
            tracks[key] = dict(frames=frames, hz=hz, strike=strike, xyz=encode(data))
    return tracks


def geometry(raw):
    vertices, indices, sections = struct.unpack_from("<3I", raw)
    start = 12 + 20*vertices + 4*indices
    stride = (sections*4 + 2)*12
    frames, tail = divmod(len(raw)-start, stride)
    require(frames > 0 and not tail, "Incomplete mesh export")
    return raw[:start], memoryview(raw)[start:], stride, frames


def describe(event, index, kind, names):
    z = round(event["contact"][2])
    wing = event["wing"].title()
    height = "Low" if z < 82 else "High" if z > 118 else "Middle"
    if kind in solo_rallies:
        group, label = solo_rallies[kind], f'Point {event["point"]}'
        key = f'{kind}-{event["point"]}-{index}'
    elif kind == "rally":
        group, label = "Rally", f'Shot {event["hits"]}'
        key = f'rally-{event["hits"]}'
    elif kind == "challenge":
        group, label = "New feeds", names[index]
        key = f"challenge-{index}"
    else:
        key = f"drive-{index}"
        if index >= 34:
            group, label = "Pressure", ("Stretched", "Jammed", "Defensive")[(index-34)//2]
        elif index >= 30:
            group, label = "Power", "Short load" if index < 32 else "Full load"
        else:
            group, label = ("Wide balls" if index >= 24 else "Drives"), height
    miss = event["miss"] if event["event"] == "miss" else ""
    return dict(id=key, group=group, label=label, wing=wing, height=height,
                miss=miss, error=event["timingMs"],
                stroke=event["stroke"].title(), z=z, charge=round(event["charge"]*100))


def observed(log):
    result = {}
    for line in log.splitlines():
        if " Optical " not in line:
            continue
        fields = line.split(" Optical ")[1].split()
        if len(fields) != 6 or fields[1] != "0" or not fields[0].isdigit():
            continue
        n, _, source, frame, weight, _ = fields
        result[int(n)] = source, float(frame), float(weight)
    return result


def pack(folder, key, data, joints, contact, ball):
    # Keep every evaluated frame intact. C jumps to one extra, explicitly interpolated stop.
    def between(buffer, stride):
        values = memoryview(buffer).cast("f")
        size = stride//4
        a = int(contact)*size
        t = contact % 1
        return [x+(y-x)*t for x, y in zip(values[a:a+size], values[a+size:a+2*size])]

    stride = len(data)//(len(joints)//telemetry.size)
    pose = between(data, stride)
    if ball is not None:
        pose[-3:] = ball
    frames = bytes(data) + struct.pack(f"<{len(pose)}f", *pose)
    joints += telemetry.pack(*between(joints, telemetry.size))
    (folder / "takes" / f"{key}.js").write_text(
        f'window.studyTakes["{key}"]=["{encode(frames)}","{encode(joints)}"];')


def highlights(shots, events, points, bodies, count):
    hits = [(e, f) for e, f in shots if f < count and points[f+1] == points[f]]
    require(hits, "No complete near-side contacts in rally")
    chosen = {}
    for event in map(json.loads, events.splitlines()):
        if event["event"] != "miss" or event["actor"] != "human":
            continue
        # A miss can be scored well after the swing. Find its actual phase crossing.
        end = min(round(event["ms"]*.06)+1, count-1)
        swing = next((k for k in range(end, max(1, end-90), -1)
                      if points[k-1] == points[k] == points[k+1] == event["point"]
                      and bodies[k-1, 0][1] < 0 <= bodies[k, 0][1]), None)
        if swing:
            chosen[swing] = event
            break
    running = sorted(hits, key=lambda pair: abs(pair[0]["humanVelocity"][1]), reverse=True)
    strokes = set()
    for event, frame in running:
        if len(chosen) >= 8:
            break
        key = event["wing"], event["stroke"]
        if key not in strokes:
            chosen[frame] = event
            strokes.add(key)
    for measure in (lambda e: e["horizontalKmh"], lambda e: -e["contact"][2],
                    lambda e: e["contact"][2], lambda e: abs(e["timingMs"]),
                    lambda e: abs(e["contact"][1])):
        if len(chosen) >= 8:
            break
        event, frame = max(hits, key=lambda pair: measure(pair[0]))
        chosen[frame] = event
    return [(chosen[f], f) for f in sorted(chosen)]


def collect(folder, version, kind, catalog, out, compare_feet=False):
    solo = kind in solo_rallies
    rally = kind == "rally" or solo
    logname = "match" if rally else kind
    text = (folder / f"{logname}.log").read_text()
    require("Animation mismatch" not in text and "Animation missed" not in text, f"Pose errors in {folder}")
    binary = "rally" if rally else kind
    header, poses, stride, count = geometry((folder / f"{binary}.bin").read_bytes())
    require(catalog.setdefault("geometry", encode(header)) == encode(header),
            f"Player geometry differs in {folder}/{kind}. Regenerate all versions with the same skin.")
    points = {}
    bodies = samples(text, "DrivePose", (0, 2), 16, points)
    arms = samples(text, "DriveArm", (0, 1, 2), 30)
    legs = samples(text, "RallyLeg", (0, 2, 3), 15)
    stances = samples(text, "Stance", (0, 1), 3)
    optical = observed(text)
    require(len(bodies) == 2*count and len(arms) == len(legs) == 4*count,
            f"Different frame counts in {folder}/{kind} log and mesh")
    events = playtest(text)
    shots = [(e, f) for e, f, side in impacts(events, points, bodies, count) if not side]
    names = {}
    if solo:
        shots = highlights(shots, events, points, bodies, count) if version == "D" else []
    if kind == "catalog":
        require(count == 6960 and len(shots) == 40, "Expected 40 controlled feeds")
    if kind == "challenge":
        names = {int(i): name for i, name in re.findall(r" Challenge (\d+) ([^\n]+)", text)}
        for event in map(json.loads, events.splitlines()):
            if event["event"] != "miss" or event["actor"] != "human":
                continue
            # On an early release the game can register a miss long after the player has swung.
            swing = min(k for k, point in points.items()
                        if point == event["point"] and bodies[k, 0][1] >= 0)
            shots.append((event, swing))
        shots.sort(key=lambda pair: pair[1])
        require(count == 192*len(names) and len(shots) == len(names), "Incomplete challenge set")

    def save(meta, start, length, contact, time, ball, source=None, step=False):
        clip = catalog["clips"].setdefault(meta["id"], dict(**meta, variants={}))
        require(all(meta[k] == clip[k] for k in meta), f"Unmatched shots for {meta['id']}")
        require(0 <= contact < length-1, f"Invalid contact for {meta['id']}")
        require(not source or source in catalog["sources"], f"Unknown source {source}")
        key = meta["id"]+"-"+version
        joints = bytearray()
        for k in range(start+1, start+length+1):
            left, right = (arms[k, 0, h] for h in (0, 1))
            leg, other = (legs[k, 0, h] for h in (0, 1))
            sid, pos, amount = optical.get(k, (None, -1, 0))
            if source != sid:
                pos, amount = -1, 0
            joints += telemetry.pack(*left[2:14], *right[2:23], *leg[1:7], *other[1:7],
                                     pos, amount, *bodies[k, 0][3:6])
        clip["variants"][version] = dict(frames=length, contact=contact, source=source, step=step, time=time)
        pack(out, key, poses[start*stride:(start+length)*stride], joints, contact, ball)

    if compare_feet:
        # Use the shared movie clock, independent of the closest ball contact.
        for mark, label in footwork.items():
            frame = mark*60/100
            start = int(frame)-51
            require(start+112 <= count, f"Short footwork export in {folder}, need 24.62 seconds")
            meta = dict(id=f"footwork-{mark}", group="Footwork", label=label, point=points[int(frame)+1])
            save(meta, start, 112, frame-start, mark/100, None)
        print(f"{folder.name} · {len(footwork)} footwork windows")

    for i, (event, f) in enumerate(shots):
        if version in "BC" and event["stroke"] == "slice":
            continue
        if not rally:
            length = 174 if kind == "catalog" else 192
            start = i*length
        else:
            start = max(0, f-1-68)
            end = min(count, start+132)
            if solo:
                while points[start+1] != points[f]:
                    start += 1
                while points[end] != points[f]:
                    end -= 1
            length = end-start
        meta = describe(event, f if solo else i, kind, names)
        if solo:
            meta.update(film=kind, feedback=meta["miss"] or event["feedback"], speed=round(event["horizontalKmh"]))
        contact = f-1-start if meta["miss"] else f-1-start-bodies[f, 0][1]
        source = optical[f][0] if f in optical else None
        time = (start+contact)/60 if solo else event["ms"]/1000
        ball = None if meta["miss"] else event["contact"]
        save(meta, start, length, contact, time, ball, source, bool(stances.get((f, 0), [0])[0]))
    if shots:
        print(f"{folder.name}/{kind} · {len(shots)} near-side swings · {count} evaluated frames")
    if compare_feet:
        return [(e["ms"], e["point"], e["actor"], e["event"], e["wing"], e["stroke"])
                for e in map(json.loads, events.splitlines())
                if e["event"] in ("shot", "miss", "feed") and e["ms"] <= max(footwork)*10+1000]


def build(root, out, versions, films=True, first_fit=False):
    if first_fit or "E" in versions:
        require("D" in versions, "Include version D when comparing against the first fit.")
        versions = versions.replace("E", "")+"E"
    out.mkdir(parents=True, exist_ok=True)
    (out / "takes").mkdir(exist_ok=True)
    catalog = dict(clips={}, sources=markers(), films={})

    def film(folder, key, name):
        movie = folder / "Rally.mp4"
        if not films or not movie.is_file():
            return
        if movie.stat().st_mtime_ns < (folder / "rally.bin").stat().st_mtime_ns:
            print(f"Skipping {movie} because its motion export is newer")
            return
        shutil.copyfile(movie, out / name)
        catalog["films"][key] = name

    for version in versions:
        folder = root / folders[version]
        collect(folder, version, "catalog", catalog, out)
        if version in "ADE":
            collect(folder, version, "rally", catalog, out)
            if version != "E":
                film(folder, version, f"{folders[version]}.mp4")
        if version == "E" and not (root / "Play" / "challenge.bin").is_file():
            continue
        if version in "ADE" and (folder / "challenge.bin").is_file():
            collect(folder, version, "challenge", catalog, out)
    varied = root / "Varied"
    if "D" in versions and (varied / "rally.bin").is_file():
        original = root / "CheckInMixed"
        compare_feet = "E" in versions and (original / "rally.bin").is_file()
        timeline = collect(varied, "D", "mixed", catalog, out, compare_feet)
        if compare_feet:
            reference = collect(original, "E", "mixed", catalog, out, True)
            require(timeline == reference, "Footwork films need matching feeds, strokes and event times")
        film(varied, "mixed", "Varied.mp4")
        if compare_feet and "mixed" in catalog["films"]:
            film(original, "firstFit", "FirstFit.mp4")
    paced = root / "Paced"
    if "D" in versions and (paced / "rally.bin").is_file():
        collect(paced, "D", "paced", catalog, out)
        film(paced, "paced", "Paced.mp4")
    catalog["clips"] = list(catalog["clips"].values())
    data = json.dumps(catalog, separators=(",", ":"), allow_nan=False)
    (out / "catalog.js").write_text("window.studyTakes={};window.catalog="+data+";")
    print(f'{len(catalog["clips"])} clips · {out/"index.html"}')


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=saved)
    parser.add_argument("--out", type=Path, default=saved/"Study")
    parser.add_argument("--versions", default="ABCD")
    parser.add_argument("--no-films", action="store_true")
    parser.add_argument("--first-fit", action="store_true",
                        help="Add Clear as version E, plus matching CheckInMixed / Varied footwork windows")
    parser.add_argument("--assets-only", action="store_true")
    args = parser.parse_args()
    if not args.assets_only:
        build(args.root, args.out, args.versions, not args.no_films, args.first_fit)
    subprocess.run(["node", scripts / "study/bundle.mjs", args.out.resolve()], check=True)
