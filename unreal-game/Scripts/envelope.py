"""Measure starts, stops and reversals in a movement trace and set them beside human references."""
import csv
import math
import sys

HZ = 60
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
    return rows


def travel(rows, first, last):
    return math.dist((rows[first]["x"], rows[first]["y"]), (rows[last]["x"], rows[last]["y"]))


def holds(rows):
    """Split the trace wherever the stick changes."""
    start = 0
    for index in range(1, len(rows) + 1):
        if index == len(rows) or any(abs(rows[index][axis] - rows[start][axis]) > .05 for axis in ("forward", "right")):
            yield start, index - 1
            start = index


def describe(rows):
    spans = list(holds(rows))
    lines = []
    for number, (first, last) in enumerate(spans):
        here = rows[first]
        before = rows[spans[number - 1][0]] if number else None
        entry = here["speed"]
        if here["stick"] > .05 and entry < 20:
            peak = max(row["speed"] for row in rows[first:last + 1])
            metre = next((i - first for i in range(first, last + 1) if travel(rows, first, i) >= 100), None)
            quick = next((i - first for i in range(first, last + 1) if rows[i]["speed"] >= .9 * peak), None)
            rate = .9 * peak / 100 / (quick / HZ) if quick else float("nan")
            first = f"in {metre} frames" if metre is not None else "not reached"
            lines.append(f"  start  stick {here['stick']:.2f}   peak {peak / 100:.2f} m/s   "
                         f"first metre {first}   about {rate:.1f} m/s2 to 90% speed")
        elif here["stick"] <= .05 and entry > 100:
            rest = next((i for i in range(first, last + 1) if rows[i]["speed"] < 10), last)
            frames = rest - first
            lines.append(f"  stop   from {entry / 100:.2f} m/s   travels {travel(rows, first, rest):.0f} cm over {frames} frames   "
                         f"about {entry / 100 / max(frames / HZ, 1e-9):.1f} m/s2")
        elif before and here["stick"] > .05 and entry > 100:
            heading = (here["forward"] / here["stick"], here["right"] / here["stick"])
            along = [row["vx"] * heading[0] + row["vy"] * heading[1] for row in rows[first:last + 1]]
            if along[0] < -100:
                turn = next((i for i, value in enumerate(along) if value >= 0), len(along) - 1)
                lines.append(f"  turn   from {entry / 100:.2f} m/s   carries {travel(rows, first, first + turn):.0f} cm, "
                             f"reverses after {turn} frames   about {entry / 100 / max(turn / HZ, 1e-9):.1f} m/s2")
    return lines


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Usage: envelope.py TRACE.csv")
    print("\n".join(describe(load(sys.argv[1]))) + "\n" + REFERENCES)
