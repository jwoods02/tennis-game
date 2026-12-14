"""Check live recorded contacts against the rally's shot events."""
import json
import math
from pathlib import Path
import sys

from pose_trace import playtest, require, samples


def audit(log):
    events = map(json.loads, playtest(log).splitlines())
    shots = [e for e in events if e["event"] == "shot" and e["actor"] == "human"]
    hits = samples(log, "Impact", (0, 1), 12)
    grips = samples(log, "RecordedGrip", (0,), 2)
    near = [(frame, row) for (frame, far), row in hits.items() if not far]
    if "Drives complete:" in log:
        require("Active recovery: passed" in log, "Ready stance lost continuity, weight transfer or toe contact")
        require("Last-tick backhand: passed" in log, "Late release changed the backhand path")
    require(shots and len(near) == len(shots), "Missing recorded impacts")
    gaps = []
    for event, (frame, row) in zip(shots, near):
        two_hands = event["wing"] == "backhand" and event["stroke"] != "slice"
        require(grips[frame,][0] == int(two_hands), f"Wrong support hand on frame {frame}")
        point, ball, strings = int(row[0]), row[1:4], row[4:7]
        require(event["recorded"] and point == event["point"], f"Wrong recording at point {point}")
        require(math.dist(ball, event["ball"]) < .01, f"Wrong contact at point {point}")
        gap = math.dist(ball, strings)
        require(gap <= 3.35, f"Point {point} at {event['ms']} ms, strings {gap:.2f} cm from ball centre")
        gaps.append(gap)
    print(f"{len(shots)} recorded returns · furthest string centre {max(gaps):.2f} cm from ball centre")


if __name__ == "__main__":
    audit(Path(sys.argv[1]).read_text())
