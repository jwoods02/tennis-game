"""Measure starts, stops and reversals in a movement trace and set them beside human references."""
import csv
import math
import sys

HZ = 60
GAITS = {0: "walk", 1: "run", 2: "sprint"}
REFERENCES = """
References
  Top Spin 4, from root motion   rush 5.75 m/s, jog about 3.45 m/s, sidesteps 1.8-3.4 m/s
                                 first metre in 29-46 frames, stops travel 22-153 cm over 41-72 frames
  Professionals, widest balls    top speed 5.5-5.9 m/s, accelerate 9.1-9.8 m/s2, brake 8.2-9.0 m/s2
"""


def load(path):
    with open(path) as file:
        rows = [{key: float(value) for key, value in row.items()} for row in csv.DictReader(file)]
    for row in rows:
        row["stick"] = math.hypot(row["forward"], row["right"])
        row["speed"] = math.hypot(row["vx"], row["vy"])
        row.setdefault("gait", -1)
    return rows


def frames(rows, first, last):
    """Sixtieths of a second, whatever rate the trace was recorded at."""
    return round((rows[last]["seconds"] - rows[first]["seconds"]) * HZ)


def travel(rows, first, last):
    return math.dist((rows[first]["x"], rows[first]["y"]), (rows[last]["x"], rows[last]["y"]))


def holds(rows):
    """Split the trace wherever the stick changes."""
    start = 0
    for index in range(1, len(rows) + 1):
        if index == len(rows) or any(abs(rows[index][axis] - rows[start][axis]) > .05 for axis in ("forward", "right")):
            yield start, index - 1
            start = index


def manner(rows, first, last):
    """Name the gait and which way the body faced while it travelled."""
    fastest = max(rows[first:last + 1], key=lambda row: row["speed"])
    heading = math.degrees(math.atan2(fastest["vy"], fastest["vx"]))
    turned = abs((heading - fastest["yaw"] + 180) % 360 - 180)
    facing = "forwards" if turned < 45 else "backwards" if turned > 135 else "sideways"
    gait = GAITS.get(int(max(row["gait"] for row in rows[first:last + 1])))
    return f"{gait} {facing}" if gait else facing


def describe(rows):
    spans = list(holds(rows))
    lines = []
    for first, last in spans:
        here = rows[first]
        entry = here["speed"]
        if here["stick"] > .05 and entry < 20:
            peak = max(row["speed"] for row in rows[first:last + 1])
            metre = next((frames(rows, first, i) for i in range(first, last + 1) if travel(rows, first, i) >= 100), None)
            quick = next((frames(rows, first, i) for i in range(first, last + 1) if rows[i]["speed"] >= .9 * peak), None)
            rate = f"{.9 * peak / 100 / (quick / HZ):.1f}" if quick else "?"
            reached = f"in {metre} frames" if metre is not None else "not reached"
            lines.append(f"  start  {manner(rows, first, last):17} stick {here['stick']:.2f}   peak {peak / 100:.2f} m/s   "
                         f"first metre {reached}   about {rate} m/s2 to 90% speed")
        elif here["stick"] <= .05 and entry > 100:
            rest = next((i for i in range(first, last + 1) if rows[i]["speed"] < 10), last)
            taken = frames(rows, first, rest)
            lines.append(f"  stop   from {entry / 100:.2f} m/s   travels {travel(rows, first, rest):.0f} cm over {taken} frames   "
                         f"about {entry / 100 / max(taken / HZ, 1e-9):.1f} m/s2")
        elif here["stick"] > .05 and entry > 100:
            heading = (here["forward"] / here["stick"], here["right"] / here["stick"])
            along = [row["vx"] * heading[0] + row["vy"] * heading[1] for row in rows[first:last + 1]]
            if along[0] < -100:
                turn = next((i for i, value in enumerate(along) if value >= 0), len(along) - 1)
                back = next((i for i, value in enumerate(along) if value >= .9 * entry), None)
                again = f", back to speed after {frames(rows, first, first + back)}" if back is not None else ""
                lines.append(f"  turn   {manner(rows, first, last):17} from {entry / 100:.2f} m/s   carries {travel(rows, first, first + turn):.0f} cm, "
                             f"reverses after {frames(rows, first, first + turn)} frames{again}")
    return lines


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Usage: envelope.py TRACE.csv")
    print("\n".join(describe(load(sys.argv[1]))) + "\n" + REFERENCES)
