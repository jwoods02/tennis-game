"""Check live recorded contacts against the rally's shot events."""
import json
import math
from pathlib import Path
import sys

from pose_trace import playtest, require, samples


def audit(log):
    events = map(json.loads, playtest(log).splitlines())
    shots = [e for e in events if e["event"] == "shot"]
    hits = samples(log, "Impact", (0, 1), 12)
    grips = samples(log, "RecordedGrip", (0, 1), 6)
    if "Drives complete:" in log:
        require("Lob return contacts: passed" in log, "Missed contact on a rising, peak or dropping lob")
        require("Descending slices: passed" in log, "A slice missed contact or drove upwards")
        require("Active recovery: passed" in log, "Ready stance lost continuity, weight transfer or toe contact")
        require("Last-tick backhand: passed" in log, "Late release changed the backhand path")
    else:
        require({e["actor"] for e in shots} == {"human", "cpu"}, "No exchange between players")
    require(shots and len(hits) == len(shots) and grips.keys() == hits.keys(), "Missing recorded impacts or grips")
    gaps = []
    for event, ((frame, far), row) in zip(shots, hits.items()):
        require(far == int(event["actor"] == "cpu"), f"Wrong hitter on frame {frame}")
        support, *court_strings = grips[frame, far]
        two_hands = event["wing"] == "backhand" and event["stroke"] != "slice"
        require(support == int(two_hands), f"Wrong support hand on frame {frame}")
        point, ball, strings = int(row[0]), row[1:4], row[4:7]
        require(event["recorded"] and point == event["point"], f"Wrong recording at point {point}")
        sign = -1 if far else 1
        require(math.dist([sign*ball[0], sign*ball[1], ball[2]], event["ball"]) < .01,
                f"Wrong contact at point {point}")
        require(math.dist([sign*strings[0], sign*strings[1], strings[2]], court_strings) < .01,
                f"Wrong mesh placement on frame {frame}")
        gap = math.dist(event["strings"], court_strings)
        require(gap < .02, f"Point {point} at {event['ms']} ms, rendered strings {gap:.2f} cm from simulated centre")
        require(abs(math.dist(ball, strings) - math.hypot(3.35, event["offsetCm"])) < .02,
                f"Contact misses the string bed at frame {frame}")
        face = [sign * row[7], sign * row[8], row[9]]
        require(abs(sum(a*b for a,b in zip(face, event["face"]))) > .999 * math.hypot(*event["face"]), f"Face mismatch at frame {frame}")
        gaps.append(gap)
    cpu = sum(e["actor"] == "cpu" for e in shots)
    print(f"{len(shots)-cpu} human and {cpu} CPU returns · largest string position error {max(gaps):.3f} cm")


if __name__ == "__main__":
    audit(Path(sys.argv[1]).read_text())
