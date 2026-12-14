"""Compare near-player release timing and movement of the rally timing bar."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
from statistics import median


PLAYTESTS = Path(__file__).resolve().parents[1] / "Saved" / "Playtests"
GREEN_MS = 78
BAR_MS = 750
WINDUP_MS = 155
TICK_MS = round(1000 / 240)
EXPIRED_MS = -205
LATE_SWITCH_MS = 300


def playtest(path):
    if path.suffix.lower() != ".log":
        return path
    with path.open(errors="replace") as stream:
        for line in stream:
            match = re.search(r"Playtest: (.+?\.jsonl)", line)
            if match:
                source = Path(match[1].replace("\\", "/"))
                for folder in (path.parent.parent / "Playtests", PLAYTESTS):
                    if (folder / source.name).is_file():
                        return folder / source.name
                return source
    raise ValueError(f"No Playtest entry in {path}")


def read(path):
    with path.open(encoding="utf-8-sig") as stream:
        for line in stream:
            if line.strip():
                try:
                    yield json.loads(line)
                except json.JSONDecodeError:
                    if line.endswith("\n"):
                        raise


def session_mode(events):
    if not events:
        raise ValueError("No events for this point or session")
    if "mode" not in events[0] and any(e["actor"] == "cpu" for e in events):
        automatic = any(e["actor"] == "human" and e["event"] == "decision" for e in events)
        return "automatic (inferred)" if automatic else "unknown"
    if any(e.get("mode") != "rally" for e in events):
        raise ValueError("Expected a rally playtest")
    return "automatic" if events[0]["automated"] else "manual"


def turns(events, actor="human"):
    grouped = defaultdict(list)
    for event in events:
        kind = event["event"]
        if event["actor"] != actor or kind not in {
            "feed", "sample", "bounce", "load", "decision", "release", "shot", "miss", "net", "end"
        }:
            continue
        # The rally increments its hit count before logging a successful strike.
        grouped[event["point"], event["hits"] - (kind == "shot")].append(event)
    return grouped


def targets(events):
    for e in events:
        remaining = e["releaseInMs"]
        if remaining <= EXPIRED_MS:
            break
        if remaining < 4000:
            yield e


def target(e):
    return e["ms"] + e["releaseInMs"]


def span(samples):
    samples = list(samples)
    if len(samples) < 2 or samples[0]["ms"] == samples[-1]["ms"]:
        return None
    times = [target(e) for e in samples]
    return max(times) - min(times)


def switches(samples):
    return [b["releaseInMs"] for a, b in zip(samples, samples[1:]) if a["wing"] != b["wing"]]


def inspect_release(events, outcome, green_ms):
    release = events[-1]
    live = list(targets(events))
    load = next((i for i, e in enumerate(live) if e["event"] in ("load", "decision")), None)
    before = live[:load+1] if load is not None else []
    held = live[load:] if load is not None else []
    expired = ("contactInMs" not in release and release["releaseInMs"] == EXPIRED_MS
               and release["timingMs"] == -EXPIRED_MS)
    offset = release["timingMs"]
    if expired:
        offset = release["ms"] - target(live[-1]) if live else None
    window = green_ms if green_ms is not None else release.get("greenMs", GREEN_MS)
    green = offset is not None and abs(offset) < window
    if green_ms is None and "inGreen" in release:
        green = release["inGreen"]
    return dict(wing=release["wing"], ms=release["ms"], offset=offset, expired=expired,
                green=green, outcome=outcome,
                load_gap=live[load].get("gapCm") if load is not None else None, gap=release.get("gapCm"),
                before=span(before), visible=span(e for e in before if e["releaseInMs"] <= BAR_MS),
                held=span(held), pre_switches=switches(before), held_switches=switches(held))


def outcome(events):
    for e in events:
        if e["event"] == "shot":
            return "rescued" if e.get("rescued") else "hit"
        if e["event"] == "miss":
            return e["miss"] or "unknown miss"
        if e["event"] in ("net", "end"):
            return "fault"
    return "unfinished"


def analyze(events, green_ms=None):
    outcomes = Counter()
    releases = []
    for key, group in turns(events).items():
        result = outcome(group)
        outcomes[result] += 1
        indices = [i for i, e in enumerate(group) if e["event"] == "release"]
        start = 0
        for i in indices:
            attempt = inspect_release(group[start:i+1], result if i == indices[-1] else "retry", green_ms)
            releases.append(dict(point=key[0], hits=key[1], **attempt))
            start = i+1
    return outcomes, releases


def contact_delay(release):
    offset = release["timingMs"]
    if release.get("committed") and offset >= WINDUP_MS:
        return TICK_MS
    return WINDUP_MS - offset


def locked(e, offset):
    if not e.get("barLocked") or e.get("barMs") != offset:
        return False
    window = e.get("greenMs", GREEN_MS)
    if "inGreen" in e and abs(offset) != window and e["inGreen"] != (abs(offset) < window):
        return False
    if e["event"] == "release":
        return abs(e["contactInMs"] - contact_delay(e)) <= 1
    return e["event"] != "shot" or e.get("contactInMs") == 0


def check_targets(events):
    errors = defaultdict(list)
    locks = []
    for actor in ("human", "cpu"):
        for group in turns(events, actor).values():
            release = None
            for e in group:
                if e["event"] in ("load", "decision"):
                    release = None
                if e["event"] == "release":
                    release = e
                    if "contactInMs" in e:
                        locks.append(True)
                if release is None:
                    continue
                offset = release["timingMs"]
                if "contactInMs" in release and ("barMs" in e or e["event"] in ("release", "shot")):
                    locks[-1] &= locked(e, offset)
                if e["event"] == "shot":
                    predicted = release["ms"] + contact_delay(release)
                    errors[actor, release["wing"]].append(e["ms"] - predicted)
                    break
    return errors, locks


def target_report(errors, locks):
    labels = []
    for actor, name in (("human", "near"), ("cpu", "CPU")):
        for wing, side in (("forehand", "FH"), ("backhand", "BH")):
            samples = errors.get((actor, wing))
            if samples:
                labels.append(f"{name} {side} {median(samples):+g}/{max(map(abs, samples))} ({len(samples)})")
    if labels:
        print("  Hit vs target, median/max abs ms (n)   " + "   ".join(labels))
    if locks:
        print(f"  Release mark and contact clock checks   {sum(locks)}/{len(locks)} passed")


def release_summary(releases, wing=None):
    group = [r for r in releases if wing is None or r["wing"] == wing]
    observed = [r["offset"] for r in group if r["offset"] is not None]
    if not observed:
        return f"{len(group)} (–)"
    return f"{len(group)} ({median(observed):+g} ms, {sum(r['green'] for r in group)} green)"


def drift(releases, phase):
    values = [r[phase] for r in releases if r[phase] is not None]
    return f"{median(values):g}/{max(values):g} ({len(values)})" if values else "–"


def rate(contacts, total):
    return f"{contacts}/{total}" if total else "–"


def gaps(releases, results):
    paired = [r for r in releases if r["outcome"] in results and None not in (r["load_gap"], r["gap"])]
    if not paired:
        return "–"
    return f"{median(r['load_gap'] for r in paired):.1f}/{median(r['gap'] for r in paired):.1f} ({len(paired)})"


def summary(outcomes, releases, green_ms):
    hits = {"hit", "rescued"}
    spacing = {"Move forward", "Move back", "Move right", "Move left", "Too high", "Too low",
               "Out of reach", "Wrong depth"}
    completed = [r for r in releases if r["outcome"] not in {"fault", "unfinished", "retry"}]
    green = [r for r in completed if r["green"]]
    outside = [r for r in completed if not r["green"] and r["offset"] is not None]
    excluded = outcomes["unfinished"] + outcomes["fault"]
    count = sum(outcomes.values()) - excluded
    contacts = outcomes["hit"] + outcomes["rescued"]
    early, late = outcomes["Early release"], outcomes["Late release"]
    missed_spacing = sum(outcomes[k] for k in spacing)
    unreleased = outcomes["Release to swing"]
    other = count - contacts - early - late - missed_spacing - outcomes["No swing"] - unreleased
    pre = [t for r in releases for t in r["pre_switches"]]
    held = [t for r in releases for t in r["held_switches"]]
    print(f"  Releases (median, + late)   all {release_summary(releases)}"
          f"   FH {release_summary(releases, 'forehand')}   BH {release_summary(releases, 'backhand')}")
    band = "recorded green" if green_ms is None else f"green |error| < {green_ms} ms"
    print(f"  Contacts   {rate(contacts, count)} ({outcomes['rescued']} rescued)"
          f"   {band}  {rate(sum(r['outcome'] in hits for r in green), len(green))}"
          f" ({sum(r['outcome'] == 'rescued' for r in green)} rescued)"
          f"   outside  {rate(sum(r['outcome'] in hits for r in outside), len(outside))}")
    print(f"  Misses     {missed_spacing} spacing ({sum(r['outcome'] in spacing for r in green)} in green)"
          f"   {early+late} timing ({early} early, {late} late)   {unreleased} held too long"
          f"   {outcomes['No swing']} no swing   {other} other")
    if any(r["load_gap"] is not None for r in completed):
        print(f"  Setup gap, median cm at load/release (n)   hit {gaps(completed, hits)}"
              f"   spacing miss {gaps(completed, spacing)}   timing miss {gaps(completed, ('Early release', 'Late release'))}")
    print(f"  Target span, median/max ms (n)   through load {drift(releases, 'before')}"
          f"   bar active to load {drift(releases, 'visible')}   held {drift(releases, 'held')}")
    print(f"  Wing changes   {len(pre)} through load   {len(held)} held"
          f"   {sum(t <= LATE_SWITCH_MS for t in pre+held)} within {LATE_SWITCH_MS} ms of target or later")
    expired = [r for r in releases if r["expired"]]
    if expired:
        estimates = sum(r["offset"] is not None for r in expired)
        print(f"  Expired clocks   {len(expired)} releases, {estimates} offsets estimated from last live target")
    if excluded:
        print(f"  Excluded returns   {outcomes['unfinished']} unfinished   {outcomes['fault']} incoming net/out")


def details(releases):
    print("  pt/hits      time    wing   error    pre/bar/held ms   result")
    for r in releases:
        offset = f"{r['offset']:+}" if r["offset"] is not None else "?"
        if r["expired"]:
            offset = "~" + offset
        spans = " / ".join(f"{r[k]:>3}" if r[k] is not None else "  –" for k in ("before", "visible", "held"))
        changes = r["pre_switches"] + r["held_switches"]
        switch = f"   switch with {changes} ms left" if changes else ""
        print(f"  {r['point']:>3}/{r['hits']:<3}   {r['ms']/1000:7.3f}s   {r['wing'][0].upper()}H"
              f"    {offset:>5}   {spans}   {r['outcome']}{switch}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="*", type=Path, help="JSONL sessions or Unreal match logs (latest manual by default)")
    parser.add_argument("--point", type=int, help="only this point number")
    parser.add_argument("--through-ms", type=int, help="stop at this simulation time, inclusive")
    parser.add_argument("--details", action="store_true", help="show each release and target spans")
    parser.add_argument("--green-ms", type=int, help="override the recorded green half-width in ms")
    args = parser.parse_args()
    files = args.files or sorted(PLAYTESTS.glob("rally-*.jsonl"))[-1:]
    if not files:
        parser.error("No manual rally playtest found")
    if args.green_ms is not None and args.green_ms <= 0:
        parser.error("--green-ms must be positive")
    for file in files:
        try:
            path = playtest(file)
            events = [e for e in read(path) if e.get("mode") != "practice"
                      and (args.point is None or e["point"] == args.point)
                      and (args.through_ms is None or e["ms"] <= args.through_ms)]
            mode = session_mode(events)
            outcomes, releases = analyze(events, args.green_ms)
            errors, locks = check_targets(events)
        except (OSError, KeyError, ValueError) as error:
            parser.error(f"{file} — {error}")
        label = f"{file.parent.name} · " if file != path else ""
        print(f"{label}{path.name} · {mode} · near player · through {events[-1]['ms']/1000:.3f} s")
        summary(outcomes, releases, args.green_ms)
        target_report(errors, locks)
        if args.details:
            details(releases)


if __name__ == "__main__":
    main()
