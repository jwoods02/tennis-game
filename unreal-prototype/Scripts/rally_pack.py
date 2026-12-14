"""Pack court recordings for the recorded rally: whole takes, their strokes and where to cut between them.

The game plays these takes untouched. After each stroke it either carries on with the same take or
cuts to another take at a moment where the two poses match, and it feeds the next ball to wherever
that take's next stroke will be. Nothing here follows a path chosen by the game.

Needs NumPy and the source trials cached by court_capture.py --download.
"""
import argparse
import struct

import numpy as np

from continuous_capture import points, rate
from court_capture import cache, norm, root
from stitch import LEAD, SHOE_PITCH, STEP, TAIL, Library

pack = root / "Content/Player/Rally.opt"
TAKES = 8
PALM_TO_CENTER = 68.5-5-16-2*.88
# Shortest and longest time from one stroke to the next, in samples.
QUICKEST, SLOWEST = 340, 640


def racket(pose):
    """Where the string centre sits when the racket continues the line of the right forearm and hand."""
    elbow, wrist, palm = pose[..., 6, :], pose[..., 8, :], pose[..., 20, :]
    along = (wrist-elbow)/np.maximum(norm(wrist-elbow), 1e-6)[..., None]
    along = along+(palm-wrist)/np.maximum(norm(palm-wrist), 1e-6)[..., None]
    return palm+along/np.maximum(norm(along), 1e-6)[..., None]*PALM_TO_CENTER


def choose(paths, count):
    """The cleanest first trial of each player: fewest large jumps between samples."""
    library = Library(paths)
    scored = []
    for t in library.trials:
        ground = [f for f, side in t.hits if side]
        jumps = norm(np.diff(t.pose[ground[0]:ground[-1], 3:15], axis=0)).max(axis=1)
        scored.append((np.percentile(jumps, 99.9), -len(ground), t.name))
    names = [name for _, _, name in sorted(scored)[:count]]
    return [p for p in paths if p.stem in names]


def build(paths):
    library = Library(paths)
    takes = []
    for t in library.trials:
        ground = [f for f, side in t.hits if side]
        a, b = max(t.first, ground[0]-200), min(t.last, ground[-1]+160)
        takes.append((t, a, b, [(f, side) for f, side in t.hits if side and a <= f < b]))
    where = {(k, f): n for k, (t, a, b, strokes) in enumerate(takes) for n, (f, _) in enumerate(strokes)}

    def after(k, frame):
        """The stroke this moment follows, if the take is free to cut here."""
        t, a, b, strokes = takes[k]
        earlier = [f for f, _ in strokes if f+TAIL <= frame]
        later = [f for f, _ in strokes if f > frame]
        if not earlier or (later and later[0]-LEAD < frame):
            return None
        return earlier[-1]

    def before(k, frame):
        """The stroke this moment leads into, if the whole stroke is still to come."""
        t, a, b, strokes = takes[k]
        later = [f for f, _ in strokes if f-LEAD >= frame]
        earlier = [f for f, _ in strokes if f <= frame]
        if not later or (earlier and earlier[-1]+TAIL > frame) or frame < a:
            return None
        return later[0]

    best = {}
    for j in range(len(library.which)):
        kb, fb = library.which[j], library.frame[j]
        to = before(kb, fb)
        if to is None:
            continue
        for i, gap in zip(library.source[j], library.jump[j]/library.alike):
            ka, fa = library.which[i], library.frame[i]+STEP
            start = after(ka, fa)
            if start is None or fa >= takes[ka][2]:
                continue
            time = fa-start+to-fb
            key = (ka, start, kb, to)
            if QUICKEST <= time <= SLOWEST and gap < best.get(key, (1.5,))[0]:
                best[key] = (gap, fa, fb)

    data = bytearray(struct.pack("<4sIII", b"RLY1", rate, points, len(takes)))
    report = {"strokes": 0, "cuts": 0, "same side": 0, "stuck": 0, "gaps": []}
    for k, (t, a, b, strokes) in enumerate(takes):
        pose = np.rint(t.pose[a:b]*10)
        path = np.rint((t.position[a:b]-t.home)*10)
        if not (np.all(np.abs(pose) < 32768) and np.all(np.abs(path) < 32768)):
            raise ValueError(f"{t.name} is out of range")
        data.extend(struct.pack("<IfI", b-a, SHOE_PITCH, len(strokes)))
        data.extend(pose.astype("<i2").tobytes())
        data.extend(path.astype("<i2").tobytes())
        for n, (f, side) in enumerate(strokes):
            edges = []
            if n+1 < len(strokes) and QUICKEST <= strokes[n+1][0]-f <= SLOWEST:
                edges.append((-1, k, 0, n+1))
            for (ka, start, kb, to), (gap, out, into) in best.items():
                if (ka, start) == (k, f) and gap <= 1:
                    edges.append((out-a, kb, into-takes[kb][1], where[kb, to]))
                    report["cuts"] += 1
                    report["gaps"].append(gap)
                    report["same side"] += takes[kb][3][where[kb, to]][1] == side
            report["strokes"] += 1
            report["stuck"] += not edges
            data.extend(struct.pack("<ii3fI", f-a, side, *racket(t.pose[f].astype(float)), len(edges)))
            for edge in edges:
                data.extend(struct.pack("<4i", *edge))
    return bytes(data), [t.name for t, *_ in takes], report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    first = sorted(p for p in cache.glob("P*.trc") if p.stem.endswith("-01") or p.stem == "P02-02")
    data, names, report = build(choose(first, TAKES))
    if args.check:
        if pack.read_bytes() != data:
            raise SystemExit(f"{pack.name} differs")
    else:
        pack.write_bytes(data)
    gaps = report.pop("gaps")
    print(f"{pack.name} · {', '.join(names)} · {len(data):,} bytes")
    print(f"{report['strokes']} strokes · {report['cuts']} cuts to another take, {report['same side']} of them to the same side"
          f" · {report['stuck']} strokes with nowhere to go · cut gap median {np.median(gaps):.2f}")
