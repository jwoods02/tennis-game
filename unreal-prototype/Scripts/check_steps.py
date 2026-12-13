"""Audit evaluated feet and hips in a 60 Hz -RallyCheck or -DriveReview trace."""
import argparse
from functools import lru_cache
from itertools import groupby
import json
import math
from pathlib import Path
import statistics

from check_drives import impacts, playtest, samples
from check_motion import angle as rotation_angle
from footwork import foot


def longest(frames):
    return max((sum(1 for _ in seq) for value, seq in groupby(frames) if value), default=0)


def attempts_text(hits, misses):
    return f'{hits} shot{"s" if hits != 1 else ""} · {misses} miss{"es" if misses != 1 else ""}'


def misses(events, points):
    for event in map(json.loads, events.splitlines()):
        if event['event'] != 'miss':
            continue
        # A whiff can complete before or after its intended contact. Use the playtest clock.
        f = math.ceil(event['ms']*.06-.03)
        if points.get(f) != event['point']:
            raise ValueError(f'Missing miss sample at frame {f}')
        yield event, f, int(event['actor'] == 'cpu')


def audit(path, detail, strict, reference, miss_detail=None):
    log = path.read_text()
    points = {}
    bodies = samples(log, 'DrivePose', (0, 2), 16, points)
    legs = samples(log, 'RallyLeg', (0, 2, 3), 15, points)
    yaw = samples(log, 'DriveFoot', (0, 1), 4)
    count = max(points, default=0)
    if not count or len(bodies) != 2*count or len(legs) != 4*count:
        raise ValueError(f'Incomplete body and leg coverage in {path}')
    if strict and 'Rally playback:' not in log and f'Drives complete: {count} frames' not in log:
        raise ValueError(f'Missing final replay marker in {path}')
    if yaw and yaw.keys() != bodies.keys():
        raise ValueError(f'Incomplete shoe yaw samples in {path}')
    events = playtest(log)
    if reference and events != playtest((reference / path.name).read_text()):
        raise ValueError(f'Gameplay events differ from {reference / path.name}')
    shots = list(impacts(events, points, bodies, count))
    whiffs = list(misses(events, points))
    if not (shots or whiffs):
        raise ValueError(f'No shots or misses in {path}')
    for index, rows in ((detail, shots), (miss_detail, whiffs)):
        if index is not None and not 0 <= index < len(rows):
            raise ValueError(f'Event index {index} outside {len(rows)} results in {path}')
    worst = {}
    airborne = 0

    def record(label, value, f, player, leg=None):
        old = worst.get(label)
        if old is None or value > old[0]:
            worst[label] = (value, f, player, leg)

    @lru_cache(maxsize=128)
    def sole(f, player, i):
        angle = yaw.get((f, player), [0, 0])[i]
        roll = bodies[f, player][11+i]
        x, y, z = legs[f, player, i][4:7]
        dx, dy, dz = foot(0, 0, 0, angle, roll)[:3]
        a = math.radians(angle)
        return x-dx+16*math.cos(a), y-dy+16*math.sin(a), z-dz-5.4657

    for player in (0, 1):
        for f in range(1, count+1):
            b = bodies[f, player]
            record('lowest hip cm', -b[5], f, player)
            record('hip offset cm', math.dist(b[3:5], b[8:10]), f, player)
            record('closest knees cm', -math.dist(legs[f, player, 0][1:4], legs[f, player, 1][1:4]), f, player)
            record('closest ankles cm', -math.dist(legs[f, player, 0][4:7], legs[f, player, 1][4:7]), f, player)
            if max(sole(f, player, i)[2] for i in (0, 1)) < .01:
                left, right = sorted(legs[f, player, i][5] for i in (0, 1))
                record('hips beyond feet cm', max(0, left-b[4], b[4]-right), f, player)
            for i in (0, 1):
                shoe = sole(f, player, i)
                record('penetration cm', max(0, -shoe[2]), f, player, i)
                if f == 1 or points[f-1] != points[f]:
                    continue
                prev = sole(f-1, player, i)
                if yaw:
                    turn = yaw[f, player][i]-yaw[f-1, player][i]
                    record('shoe turn deg', abs(turn), f, player, i)
                    if max(prev[2], shoe[2]) < .01:
                        record('toe drift cm', math.dist(shoe[:2], prev[:2]), f, player, i)
                        flat = max(b[11+i], bodies[f-1, player][11+i]) < 1
                        record('flat turn deg' if flat else 'toe pivot deg', abs(turn), f, player, i)
                        if flat:
                            record('flat hip twist deg', abs(yaw[f, player][i]-b[6]), f, player, i)
                    if f < count and points[f] == points[f+1]:
                        nxt = yaw[f+1, player][i]-yaw[f, player][i]
                        record('turn jolt deg', abs(nxt-turn), f, player, i)
                a, z = (legs[k, player, i] for k in (f-1, f))
                record('calf turn deg', rotation_angle(a[7:], z[7:]), f, player, i)
                for name, j in (('knee', 1), ('ankle', 4)):
                    record(name+' step cm', math.dist(a[j:j+3], z[j:j+3]), f, player, i)
                    if f < count and points[f] == points[f+1]:
                        nxt = legs[f+1, player, i]
                        jolt = math.hypot(*(a[k]+nxt[k]-2*z[k] for k in range(j, j+3)))
                        record(name+' jolt cm', jolt, f, player, i)
            if f == 1 or points[f-1] != points[f]:
                continue
            d = b[5]-bodies[f-1, player][5]
            record('hip step cm', abs(d), f, player)
            if f == count or points[f] != points[f+1]:
                continue
            accel = [bodies[f+1, player][j]+bodies[f-1, player][j]-2*b[j] for j in (3, 4, 5)]
            record('hip jolt cm', abs(accel[2]), f, player)
            if all(sole(k, player, i)[2] > .2 for i in (0, 1) for k in (f-1, f, f+1)):
                airborne += 1
                record('air dv m/s', math.hypot(*accel[:2])*.6, f, player)
                record('air upward dv m/s', max(0, accel[2])*.6, f, player)
                record('gravity error m/s', abs(accel[2]*.6+9.81/60), f, player)
    attempts = [('shot', i, *row) for i, row in enumerate(shots)]
    attempts.extend(('miss', i, *row) for i, row in enumerate(whiffs))
    gaps, misses_in_air = [], []
    for kind, index, event, f, player in attempts:
        def air(t):
            return min(sole(f+t, player, i)[2] for i in (0, 1)) > .2

        windows = [range(-10, 0), range(0, 11), range(11, 36)]
        gap = [longest(air(t) for t in offsets if points.get(f+t) == points[f]) for offsets in windows]
        if kind == 'shot':
            gaps.append(gap)
        else:
            misses_in_air.append(gap[1])
        if (detail if kind == 'shot' else miss_detail) != index:
            continue
        print(f'{kind.title()} {index}, sample {f}, player {player}, positions in cm, speeds in m/s')
        if kind == 'miss':
            print(f"{event['miss']} · timing {event['timingMs']:+d} ms · setup gap {event['gapCm']:.1f} cm")
        print(' offset |    hip x/y/z   |   vy/vz    |  left toe x/y/z   |  right toe x/y/z  | heel L/R')
        for t in range(max(-28, 2-f), min(42, count-f)):
            k = f+t
            if points[k+1] != points[f] or points[k-1] != points[f]:
                continue
            b = bodies[k, player]
            vy, vz = ((bodies[k+1, player][d]-bodies[k-1, player][d])*.3 for d in (4, 5))
            shoes = ' | '.join('%5d %4d %5.2f' % sole(k, player, i) for i in (0, 1))
            print(f'{t:5} | {b[3]:5.0f} {b[4]:4.0f} {b[5]:4.1f} | {vy:5.2f} {vz:5.2f} | '
                  f'{shoes} | {b[11]:4.0f} {b[12]:4.0f}')
    print(f'{path} · {count} frames · {attempts_text(len(shots), len(whiffs))} · {airborne} flight interiors')
    for label, values in zip(('−10…−1', '0…+10', '+11…+35'), zip(*gaps)):
        print(f'  {label:9} longest flights, frames · median {statistics.median(values):g} · worst {max(values)} · shots with flight {sum(v>0 for v in values)}')
    if whiffs:
        print(f'  Miss 0…+10 · longest flight, frames {max(misses_in_air)} · misses with flight {sum(v>0 for v in misses_in_air)}')
    for label, (value, f, player, leg) in worst.items():
        nearest = min(((abs(f-k), kind, i, f-k) for kind, i, _, k, side in attempts
                       if side == player and points[f] == points[k]), default=None)
        when = f' · {nearest[1]} {nearest[2]} {nearest[3]:+}' if nearest and nearest[0]<75 else ''
        shoe = (' left', ' right')[leg] if leg is not None else ''
        print(f'  {label:20} {abs(value):7.3f} · frame {f} · player {player}{shoe}{when}')
    if strict:
        if 'toe drift cm' not in worst:
            raise ValueError('Missing DriveFoot samples for planted toe checks')
        limits = {'toe drift cm': .2, 'hip step cm': 4, 'penetration cm': .2, 'air dv m/s': .15,
                  'air upward dv m/s': .15, 'hip offset cm': 50, 'lowest hip cm': -48,
                  'hip jolt cm': 4, 'knee jolt cm': 12, 'ankle jolt cm': 16, 'calf turn deg': 26,
                  'shoe turn deg': 16, 'turn jolt deg': 7, 'flat turn deg': .1, 'toe pivot deg': 4.1,
                  'gravity error m/s': .15, 'flat hip twist deg': 95}
        for label, limit in limits.items():
            if worst.get(label, (0,))[0] > limit:
                raise ValueError(f'{label} exceeds {limit}')
        if any(strike for _, strike, _ in gaps):
            raise ValueError('Lost support in first 11 samples after impact')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', type=Path, nargs='+')
    detail = parser.add_mutually_exclusive_group()
    detail.add_argument('--shot', type=int, help='Detail one shot, numbered from zero in replay order')
    detail.add_argument('--miss', type=int, help='Detail one miss by event time, numbered from zero')
    parser.add_argument('--strict', action='store_true')
    parser.add_argument('--reference', type=Path, help='Compare playtest events with the same log names in this directory')
    args = parser.parse_args()
    for path in args.logs:
        audit(path, args.shot, args.strict, args.reference, args.miss)
