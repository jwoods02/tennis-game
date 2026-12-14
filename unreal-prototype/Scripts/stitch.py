"""Play a logged rally with court recordings, cut together offline.

Reads the near player's path, hits and the ball from a `recorded check` log. Searches every cached trial
for the sequence of recorded passages that best follows that path and swings at each logged hit,
then writes it as a take for `launch.command capture film`. With --reel it also writes a blind reel
of stitched and untouched clips and its key.

Cuts are cross-faded, and the body is shifted while moving to reach each logged hit. The racket
follows the optical strokes and the arms return to a ready position between swings. Needs NumPy
and the source trials cached by court_capture.py.
"""
import argparse
from concurrent.futures import ProcessPoolExecutor
import json
from pathlib import Path
import random
import re
import struct

import numpy as np

from continuous_capture import points, rate
from court_capture import cache, norm, read, smooth
import racket

STEP = 5
TICK = STEP/rate
NEIGHBOURS = 12
BLEND = 40
ANKLE = 13.4657
SHOE_PITCH = -9.
BASELINE = -1250.
SWAP = [0, 2, 1, 4, 3, 6, 5, 8, 7, 10, 9, 12, 11, 14, 13, 16, 15, 20, 21, 22, 17, 18, 19,
        28, 29, 30, 31, 32, 23, 24, 25, 26, 27]
# Costs. A cut between identical poses costs CUT. PACE is the speed error that costs 1 for each 0.1 s.
CUT, POSE, PACE, REACH, PHANTOM, OFFBEAT, HEIGHT = 10., 3., 60., 20., 200., 3., 12.
# A stroke is kept whole from 0.8 s before its hit to 0.4 s after.
LEAD, TAIL = 160, 80


def lowpass(values, radius=10, passes=3):
    for _ in range(passes):
        values = smooth(values, radius)
    return values


def hand_speeds(raw):
    pelvis = raw[:, 11:13].mean(axis=1)
    return [norm(lowpass(np.gradient(raw[:, a:a+5].mean(axis=1)-pelvis, axis=0)*rate, 2, 2)) for a in (23, 28)]


def strokes(speeds):
    fastest = np.maximum(*speeds)
    fastest[:1000] = fastest[4760:] = 0
    hits = []
    while fastest.max() > 650 and len(hits) < 12:
        frame = int(fastest.argmax())
        hits.append(frame)
        fastest[max(0, frame-180):frame+180] = 0
    return sorted(hits)


def hand_bias(path):
    """How much faster the right hand is than the left at each stroke, by side of the court.

    One hand leads a forehand. Both move together on a two-handed backhand.
    """
    raw = read(path)
    left, right = hand_speeds(raw)
    hits = strokes([left.copy(), right.copy()])
    across = raw[hits, 11:13, 1].mean(axis=1)
    middle = (across.min()+across.max())/2 if hits else 0
    bias = [np.log(right[f-10:f+10].max()/left[f-10:f+10].max()) for f in hits]
    return [b for b, y in zip(bias, across) if y > middle], [b for b, y in zip(bias, across) if y <= middle]


class Trial:
    def __init__(self, path, left):
        raw = read(path)
        if left:
            raw = raw[:, SWAP]*[1, -1, 1]
        self.name = path.stem
        self.player = int(path.stem[1:3])
        seen = np.flatnonzero(np.abs(raw[:, 11]).sum(axis=1) > 0)
        self.first, self.last = seen[0]+60, seen[-1]-60
        hips, knees, ankles = raw[:, 11:13], raw[:, 13:15], raw[:, 15:17]
        scale = 82.769/np.median((norm(hips-knees)+norm(knees-ankles))[1000:4800])
        floor = np.percentile(ankles[1000:4800, :, 2], 8)
        speeds = hand_speeds(raw)
        raw = raw*scale
        raw[:, :, 2] += ANKLE-floor*scale
        toes, heels = raw[:, [17, 20]], raw[:, [19, 22]]
        shoe = toes-heels
        flat = norm(shoe[:, :, :2])
        pitch = np.arctan2(shoe[:, :, 2], flat)
        neutral = np.median(pitch[raw[:, 15:17, 2] < ANKLE+1.5])
        tilt = pitch-neutral+np.radians(SHOE_PITCH)
        length = norm(shoe)
        toes = heels+np.concatenate((shoe[:, :, :2]/np.maximum(flat, 1e-6)[..., None]*(length*np.cos(tilt))[..., None],
                                     (length*np.sin(tilt))[..., None]), axis=2)
        palms = raw[:, 23:33].reshape(len(raw), 2, 5, 3).mean(axis=2)
        joints = np.concatenate((raw[:, :1], raw[:, 3:17], toes, heels, palms), axis=1)
        pelvis = joints[:, 9:11].mean(axis=1)
        self.position = lowpass(pelvis[:, :2])
        self.velocity = np.gradient(self.position, axis=0)*rate
        self.pose = joints.astype("f4")
        self.pose[:, :, :2] -= self.position[:, None]

        hits = strokes([v.copy() for v in speeds])
        hand = np.where(speeds[1] > speeds[0], 20, 19)
        overhead = [self.pose[f, hand[f], 2] > self.pose[f, 0, 2] for f in hits]
        ground = [f for f, high in zip(hits, overhead) if not high]
        across = self.position[ground, 1] if ground else np.zeros(1)
        middle = (across.min()+across.max())/2
        # Side is +1 for a ball on the player's right, 0 for a serve or overhead.
        self.hits = [(f, 0 if high else 1 if self.position[f, 1] > middle else -1) for f, high in zip(hits, overhead)]
        self.usable = len(ground) >= 5
        self.home = (across.min()+across.max())/2*np.array([0, 1])+[np.median(self.position[ground, 0]) if ground else 0, 0]
        if self.usable:
            self.first = max(self.first, ground[0]-160)
            axes = racket.track(self.pose, self.hits)
            strings = racket.hand(self.pose)+axes[:, 0]*racket.PALM_TO_CENTER
            self.contact = {f: strings[racket.crossing(axes, strings, f, side)] for f, side in self.hits if side}

        stride = lowpass((np.gradient(joints[:, 13:15], axis=0)*rate).reshape(len(raw), -1), 3, 2)
        lines = [joints[:, b]-joints[:, a] for a, b in ((3, 4), (9, 10))]
        lines = [(v/np.maximum(norm(v), 1)[:, None])[:, :2]/.35 for v in lines]
        self.feature = np.concatenate([self.pose[:, 13:15].reshape(len(raw), -1)/15, stride/120,
                                       self.pose[:, 19]/25, self.pose[:, 20]/25, *lines,
                                       self.velocity/60, pelvis[:, 2:3]/6], axis=1).astype("f4")

    def world(self, a, b):
        joints = self.pose[a:b].astype(float)
        joints[:, :, :2] += self.position[a:b, None]
        return joints


def load(path, left):
    return Trial(path, left)


class Library:
    def __init__(self, paths):
        with ProcessPoolExecutor() as pool:
            biases = list(pool.map(hand_bias, paths))
            players = sorted({int(p.stem[1:3]) for p in paths})
            self.left = []
            for n in players:
                mine = [b for p, b in zip(paths, biases) if int(p.stem[1:3]) == n]
                right, left = (np.median(sum((b[side] for b in mine), [])) for side in (0, 1))
                if -left > right:
                    self.left.append(n)
            trials = list(pool.map(load, paths, [int(p.stem[1:3]) in self.left for p in paths]))
        self.trials = [t for t in trials if t.usable]
        which, frame, hit, zone, wing, reach, contact = [], [], [], [], [], [], []
        for k, t in enumerate(self.trials):
            frames = np.arange(t.first, t.last-STEP, STEP)
            which.append(np.full(len(frames), k))
            frame.append(frames)
            side = np.full(len(frames), 9)
            offset = np.full(len(frames), np.nan)
            stroke = np.zeros(len(frames), int)
            travel = np.zeros((len(frames), 2))
            strings = np.zeros((len(frames), 3))
            for f, s in t.hits:
                near = np.abs(frames-f)
                nearest = near.argmin()
                if near[nearest] <= STEP//2:
                    side[nearest] = s
                    if s:
                        strings[nearest] = t.contact[f]
                close = (frames-f >= -LEAD) & (frames-f <= TAIL)
                offset[close] = (frames-f)[close]
                stroke[close] = s
                travel[close] = t.position[frames[close]]-t.position[f]
            hit.append(side)
            zone.append(offset)
            wing.append(stroke)
            reach.append(travel)
            contact.append(strings)
        self.which, self.frame, self.hit, self.zone, self.wing, self.reach = map(
            np.concatenate, (which, frame, hit, zone, wing, reach))
        self.feature = np.concatenate([t.feature[f] for t, f in zip(self.trials, frame)])
        self.velocity = np.concatenate([t.velocity[f] for t, f in zip(self.trials, frame)])
        self.contact = np.concatenate(contact)
        count = len(self.which)
        self.before = np.arange(count)-1
        self.before[np.r_[True, np.diff(self.which) != 0]] = -1
        sample = np.arange(0, count-4, 37)
        sample = sample[self.which[sample] == self.which[sample+4]]
        self.alike = float(np.median(norm(self.feature[sample]-self.feature[sample+4])))
        self.link()

    def link(self):
        """For each node, the recorded moments whose next pose is closest to it."""
        count = len(self.which)
        squares = (self.feature**2).sum(axis=1)
        self.source = np.zeros((count, NEIGHBOURS), int)
        self.jump = np.zeros((count, NEIGHBOURS), "f4")
        usable = self.before >= 0
        for a in range(0, count, 1000):
            b = min(count, a+1000)
            gap = squares[a:b, None]+squares[None]-2*self.feature[a:b] @ self.feature.T
            same = (self.which[a:b, None] == self.which[None]) & (np.abs(self.frame[a:b, None]-self.frame[None]) < 100)
            gap[same | ~usable[None]] = np.inf
            near = np.argpartition(gap, NEIGHBOURS, axis=1)[:, :NEIGHBOURS]
            self.source[a:b] = self.before[near]
            self.jump[a:b] = np.sqrt(np.maximum(np.take_along_axis(gap, near, axis=1), 0))

    def follow(self, rally, without=None):
        """The cheapest path through the recordings, as one node for each 25 ms of the rally."""
        steps = len(rally.pace)
        count = len(self.which)
        barred = 1e9*np.array([t.player == without for t in self.trials])[self.which]
        cost = np.zeros(count)
        choice = np.zeros((steps, count), "i1")
        price = CUT+POSE*(self.jump/self.alike)**2
        swing = ~np.isnan(self.zone)
        for s in range(steps):
            if s:
                stay = np.where(self.before >= 0, cost[self.before], np.inf)
                cut = cost[self.source]+price+(50 if rally.busy[s] else 0)
                best = cut.argmin(axis=1)
                jumped = np.take_along_axis(cut, best[:, None], axis=1)[:, 0]
                choice[s] = np.where(jumped < stay, best+1, 0)
                cost = np.minimum(stay, jumped)
            cost = cost+barred+(norm(self.velocity-rally.pace[s])/PACE)**2*(TICK/.1)
            beat = rally.beat[s]
            if np.isnan(beat):
                cost = cost+OFFBEAT*swing
            else:
                together = swing & (np.abs(self.zone-beat) <= 10) & (self.wing == rally.wing[s])
                short = norm(self.reach-rally.reach[s])/REACH
                cost = cost+np.where(together, short**2*(TICK/.1), OFFBEAT)
            side = rally.hit.get(s)
            if side is None:
                cost = cost+PHANTOM*(self.hit != 9)
            else:
                cost = cost+1e6*(self.hit != side)
                if rally.contact is not None:
                    target = rally.contact[s].copy()
                    target[:2] -= rally.place[s*STEP]
                    cost += np.sum(((self.contact-target)/[REACH, REACH, HEIGHT])**2, axis=1)
        node = int(cost.argmin())
        path = [node]
        for s in range(steps-1, 0, -1):
            pick = choice[s, node]
            node = self.before[node] if pick == 0 else self.source[node, pick-1]
            path.append(int(node))
        return np.array(path[::-1])


class Target:
    """A path to follow: where the body is, how fast it moves and when it hits on which side."""

    def mark(self):
        self.beat = np.full(self.steps, np.nan)
        self.wing = np.zeros(self.steps, int)
        self.reach = np.zeros((self.steps, 2))
        for mark, side in self.hit.items():
            a, b = max(0, mark-LEAD//STEP), min(self.steps, mark+TAIL//STEP+1)
            self.beat[a:b] = (np.arange(a, b)-mark)*float(STEP)
            self.wing[a:b] = side
            self.reach[a:b] = self.place[a*STEP:b*STEP:STEP]-self.place[mark*STEP]
        self.busy = (self.beat >= 20-LEAD) & (self.beat <= TAIL-20)


class Recorded(Target):
    """The rally part of one trial, as a path for the other players' recordings to follow."""

    def __init__(self, trial):
        rallying = [f for f, side in trial.hits if side]
        a, b = max(trial.first, rallying[0]-200), min(trial.last, rallying[-1]+160)
        self.steps = (b-a)//STEP
        self.place = trial.position[a:a+self.steps*STEP]-trial.home+[BASELINE, 0]
        self.pace = trial.velocity[a:a+self.steps*STEP:STEP]
        self.hit = {int(round((f-a)/STEP)): side for f, side in trial.hits if side and f < b-STEP}
        self.contact = None
        self.mark()


class Rally(Target):
    def __init__(self, log):
        rows = np.array([[float(v) for v in row.split()]
                         for row in re.findall(r"LogTemp: Track (.+)", log.read_text(errors="replace"))])
        if not len(rows):
            raise SystemExit(f"No Track lines in {log}. Run `launch.command recorded check` first.")
        time = rows[:, 0]-rows[0, 0]
        self.steps = int(time[-1]/TICK)
        fine = np.arange(self.steps*STEP)/rate
        self.place = np.stack([np.interp(fine, time, rows[:, c]) for c in (1, 2)], axis=1)
        pace = np.stack([np.interp(fine, time, rows[:, c]) for c in (3, 4)], axis=1)
        self.pace = lowpass(pace)[::STEP]
        self.ball = np.stack([np.interp(fine, time, rows[:, c]) for c in (5, 6, 7)], axis=1)
        self.ball[np.interp(fine, time, rows[:, 11]) < 1, 2] = -100
        struck = np.flatnonzero((np.diff(rows[:, 8]) > 0) & (rows[:-1, 9] == 0))+1
        self.hit, self.contact, self.contact_frame = {}, {}, {}
        for i in struck:
            step = round(float(time[i])/TICK)
            if step < self.steps:
                self.hit[step] = int(rows[i-1, 10])
                self.contact[step] = rows[i, 5:8]
                self.contact_frame[step] = time[i]*rate
        self.mark()


def ease(x):
    return x*x*x*(x*(6*x-15)+10)


def planted_drift(joints):
    """How far a toe travels across each stretch of at least 0.12 s where its shoe is down."""
    drifts = []
    for leg in (0, 1):
        ankle, toe = joints[:, 13+leg], joints[:, 15+leg]
        speed = norm(smooth(np.gradient(ankle[:, :2], axis=0)*rate, 4))
        down = (speed < 132) & (ankle[:, 2] < ANKLE+5.8)
        edges = np.diff(np.r_[False, down, False].astype(int))
        for a, b in zip(np.flatnonzero(edges > 0), np.flatnonzero(edges < 0)):
            if b-a >= 24:
                drifts.append(norm(toe[b-6, :2]-toe[a+5, :2]))
    return np.array(drifts)


def align_swings(pose, rally, peaks):
    """Match each shaft crossing to the logged hit between the search's 25 ms ticks."""
    axes = racket.track(pose, peaks)
    hand = racket.hand(pose)
    strings = hand+axes[:, 0]*racket.PALM_TO_CENTER
    logged, recorded = [0], [0]
    for step, (peak, side) in zip(sorted(rally.hit), peaks):
        index = racket.crossing(axes, strings, peak, side)
        time = rally.contact_frame[step]
        ball = rally.contact[step]
        before, after = racket.sample(rally.ball, np.array([time-STEP, time+STEP]))
        normal = racket.unit(((after-ball)-(ball-before))*[1, 1, 0])
        if not normal.any():
            normal = np.array([1., 0, 0])
        racket.fit(axes, index, side, ball[2]-hand[index, 2], normal)
        logged.append(time)
        recorded.append(index)
    end = len(pose)-1
    cursor = np.interp(np.arange(len(pose)), logged+[end], recorded+[end])
    return cursor, racket.orthogonal(racket.sample(axes, cursor))


def assemble(library, rally, path):
    """Returns world joints for every 200 Hz sample, and one report row for each ball."""
    which = np.repeat(library.which[path], STEP)
    frame = (library.frame[path][:, None]+np.arange(STEP)).ravel()
    total = len(which)
    pose = np.zeros((total, points, 3), "f4")
    pace = np.zeros((total, 2))
    for k, t in enumerate(library.trials):
        mine = which == k
        pose[mine] = t.pose[frame[mine]]
        pace[mine] = t.velocity[frame[mine]]
    cuts = [s*STEP for s in range(1, len(path)) if library.before[path[s]] != path[s-1]]
    gaps = []
    # When cuts overlap, fade the outgoing take into the entire remaining blend.
    for cut in reversed(cuts):
        old = library.trials[which[cut-1]]
        new = library.trials[which[cut]]
        gaps.append(float(norm(old.feature[frame[cut-1]+1]-new.feature[frame[cut]])/library.alike))
        length = min(BLEND, total-cut, old.last-frame[cut-1]-1)
        for i in range(length):
            source = frame[cut-1]+1+i
            keep = 1-ease((i+1)/(length+1))
            pose[cut+i] += keep*(old.pose[source]-pose[cut+i])
            pace[cut+i] += keep*(old.velocity[source]-pace[cut+i])
    gaps.reverse()
    hits = sorted(rally.hit)
    marks = [s*STEP for s in hits]
    grip = None
    if rally.contact is not None and hits:
        peaks = [(s*STEP-int(library.zone[path[s]]), rally.hit[s]) for s in hits]
        cursor, grip = align_swings(pose, rally, peaks)
        pose, pace = racket.sample(pose, cursor), racket.sample(pace, cursor)
        cuts = np.rint(np.interp(cuts, cursor, np.arange(total))).astype(int).tolist()
        times = np.array([rally.contact_frame[s] for s in hits])
        marks = np.rint(times).astype(int).tolist()
        racket.recover(pose, grip, times)
        strings = racket.string_centres(pose, grip, times)
    place = rally.place[0]+np.cumsum(pace, axis=0)/rate

    shift = np.zeros((total, 2))
    moving = np.maximum(norm(pace)-40, 0)+1
    rows = []
    for i, (s, a, b) in enumerate(zip(hits, [0]+marks, marks)):
        goal = rally.place[b] if grip is None else rally.contact[s][:2]-strings[i, :2]
        need = goal-place[b]-shift[a]
        share = np.cumsum(moving[a:b])/moving[a:b].sum()
        shift[a+1:b+1] = shift[a]+need*share[:, None]
        shift[b:] = shift[a]+need
        stray = norm(place[a:b]+shift[a:b]-rally.place[a:b]).max()
        between = [g for c, g in zip(cuts, gaps) if a < c <= b]
        time = b/rate if grip is None else rally.contact_frame[s]/rate
        rows.append({"hit": round(float(time), 3), "side": rally.hit[s], "moved": float(norm(need)),
                     "stray": float(stray), "cuts": len(between), "gap": max(between, default=0.)})
    joints = pose.astype(float)
    joints[:, :, :2] += (place+shift)[:, None]
    if grip is not None:
        drawn = racket.string_centres(joints, grip, times)
        for row, miss in zip(rows, norm(drawn-racket.sample(rally.ball, times))):
            row["strings"] = float(miss)
    return joints, rows, np.array(cuts), np.array(gaps), which, frame, grip


def pack(takes, ball=None, grip=None):
    """CTN1 holds joints. CTN2 adds the ball. CTN3 adds the ball and the racket's shaft and face directions."""
    if grip is not None and ball is None:
        raise ValueError("A racket track requires a ball track")
    magic = b"CTN1" if ball is None else b"CTN2" if grip is None else b"CTN3"
    data = bytearray(struct.pack("<4sIII", magic, rate, points, len(takes)))
    for joints in takes:
        xyz = np.rint((joints-[BASELINE, 0, 0])*10)
        if not np.all(np.abs(xyz) < 32768):
            raise ValueError("A joint is out of range")
        data.extend(struct.pack("<IIIf", 0, 0, len(xyz), SHOE_PITCH))
        data.extend(xyz.astype("<i2").tobytes())
        if ball is not None:
            if ball.shape != (len(xyz), 3):
                raise ValueError("Expected one ball position per frame")
            data.extend(np.rint(np.clip((ball-[BASELINE, 0, 0])*10, -32767, 32767)).astype("<i2").tobytes())
        if grip is not None:
            if grip.shape != (len(xyz), 2, 3) or not np.allclose(norm(grip), 1):
                raise ValueError("Expected two unit racket directions per frame")
            data.extend(np.rint(grip*30000).astype("<i2").tobytes())
    return bytes(data)


def reel(library, seed, count=5, length=4*rate):
    """Stitched and untouched clips in a shuffled order, the key and a report on the stitching.

    Each stitched clip follows one player's recorded rally using only the other players, so the
    movement asked for is movement the recordings contain.
    """
    chance = random.Random(seed)
    first = [t for t in library.trials if t.name.endswith("-01")]
    held = [chance.choice([t for t in first if t.player == n]) for n in chance.sample(sorted({t.player for t in first}), count)]
    clips, used, rows, gaps = [], set(), [], []
    for t in held:
        target = Recorded(t)
        joints, balls, cuts, gap, which, _, _ = assemble(library, target, library.follow(target, without=t.player))
        used |= set(which)
        rows += balls
        gaps += list(gap)
        starts = [a for a in range(0, len(joints)-length, rate//2) if np.any((cuts > a+rate//2) & (cuts < a+length-rate//2))]
        a = chance.choice(starts)
        clips.append((joints[a:a+length], {"kind": "stitched", "follows": t.name,
                                           "cuts": [round((c-a)/rate, 2) for c in cuts if a < c < a+length]}))
    spare = [t for k, t in enumerate(library.trials) if k not in used and t not in held and t.last-t.first > 3000]
    for t in chance.sample(spare, count):
        rallying = [f for f, side in t.hits if side]
        a = chance.randrange(rallying[1], rallying[-2]-length)
        clip = t.world(a, a+length)
        clip[:, :, :2] += [BASELINE, 0]-t.home
        clips.append((clip, {"kind": "untouched", "cuts": [], "source": t.name}))
    chance.shuffle(clips)
    key = [{"clip": f"clip{n:02}.mp4", **entry} for n, (_, entry) in enumerate(clips, 1)]
    return pack([clip for clip, _ in clips]), key, summarise(rows, np.array(gaps))


def summarise(rows, gaps):
    fits = [r["moved"] <= 15 and r["stray"] <= 25 and r["gap"] <= 1 for r in rows]
    return {
        "balls": len(rows), "fit": int(sum(fits)), "cuts a ball": round(sum(r["cuts"] for r in rows)/len(rows), 1),
        "moved cm median, max": [round(float(np.median([r["moved"] for r in rows])), 1), round(max(r["moved"] for r in rows), 1)],
        "off path cm median, max": [round(float(np.median([r["stray"] for r in rows])), 1), round(max(r["stray"] for r in rows), 1)],
        "cut gap median, max (1 = 100 ms of recorded change)": [round(float(np.median(gaps)), 2), round(float(gaps.max()), 2)] if len(gaps) else [0, 0],
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="Saved/Recorded/run.log with Track lines")
    parser.add_argument("folder", type=Path, help="Where to write replay.opt and report.json")
    parser.add_argument("--trials", type=Path, default=cache)
    parser.add_argument("--reel", action="store_true", help="Also write reel.opt and key.json")
    parser.add_argument("--seed", type=int, default=20261214)
    args = parser.parse_args()
    rally = Rally(args.log)
    library = Library(sorted(args.trials.glob("P*.trc")))
    print(f"{len(library.trials)} trials · {len(library.which):,} moments · left-handed players mirrored: {library.left}")
    path = library.follow(rally)
    joints, rows, cuts, gaps, which, frame, grip = assemble(library, rally, path)
    args.folder.mkdir(parents=True, exist_ok=True)
    (args.folder / "replay.opt").write_bytes(pack([joints], rally.ball, grip))

    print(f"{'hit s':>6}{'side':>5}{'cuts':>5}{'worst cut':>10}{'moved cm':>9}{'strings to ball cm':>19}")
    for r in rows:
        print(f"{r['hit']:6.2f}{r['side']:5}{r['cuts']:5}{r['gap']:10.2f}{r['moved']:9.1f}{r['strings']:19.1f}")
    drift = planted_drift(joints)
    source = np.concatenate([planted_drift(t.world(t.first, 4700)) for t in library.trials[::9]])
    summary = summarise(rows, gaps) | {
        "trials used": len(set(which)), "players used": len({library.trials[k].player for k in set(which)}),
        "planted toe drift cm, median": {"stitched": round(float(np.median(drift)), 1), "recordings": round(float(np.median(source)), 1)},
        "planted toe drift over 2.1 cm": {"stitched": round(float(np.mean(drift > 2.1)), 2), "recordings": round(float(np.mean(source > 2.1)), 2)},
    }
    print(json.dumps(summary, indent=2))
    report = {"rally": summary, "balls": rows, "cuts": [round(c/rate, 2) for c in cuts]}
    if args.reel:
        data, key, control = reel(library, args.seed)
        (args.folder / "reel.opt").write_bytes(data)
        (args.folder / "key.json").write_text(json.dumps(key, indent=2)+"\n")
        report["recorded rallies followed by other players"] = control
        print(json.dumps(control, indent=2))
    (args.folder / "report.json").write_text(json.dumps(report, indent=2)+"\n")
