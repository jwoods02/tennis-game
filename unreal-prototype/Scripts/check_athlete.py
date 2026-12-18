"""Audit the two live skeletal meshes and their simulated shots at 60 Hz."""
import json
import math
from pathlib import Path
import sys

from check_recorded import audit as contacts
from pose_trace import playtest, require, samples


def angle(a, b):
    length = math.hypot(*a)*math.hypot(*b)
    require(length > .001, "Degenerate racket axis")
    dot = sum(x*y for x, y in zip(a, b))/length
    return math.degrees(math.acos(min(1., max(-1., dot))))


def shaft(pose):
    return [c-g for c, g in zip(pose[11], pose[10])]


def athlete(rows, side):
    prev = None
    slides, travel = [], []
    flight = longest = 0
    for (actor, frame), row in rows.items():
        if actor != side:
            continue
        point, action, phase, weight, speed, shot, stride = row[:7]
        pose = [row[i:i+3] for i in range(7, len(row), 3)]
        where = f"Player {side}, frame {frame}, action {int(action)}"
        require(0 <= weight <= 1 and 0 <= speed <= 640, f"{where} invalid action or pace")
        require(42 <= pose[0][2] <= 130, f"{where} pelvis height")
        require(45.65 < math.hypot(*shaft(pose)) < 45.85, f"{where} detached racket")
        require(32 < math.dist(pose[6], pose[7]) < 49, f"{where} shoulders spread too far")
        for arm in (0, 1):
            reach = math.dist(pose[6+arm], pose[8+arm])
            require(reach < 60, f"{where} arm {arm} extends {reach:.1f} cm")
        ground = min(p[2] for p in pose[2:6])
        require(ground >= -.5, f"{where} shoe {ground:.1f} cm below surface")
        if prev is None or previous_point != point:
            flight = 0
        else:
            require(frame == last+1, f"{where} missing frame")
            flight = flight+1 if ground > 4 else 0
            longest = max(longest, flight)
            for toe in (2, 4):
                diff = math.dist(prev[toe][:2], pose[toe][:2])
                require(diff < 28, f"{where} shoe moves {diff:.1f} cm")
                if max(prev[toe][2], pose[toe][2]) <= 2:
                    slides.append(diff)
                    require(diff < 5, f"{where} grounded toe slides {diff:.1f} cm")
            if min(abs(phase), abs(previous_phase)) > .175:
                length = math.dist(prev[11], pose[11])
                travel.append(length)
                require(length < 35, f"{where} strings jump {length:.1f} cm")
                require(angle(shaft(prev), shaft(pose)) < 30, f"{where} shaft jumps")
                face = angle(prev[12], pose[12])
                require(min(face, 180.-face) < 35, f"{where} racket flips")
        prev, previous_phase, previous_point, last = pose, phase, point, frame
    require(slides and travel, f"No grounded movement for player {side}")
    require(longest < 15, f"Player {side} floats for {longest} frames")
    p99 = sorted(slides)[int(.99*len(slides))]
    require(p99 < 2., f"Player {side} repeatedly skates on a planted foot")
    print(f"Player {side} · grounded toe travel p99 {p99:.2f} cm, max {max(slides):.2f} cm "
          f"· longest flight {longest} frames · peak strings step outside swing {max(travel):.1f} cm")


def audit(log):
    require("Tennis graph passed" in log, "Native graph check did not pass")
    contacts(log)
    rows = samples(log, "AthletePose", (0, 1), 48)
    require(len(rows) >= 600, "Missing athlete skeletal traces")
    for side in (0, 1):
        athlete(rows, side)
    events = list(map(json.loads, playtest(log).splitlines()))
    shots = [e for e in events if e["event"] == "shot"]
    feeds = [e for e in events if e["event"] == "opening"]
    require(feeds and all(e["hits"] == 0 and e["actor"] == "cpu" for e in feeds), "Invalid opening feed")
    require(all(e["engine"] == "athlete" and e["source"] for e in shots), "Missing stroke provenance")
    moving = [e for e in shots if e["speedMps"] > 2.14]
    require(any(e.get("stride") for e in moving), "No running stroke")
    print(f"{len(feeds)} openings · {len(shots)} returns from {len({e['source'] for e in shots})} "
          f"captures · {len(moving)} contacts above 2.14 m/s")


if __name__ == "__main__":
    audit(Path(sys.argv[1]).read_text())
