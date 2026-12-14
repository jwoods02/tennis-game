"""Estimate how many logged balls the court recordings could play.

A ball is covered when recorded movement carries the body from where the player stood at the
opponent's hit to where they hit, within 25 cm and 0.8 m/s of their starting velocity, ending at a
stroke on the same side. "One cut" joins two recorded passages where their poses match. A covered
ball also follows the path when the recording stays within 25 cm of the player a quarter, half and
three quarters of the way through.

This checks where the body travels. It does not check how a cut looks or where the racket is.
Needs NumPy and the source trials cached by court_capture.py --download.
"""
import argparse
import json
from pathlib import Path
import re

import numpy as np

from court_capture import cache, norm, read, root, smooth

SEAMS = (.45, .7, .95)
RATES = (.9, 1., 1.1)
UNBROKEN = (.85, .9, .95, 1., 1.05, 1.1, 1.15)
NEAREST = 120
PARTS = (.25, .5, .75)


def lowpass(values, radius=10, passes=3):
    for _ in range(passes):
        values = smooth(values, radius)
    return values


class Trial:
    def __init__(self, path):
        raw = read(path)
        leg = norm(raw[:, 11]-raw[:, 13])+norm(raw[:, 13]-raw[:, 15])
        p = raw*(82.77/np.median(leg[1000:4800]))
        pelvis = p[:, 11:13].mean(axis=1)
        self.player = int(path.stem[1:3])
        self.position = lowpass(pelvis[:, :2])
        self.velocity = np.gradient(self.position, axis=0)*200
        hands = [p[:, a:a+5].mean(axis=1)-pelvis for a in (23, 28)]
        speed = np.max([norm(lowpass(np.gradient(h, axis=0)*200, 2, 2)) for h in hands], axis=0)
        speed[:1000] = speed[4760:] = 0
        self.hits = []
        while speed.max() > 650 and len(self.hits) < 12:
            frame = int(speed.argmax())
            self.hits.append(frame)
            speed[max(0, frame-180):frame+180] = 0
        self.hits.sort()
        ankles = p[:, 15:17]-pelvis[:, None]
        stride = lowpass((np.gradient(p[:, 15:17], axis=0)*200).reshape(len(p), -1), 3, 2)
        across = [p[:, b]-p[:, a] for a, b in ((5, 6), (11, 12))]
        across = [(v/np.maximum(norm(v), 1)[:, None])[:, :2]/.35 for v in across]
        self.pose = np.concatenate([ankles.reshape(len(p), -1)/15, stride/120, hands[0]/25, hands[1]/25,
                                    *across, self.velocity/60, pelvis[:, 2:3]/6], axis=1)


class Library:
    def __init__(self, paths):
        trials = [t for t in map(Trial, paths) if len(t.hits) >= 5]
        longest = max(len(t.position) for t in trials)
        self.position = np.zeros((len(trials), longest, 2))
        self.velocity = np.zeros_like(self.position)
        for k, t in enumerate(trials):
            self.position[k, :len(t.position)] = t.position
            self.velocity[k, :len(t.velocity)] = t.velocity
        hits = []
        for k, t in enumerate(trials):
            across = self.position[k, t.hits, 1]
            middle = (across.min()+across.max())/2
            hits += [(k, f, 1 if self.position[k, f, 1] > middle else -1)
                     for f in t.hits if f < len(t.position)-60]
        self.hits = np.array(hits)
        frames = np.array([(k, f) for k, t in enumerate(trials)
                           for f in range(1000, min(4700, len(t.position)-200), 8)])
        poses = np.stack([trials[k].pose[f] for k, f in frames])
        sample = frames[::37]
        alike = np.median([norm(trials[k].pose[f]-trials[k].pose[f+20]) for k, f in sample])
        self.cuts = {}
        for seam in SEAMS:
            back = int(seam*200)
            rows = []
            for k, f, side in self.hits:
                distance = norm(poses-trials[k].pose[f-back])
                near = np.argpartition(distance, NEAREST)[:NEAREST]
                rows += [(k, f, side, *frames[j]) for j in near if distance[j] < alike]
            self.cuts[seam] = np.array(rows)
        self.trials = len(trials)

    def unbroken(self, ball):
        found = []
        for rate in UNBROKEN:
            back = int(ball.seconds*rate*200)
            k, f, side = self.hits[(self.hits[:, 2] == ball.side) & (self.hits[:, 1]-back > 150)].T
            if not len(k):
                continue
            start = self.position[k, f-back]
            path = [self.position[k, f-back+int(back*part)]-start for part in PARTS]
            found.append(self.score(ball, self.position[k, f]-start, self.velocity[k, f-back]*rate, path))
        return np.max(found, axis=0) if found else (False, False)

    def one_cut(self, ball):
        found = []
        for seam, rows in self.cuts.items():
            back = int(seam*200)
            for rate in RATES:
                lead = int((ball.seconds*rate-seam)*200)
                if lead < 10:
                    continue
                k, f, _, j, g = rows[(rows[:, 2] == ball.side) & (rows[:, 4]-lead > 150)].T
                if not len(k):
                    continue
                first = self.position[j, g]-self.position[j, g-lead]
                path = []
                for part in PARTS:
                    step = int((lead+back)*part)
                    path.append(self.position[j, g-lead+step]-self.position[j, g-lead] if step <= lead else
                                first+self.position[k, f-back+step-lead]-self.position[k, f-back])
                found.append(self.score(ball, first+self.position[k, f]-self.position[k, f-back],
                                        self.velocity[j, g-lead]*rate, path))
        return np.max(found, axis=0) if found else (False, False)

    @staticmethod
    def score(ball, travel, entry, path):
        arrives = (norm(travel-ball.travel) < 25) & (norm(entry-ball.entry) < 80)
        if ball.path is None:
            return arrives.any(), False
        strays = np.max([norm(p-q) for p, q in zip(path, ball.path)], axis=0)
        return arrives.any(), (arrives & (strays < 25)).any()


class Ball:
    def __init__(self, group, seconds, travel, entry, side, path=None):
        self.group, self.seconds, self.side = group, seconds, side
        self.travel, self.entry = np.array(travel, float), np.array(entry, float)
        self.path = None if path is None else np.array(path, float).reshape(3, 2)


def check_log(path):
    """Balls reached by the scripted stand-in during `launch.command check`."""
    names = {0: "Club", 1: "Competitive"}
    for row in re.findall(r"LogTemp: Reach (.+)", path.read_text(errors="replace")):
        level, mode, _, seconds, x, y, vx, vy, side, _, _, *path = map(float, row.split())
        movement = ("sharp", "human", "balanced")[int(mode)]
        group = f"{names[int(level)]}, {movement} movement"
        yield Ball(group, seconds, (x, y), (vx, vy), int(side), path)


def playtest(path):
    """Balls the near player hit in a rally log."""
    events = [json.loads(line) for line in path.read_text().splitlines()]
    opponent = None
    samples = [e for e in events if e.get("event") == "sample" and "human" in e]
    for event in events:
        if event.get("event") == "feed":
            opponent = event
        if event.get("event") != "shot" or "humanVelocity" not in event:
            continue
        if event["actor"] != "human":
            opponent = event
            continue
        if opponent:
            travel = np.subtract(event["human"][:2], opponent["human"][:2])
            run = [s for s in samples if s["point"] == event["point"] and opponent["ms"] <= s["ms"] <= event["ms"]]
            trail = None
            if len(run) > 3:
                at = np.array([opponent["ms"]+(event["ms"]-opponent["ms"])*part for part in PARTS])
                trail = np.stack([np.interp(at, [s["ms"] for s in run], [s["human"][axis] for s in run])
                                  - opponent["human"][axis] for axis in (0, 1)], axis=1)
            yield Ball(event.get("movement", "Sharp")+" movement, played", (event["ms"]-opponent["ms"])/1000,
                       travel, opponent["humanVelocity"][:2], 1 if event["wing"] == "forehand" else -1, trail)
        opponent = None


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="*", type=Path, help="Check.log or playtest .jsonl files. Defaults to Saved/Check.log")
    parser.add_argument("--trials", type=Path, default=cache, help="Folder of source .trc trials")
    args = parser.parse_args()
    logs = args.logs or [root / "Saved/Check.log"]
    trials = sorted(args.trials.glob("P*.trc"))
    if not trials:
        raise SystemExit("No source trials. Run court_capture.py --download first.")
    library = Library(trials)
    balls = [b for log in logs for b in (playtest(log) if log.suffix == ".jsonl" else check_log(log))]
    balls = [b for b in balls if .6 < b.seconds < 2.4]
    print(f"{library.trials} trials · {len(library.hits)} strokes · {len(balls)} balls")
    print(f"{'':38}{'balls':>6}{'unbroken':>10}{'one cut':>9}{'and follows the path':>22}")
    for group in sorted({b.group for b in balls}):
        chosen = [b for b in balls if b.group == group]
        whole = 100*np.mean([library.unbroken(b) for b in chosen], axis=0)
        cut = 100*np.mean([library.one_cut(b) for b in chosen], axis=0)
        print(f"{group:38}{len(chosen):6}{whole[0]:9.0f}%{cut[0]:8.0f}%{cut[1]:21.0f}%")
