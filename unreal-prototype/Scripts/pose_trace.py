"""Read the pose trace that a scripted rally or drill run writes to its log."""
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


def samples(log, name, fields, width):
    rows = {}
    for line in log.splitlines():
        if f" {name} " not in line:
            continue
        values = list(map(float, line.split(f" {name} ")[1].split()))
        require(len(values) == width and all(map(math.isfinite, values)), line)
        row = tuple(int(values[i]) for i in fields)
        require(row not in rows, f"Duplicate {name} at {row}")
        rows[row] = values[max(fields)+1:]
    return rows
