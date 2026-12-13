"""Audit both players' final poses at 60 Hz and the simulation's 240 Hz strike events."""
import argparse
from collections import defaultdict
import math
from pathlib import Path
import re
import statistics

from check_drives import elbow_angle, impacts, playtest, require, samples
from check_motion import angle


def subtract(a, b):
    return tuple(x-y for x, y in zip(a, b))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y*w-z*v, z*u-x*w, x*v-y*u


def finger_direction(rotation, right):
    v = (4.814, 7.844 if right else -7.844, -8.198)
    q, w = rotation[:3], rotation[3]
    t = cross(q, v)
    return tuple(a+2*(w*b+c) for a, b, c in zip(v, t, cross(q, t)))


def velocity(arms, f, side, offset):
    def center(frame):
        return arms[frame, side, 1][14:17]

    a = subtract(center(f+1), center(f-1))
    b = subtract(center(f), center(f-2))
    return tuple(.3*(x+(y-x)*offset) for x, y in zip(a, b))


def audit(path, strict, reference):
    log = path.read_text()
    events = playtest(log)
    if reference:
        require(playtest((reference / path.name).read_text()) == events, 'Gameplay differs from reference')
    marker = re.search(r'(?:Drives complete|Rally pacing): (\d+) frames', log)
    require(marker, 'Missing completion marker')
    require('Animation mismatch' not in log and 'Animation missed' not in log, 'Pose evaluation failed')
    count = int(marker[1])
    points = {}
    bodies = samples(log, 'DrivePose', (0, 2), 16, points)
    arms = samples(log, 'DriveArm', (0, 1, 2), 30)
    strikes = samples(log, 'Impact', (0, 1), 12)
    require(len(bodies) == 2*count and len(arms) == 4*count, 'Incomplete arm or body traces')
    hits = list(impacts(events, points, bodies, count))
    require(hits and len(hits) == len(strikes), 'Missing strike trace')
    worst = {}
    def measure(key, n, frame, side, hand=1):
        if key not in worst or n > worst[key][0]:
            worst[key] = (n, frame, side, hand)

    for f in range(1, count+1):
        for side in (0, 1):
            for hand in (0, 1):
                arm = arms[f, side, hand]
                shoulder, elbow, wrist = arm[2:5], arm[5:8], arm[8:11]
                upper = abs(math.dist(shoulder, elbow)-30.34)
                lower = abs(math.dist(elbow, wrist)-26.975)
                measure('bone length error cm', max(upper, lower), f, side, hand)
                measure('wrist bend deg', angle(subtract(wrist, elbow), finger_direction(arm[-4:], hand)), f, side, hand)
                if arm[0] >= .999:
                    measure('closed grip gap cm', arm[1], f, side, hand)
                if hand:
                    require(arm[0] >= .999, f'Open playing hand at {f} player {side}')
                    offset = subtract(arm[14:17], arm[11:14])
                    measure('racket offset cm', math.dist(offset, [x*45.74 for x in arm[17:20]]), f, side)
                if f == 1 or points[f] != points[f-1]:
                    continue
                prev = arms[f-1, side, hand]
                measure('wrist rotation deg', angle(arm[-4:], prev[-4:]), f, side, hand)
                measure('elbow change deg', abs(elbow_angle(arm)-elbow_angle(prev)), f, side, hand)
                measure('elbow travel cm', math.dist(elbow, prev[5:8]), f, side, hand)
                if f > 2 and points[f] == points[f-2]:
                    before = arms[f-2, side, hand]
                    accel = math.dist(subtract(elbow, prev[5:8]), subtract(prev[5:8], before[5:8]))
                    measure('elbow second diff cm', accel, f, side, hand)

    delivery = defaultdict(list)
    for event, f, side in hits:
        wing, offset = bodies[f, side][:2]
        backhand = event['wing'] == 'backhand'
        require((wing < 0) == backhand, f'Wrong wing at {f}')
        coupled = backhand and event['stroke'] != 'slice'
        require(abs(arms[f, side, 0][0]-int(coupled)) < .01, f'Wrong support grip at {f}')
        data = strikes[f, side]
        require(points[f] == data[0], f'Wrong point at impact {f}')
        x, y, z = data[1:4]
        target = x-3.35, y, z
        measure('strike 240 Hz cm', math.dist(data[4:7], target), f, side)
        before, after = (arms[k, side, 1][14:17] for k in (f-1, f))
        visible = [a+(b-a)*offset for a, b in zip(after, before)]
        measure('interpolated 60 Hz cm', math.dist(visible, target), f, side)
        if 'swingForwardMps' in event and 2 < f < count and points[f-2] == points[f+1]:
            speed = velocity(arms, f, side, offset)
            plan = event['swingForwardMps']
            delivery[event['stroke']].append((plan, speed[0], speed[2], plan*event['swingLiftRatio']))
    print(f'{path} · {count} frames · {len(hits)} hits')
    for name, (value, f, side, hand) in worst.items():
        print(f'  {name:22} {value:6.3f} · frame {f} · player {side} · {"R" if hand else "L"}')
    for name, rows in sorted(delivery.items()):
        expected, forward, lift, target = map(statistics.mean, zip(*rows))
        error = statistics.mean(abs(a-b) for a, b, _, _ in rows)
        print(f'  {name} {len(rows)} · planned / evaluated m/s · forward {expected:.2f} / {forward:.2f} '
              f'· vertical {target:.2f} / {lift:.2f} · mean absolute forward error {error:.2f}')
    if strict:
        limits = {'bone length error cm': .02, 'closed grip gap cm': .2, 'wrist bend deg': 75,
                  'racket offset cm': .01, 'strike 240 Hz cm': .2, 'interpolated 60 Hz cm': 3.35,
                  'wrist rotation deg': 50, 'elbow change deg': 25, 'elbow travel cm': 22,
                  'elbow second diff cm': 12}
        for metric, limit in limits.items():
            value, f, side, hand = worst[metric]
            require(value <= limit, f'{metric} exceeds {limit} at {f} player {side} hand {hand}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', type=Path, nargs='+')
    parser.add_argument('--strict', action='store_true')
    parser.add_argument('--reference', type=Path, help='Check gameplay against the same log names here')
    args = parser.parse_args()
    for path in args.logs:
        audit(path, args.strict, args.reference)
