"""Read the pose trace that a scripted rally or drill run writes to its log."""
import json
import math
from pathlib import Path
import re

PLAYTESTS = Path(__file__).resolve().parents[1] / "Saved" / "Playtests"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def playtest(log):
    match = re.search(r"Playtest: (.+[.]jsonl)", log)
    require(match, "Missing playtest file name")
    return (PLAYTESTS / Path(match[1]).name).read_bytes()


def samples(log, name, fields, width, points=None):
    rows = {}
    for line in log.splitlines():
        if f" {name} " not in line:
            continue
        values = list(map(float, line.split(f" {name} ")[1].split()))
        require(len(values) == width and all(map(math.isfinite, values)), line)
        row = tuple(int(values[i]) for i in fields)
        require(row not in rows, f"Duplicate {name} at {row}")
        if points is not None:
            require(points.setdefault(row[0], int(values[1])) == values[1], f"Wrong point at {row}")
        rows[row] = values[max(fields)+1:]
    return rows


def impacts(events, points, bodies, count):
    for event in map(json.loads, events.splitlines()):
        if event["event"] != "shot":
            continue
        side = int(event["actor"] == "cpu")
        hit = event["ms"]*.06
        candidates = [k for k in {math.floor(hit), math.ceil(hit), math.ceil(hit)+1}
                      if 1 < k <= count and points[k] == event["point"] and 0 <= bodies[k, side][1] < 1]
        require(len(candidates) == 1 and abs(candidates[0]-hit) < 1.1, f"Missed contact near frame {hit}")
        f = candidates[0]
        yield event, f, side


def angle(a, b):
    dot = sum(x*y for x, y in zip(a, b)) / (math.hypot(*a)*math.hypot(*b))
    if len(a) == 4:
        return 2*math.degrees(math.acos(min(1, abs(dot))))
    return math.degrees(math.acos(min(1, max(-1, dot))))


def elbow_angle(arm):
    upper = [x-y for x, y in zip(arm[2:5], arm[5:8])]
    lower = [x-y for x, y in zip(arm[8:11], arm[5:8])]
    return angle(upper, lower)


def foot(x, y, z, yaw, heel):
    # The ankle rotates around the forefoot as the heel rises.
    angle = math.radians(heel)
    offset = 16*(1-math.cos(angle)) + 13.4657*math.sin(angle)
    height = 16*math.sin(angle) - 13.4657*(1-math.cos(angle))
    return [x + offset*math.cos(math.radians(yaw)), y + offset*math.sin(math.radians(yaw)),
            z + height + 8, yaw, heel]
