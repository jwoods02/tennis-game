"""Offline motion experiment for the scripted rightward forehand. All lengths are cm."""
import csv
import math
from pathlib import Path

root = Path(__file__).resolve().parents[1] / "Saved/Footwork"
frames = range(285, 465)


def trace(text, tag):
    rows = {}
    for line in text.splitlines():
        if f" {tag} " in line:
            frame, *values = line.split(f" {tag} ")[1].split()
            rows[int(frame)] = list(map(float, values))
    if not rows.keys() >= set(frames):
        raise ValueError(f"Incomplete {tag} trace")
    return rows


def mix(a, b, t):
    if isinstance(a, (tuple, list)):
        return [mix(x, y, t) for x, y in zip(a, b, strict=True)]
    return a + t * (b - a)


def ease(start, end, f):
    t = max(0, min(1, (f - start) / (end - start)))
    return t*t*(3 - 2*t)


def pulse(f, start, peak, end):
    return ease(start, peak, f) * (1 - ease(peak, end, f))


def add(a, b):
    return [x + y for x, y in zip(a, b, strict=True)]


def unit(v):
    return [x / math.hypot(*v) for x in v]


def foot(x, y, z, yaw, heel):
    # The ankle rotates around the forefoot as the heel rises.
    angle = math.radians(heel)
    offset = 16*(1-math.cos(angle)) + 13.4657*math.sin(angle)
    height = 16*math.sin(angle) - 13.4657*(1-math.cos(angle))
    return [x + offset*math.cos(math.radians(yaw)), y + offset*math.sin(math.radians(yaw)),
            z + height + 8, yaw, heel]


class Rally:
    def __init__(self):
        log = (root / "A-rally/run.log").read_text()
        self.game = trace(log, "StudyGame")
        self.base = trace(log, "StudyBase")
        self.hit = next(f for f in frames if self.game[f][0] == 5)
        self.read = next(f for f in frames if self.game[f][0] == 4)
        self.sprint = max(frames, key=lambda f: self.game[f][6])
        self.exit = min(range(self.hit, frames.stop), key=lambda f: self.game[f][6])
        if (self.read, self.hit) != (313, 384):
            raise ValueError("The replay has changed. Check the two contacts before fitting motion.")

    def position(self, f):
        return self.game[f][2:5]

    def export(self, take, pose, arms=None):
        with (root / f"{take}.csv").open("w", newline="") as stream:
            writer = csv.writer(stream)
            for f in frames:
                base = self.base[f] + [0, 0]
                weight = ease(289, 304, f) * (1 - ease(450, 464, f))
                row = mix(base, pose(f), weight) if weight else base
                if arms:
                    row.extend([weight, *arms(f)])
                if not all(map(math.isfinite, row)):
                    raise ValueError(f"Invalid {take} sample {f}")
                writer.writerow([f, *(round(v, 7) for v in row)])


def stride(f, steps):
    start, end, x, y, yaw, *_ = steps[0]
    for touch, leave, tx, ty, turn, lift, roll in steps[1:]:
        if f <= touch:
            t = ease(end, touch, f)
            air = math.sin(math.pi * max(0, (f-end)/(touch-end)))**2
            heel = roll * pulse(f, end-4, end+1, touch-1)
            return foot(*mix([x,y], [tx,ty], t), lift * air, mix(yaw, turn, t), heel)
        end, x, y, yaw = leave, tx, ty, turn
    return foot(x, y, 0, yaw, 0)


def procedural(r):
    split, run, shot, recover = r.read, r.sprint, r.hit, r.exit
    def plant(touch, leave, ahead, across, yaw, lift, heel):
        middle = (touch+leave)//2
        x, y, _ = r.position(middle)
        return touch, leave, x+ahead, y+across, yaw, lift, heel

    left = [
        plant(290, split-3, 4, -28, -12, 0, 0),
        plant(split+5, split+17, 2, -38, -15, 5, 15),
        plant(run-8, run+1, 15, 0, 60, 17, 36),
        plant(shot-20, shot-4, 17, -35, 19, 12, 32),
        plant(shot+10, shot+23, 19, -32, -20, 12, 24),
        plant(recover-4, recover+11, 3, -33, -42, 13, 30),
        plant(recover+19, 464, 4, -34, -12, 7, 16)]
    right = [
        plant(290, split-3, -4, 28, 12, 0, 0),
        plant(split+4, split+11, -4, 36, 19, 5, 14),
        plant(split+20, run-10, -8, -1, 61, 7, 13),
        plant(run+3, shot-16, -12, 12, 65, 17, 41),
        plant(shot-9, shot+4, -17, 34, 57, 7, 16),
        plant(shot+15, recover-7, -6, 21, 6, 13, 32),
        plant(recover+8, 464, -4, 30, 10, 13, 28)]

    def pose(f):
        lx, ly, lz, la, lh = stride(f, left)
        rx, ry, rz, ra, rh = stride(f, right)
        base = r.base[f]
        velocity = r.game[f][6] / 640
        effort = sum((r.game[min(464,f+i)][6]-r.game[max(285,f-i)][6])/(75*i) for i in (2,4,6))/3
        jump = pulse(f, split-7, split, split+6)
        sink = pulse(f, split+1, split+9, split+22)
        run_flex = pulse(f, run-5, run+6, shot-15)
        load = pulse(f, shot-20, shot-9, shot+1)
        drive = pulse(f, shot-6, shot+6, shot+17)
        catch = pulse(f, shot+7, shot+15, shot+29)
        brake = pulse(f, recover-6, recover+3, recover+17)
        def smooth(i):
            return (r.base[f-1][i] + 2*base[i] + r.base[f+1][i]) / 4

        hips = smooth(26) + 12*velocity - 13*pulse(f,shot-10,shot,shot+13)
        turn = smooth(27) + 10*pulse(f,shot-33,shot-14,shot) - 13*pulse(f,shot+2,shot+13,shot+26)
        z = 85 + 10*jump - 14*sink - 7*abs(velocity) - 9*run_flex - 15*load + 9*drive - 11*catch - 10*brake
        hip = add(r.position(f), [1-6*load+8*drive, 12*load-8*catch+4*effort, z])
        chest = add(hip, [12+7*load+5*abs(velocity), 7*velocity+8*effort+6*load-6*catch, 46-4*load])
        offset = [a-b for a,b in zip(chest,base[3:6])]
        free = add([smooth(i) for i in range(6,9)],offset)
        hand = add(base[9:12],mix([0]*3,offset,ease(2,13,abs(f-shot))))
        return [*hip,*chest,*free,*hand,lx,ly,lz,rx,ry,rz,*base[18:24],la,ra,hips,turn,base[28],lh,rh]
    return pose


if __name__ == "__main__":
    rally = Rally()
    rally.export("B", procedural(rally))
