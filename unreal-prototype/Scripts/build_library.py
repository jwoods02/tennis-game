"""Validate the Unreal replays and package the near player's motion for offline review."""
import base64
import json
import math
from pathlib import Path
import struct
import subprocess

from check_drives import check, check_view, elbow_angle, impacts, playtest, require, samples, saved

out = saved / "Library"


def encode(data):
    return base64.b64encode(data).decode("ascii")


def capture(name, count):
    raw = (out / f"{name}.bin").read_bytes()
    vertices, indices, sections = struct.unpack_from("<3I", raw)
    start = 12 + 20*vertices + 4*indices
    stride = (sections*4 + 2)*12
    require(len(raw) == start + count*stride, f"Incomplete capture {name}")
    return raw[:start], memoryview(raw)[start:], stride


def take(raw, stride, start, clip, fraction, contact, arms):
    data = bytearray(raw[start*stride:(start+clip["frames"])*stride])
    # Offset the whole clip by the subframe delay, keeping playback at a uniform 60 Hz.
    if fraction:
        values = memoryview(data).cast("f")
        width = stride//4
        for i in range(len(values)-1, width-1, -1):
            values[i] += fraction*(values[i-width]-values[i])
    # The ball changes direction between samples. Use its exact simulation position here.
    struct.pack_into("<3f", data, stride*(clip["contact"]+1)-12, *contact)
    angles = []
    for k in range(start+1, start+clip["frames"]+1):
        for hand in (0, 1):
            row = arms[k, 0, hand]
            if fraction and k > start+1:
                prev = arms[k-1, 0, hand]
                row = [x+fraction*(y-x) for x, y in zip(row[:11], prev)]
            angles.append(round(elbow_angle(row)))
    clip["elbows"] = angles
    (out / clip["path"]).write_text(f'window.takes["{clip["id"]}"]="{encode(data)}";')


def describe(event, index, rally):
    z = event["contact"][2]
    wing = event["wing"].title()
    height = "Low" if z < 82 else "High" if z > 118 else "Middle"
    if rally:
        group = "Rally"
        label = f'Shot {event["hits"]} · {wing}'
    elif index >= 34:
        group = "Pressure"
        label = ("Stretched", "Jammed", "Defensive")[(index-34)//2]
    elif index >= 30:
        group = "Power"
        label = "Short" if index < 32 else "Full"
    else:
        group = "Wide balls" if index >= 24 else "Drives"
        label = f"{height} {wing.lower()}"
    return dict(group=group, label=label, wing=wing, height=height, z=z,
                stroke=event["stroke"].title(), charge=event["charge"])


def check_recovery(current, control, frame):
    # A prior step-through can leave a small foot placement difference on the next approach.
    for name, fields, width in (("DrivePose", (0, 2), 16), ("DriveArm", (0, 1, 2), 30), ("RallyLeg", (0, 2, 3), 15)):
        left, right = (samples(log, name, fields, width) for log in (current, control))
        for key, row in left.items():
            if key[1] or not frame-17 <= key[0] <= frame+30:
                continue
            if name == "RallyLeg":
                require(math.dist(row[1:4], right[key][1:4]) < 3 and math.dist(row[4:7], right[key][4:7]) < 3,
                        f"Legs diverge during recovery at {key}")
            else:
                require(row == right[key], f"Upper body diverges during recovery at {key}")


def package(rally, clips):
    name, log, count = ("rally", "match", 1081) if rally else ("catalog", "catalog", 6960)
    current, control = (out / f"{log}{suffix}.log" for suffix in ("", "-open"))
    check(current, control)
    check(control)
    geometry, poses, stride = capture(name, count)
    other, baseline, _ = capture(name+"-open", count)
    original, before, _ = capture(name+"-previous", count)
    require(geometry == other == original, "Inconsistent player geometry")
    previous = (out / f"{log}-previous.log").read_text()
    require(playtest(previous) == playtest(current.read_text()), "Gameplay changed from prior version")
    prior_stance = samples(previous, "Stance", (0, 1), 3)
    text = current.read_text()
    points = {}
    bodies = samples(text, "DrivePose", (0, 2), 16, points)
    stances = samples(text, "Stance", (0, 1), 3)
    open_text = control.read_text()
    reference = samples(open_text, "Stance", (0, 1), 3)
    arms, prior_arms, open_arms = (samples(t, "DriveArm", (0, 1, 2), 30) for t in (text, previous, open_text))
    shots = [(e, f) for e, f, side in impacts(playtest(text), points, bodies, count) if not side]
    require(len(shots) == (7 if rally else 40), f"Missing shots in {name}")
    steps = set()
    for i, (event, f) in enumerate(shots):
        clip = describe(event, i, rally)
        key = f'rally-{event["hits"]}' if rally else f'drive-{i}'
        start = max(0, f-1-68) if rally else i*174
        through = bool(stances[f, 0][0])
        require(not reference[f, 0][0], "Unexpected step in open control")
        if through:
            steps.add(event["hits"] if rally else i)
        stance = "Step through" if through else "Open"
        if clip["group"] == "Pressure":
            stance = "Outside foot"
        elif not rally and clip["stroke"] == "Slice":
            stance = "Front foot"
        clip.update(id=key, path=f"takes/{key}.js", stance=stance,
                    contact=f-1-start, frames=min(count-start, 132 if rally else 174))
        swing = slice((f-18)*stride, (f+30)*stride)
        if rally and not through and event["hits"]-2 in steps:
            check_recovery(text, open_text, f)
        else:
            require((poses[swing] != baseline[swing]) == through, f"Unexpected pose difference in {key}")
        fraction = bodies[f, 0][1]
        take(poses, stride, start, clip, fraction, event["contact"], arms)
        prior = dict(clip, id=key+"-previous", path=f"takes/{key}-previous.js",
                     stance="Step through" if prior_stance[f, 0][0] else "Open")
        take(before, stride, start, prior, fraction, event["contact"], prior_arms)
        clip["previous"] = prior["id"]
        clips.extend((clip, prior))
        if through or (clip["wing"] == "Backhand" and (rally or clip["group"] == "Wide balls")):
            ref = dict(clip, id=key+"-open", path=f"takes/{key}-open.js", stance="Open")
            take(baseline, stride, start, ref, fraction, event["contact"], open_arms)
            clip["reference"] = ref["id"]
            clips.append(ref)
    expected = {9, 11} if rally else {3, 4, 5, 9, 10, 11, 21, 22, 23, 31, 33}
    require(steps == expected, f"Check stance selection in {name} at {sorted(steps ^ expected)}")
    return geometry


if __name__ == "__main__":
    (out / "takes").mkdir(exist_ok=True)
    clips = []
    geometry = package(False, clips)
    require(package(True, clips) == geometry, "Different player geometry in rally")
    for video in ("Rally.mp4", "Open.mp4", "Previous.mp4"):
        check_view(out / video, 1080)
    catalog = dict(geometry=encode(geometry), clips=clips)
    (out / "catalog.js").write_text("window.takes={};window.catalog="+json.dumps(catalog)+";")
    subprocess.run(["node", Path(__file__).with_name("bundle_library.mjs")], check=True)
    print(f'{out / "index.html"} · 47 clips and {len(clips)-47} controls')
