"""Read a local Unreal session, defaulting to the latest human rally."""
import argparse
import json
from collections import Counter
from pathlib import Path
from statistics import median

folder = Path(__file__).resolve().parents[1] / "Saved" / "Playtests"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("file", nargs="?", type=Path)
parser.add_argument("--point", type=int)
parser.add_argument("--practice", action="store_true", help="show practice attempts only")
args = parser.parse_args()
path = args.file or max(folder.glob("rally-*.jsonl"), default=None)
if not path:
    parser.error("No rally logged yet. Start a point or specify a session file.")
print(path.name)
events = []
feed = None
with path.open() as stream:
    for line in stream:
        if not line.endswith("\n"):
            break
        event = json.loads(line)
        if feed is None and event["event"] == "feed":
            feed = event
        if args.practice != (event.get("mode") == "practice"):
            continue
        if args.point is None or event["point"] == args.point:
            events.append(event)

if feed and "rallySeed" in feed:
    print(f"Build {feed.get('revision', 'unknown')} · seed {feed['rallySeed']}")

for actor in ("human", "cpu"):
    shots = [e for e in events if e["event"] == "shot" and e["actor"] == actor]
    if shots:
        mix = Counter(e["stroke"] for e in shots)
        speed = median(e["horizontalKmh"] for e in shots)
        print(f"{actor}: {len(shots)} shots, median {speed:.0f} km/h, {dict(mix)}")

for e in events:
    kind = e["event"]
    prefix = f"{e['ms']/1000:6.2f}s  {e['actor']:5}"
    if kind == "feed":
        print(f"\nPoint {e['point']} at {e['ms']/1000:.2f}s")
    elif kind == "mark":
        print(f"{prefix}  *** marked after shot {e['hits']} ***")
    elif kind == "end":
        print(f"{prefix}  {e['result']}  {e['score']}")
    elif kind == "shot":
        phase = f"  {e['contactPhase']} ({e['fromApexMs']:+} ms from apex)" if e.get('contactPhase') else ""
        timing = "" if e["intent"] == "held" else f"  {e['timingMs']:+} ms"
        if e["intent"] != "held" and "residualMs" in e:
            timing += f" -> {e['residualMs']:+.0f} ms"
        print(f"{prefix}  {e['wing']} {e['stroke']} {e['horizontalKmh']:.0f} km/h{phase}"
              f"  height {e['contact'][2]:.0f} cm{timing}"
              f"  {e['intent']}  {e['feedback']}")
    elif args.point is not None and kind != "sample":
        print(f"{prefix}  {kind}  setup gap {e['gapCm']:.0f} cm"
              f"  release in {e['releaseInMs']} ms  {e['miss']}")
