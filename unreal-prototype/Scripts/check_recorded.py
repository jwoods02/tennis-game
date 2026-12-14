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
    near = [row for (_, far), row in hits.items() if not far]
    require(shots and len(near) == len(shots), "Missing recorded impacts")
    gaps = []
    for event, row in zip(shots, near):
        point, ball, strings = int(row[0]), row[1:4], row[4:7]
        require(event["recorded"] and point == event["point"], f"Wrong recording at point {point}")
        require(math.dist(ball, event["ball"]) < .01, f"Wrong contact at point {point}")
        gap = math.dist(ball, strings)
        require(gap <= 3.35, f"Point {point} at {event['ms']} ms, strings {gap:.2f} cm from ball centre")
        gaps.append(gap)
    print(f"{len(shots)} recorded returns · furthest string centre {max(gaps):.2f} cm from ball centre")


if __name__ == "__main__":
    audit(Path(sys.argv[1]).read_text())
