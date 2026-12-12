"""Check solved bones at 30 Hz, without treating the loop boundary as motion."""
import math
from pathlib import Path
import sys


def angle(a,b):
    dot = sum(x*y for x,y in zip(a,b)) / (math.hypot(*a)*math.hypot(*b))
    return math.degrees(math.acos(min(1,max(-1,abs(dot) if len(a)==4 else dot)))) * (2 if len(a)==4 else 1)


def check(path):
    samples = {}
    for line in path.read_text().splitlines():
        if "MotionSample " not in line:
            continue
        frame, leg, *values = map(float,line.split("MotionSample ")[1].split())
        if len(values)!=49 or not all(map(math.isfinite,values)):
            raise ValueError(line)
        samples[int(frame),int(leg)] = values
    if set(samples)!={(i,s) for i in range(1440) for s in (0,1)}:
        raise ValueError(f"Expected 2880 samples, got {len(samples)}")
    # Per-frame review limits, not physiological maxima. Acceleration is cm/frame².
    limits = dict(thigh=45,calf=45,foot=45,arm=85,forearm=85,wrist=85,
                  slip=.1,knee_accel=16,hand_accel=40,shaft=70,face=70)
    failed = []
    for take in range(24):
        variant = "C" if take>=16 else "AB"[take%2]
        shot = [1,2,8,16][take%4 if take>=16 else take%8//2]
        peaks = {name:(0,0,0) for name in limits}
        for side in [0,1]:
            rows = [samples[take*60+n,side] for n in range(60)]
            if variant=="C":
                control = 2*(take-16)
                reference = samples[control*60+30,side]
                if math.dist(rows[30][43:],reference[43:])>.001:
                    raise ValueError(f"Racket orientation changed at contact in take {take}")
                for n,row in enumerate(rows):
                    if math.dist(row[15:18],samples[control*60+n,side][15:18])>.1:
                        raise ValueError(f"Foot diverged from game in take {take}, frame {n}")
            for n in range(1,60):
                a,b = rows[n-1:n+1]
                def record(key,value):
                    peaks[key] = max(peaks[key],(value,n,side))
                for j,key in enumerate(("thigh","calf","foot","arm","forearm","wrist")):
                    start = 4+j*7
                    record(key,angle(a[start:start+4],b[start:start+4]))
                if a[0]==b[0]==0:
                    record("slip",math.dist(a[15:18],b[15:18]))
                if n>=2:
                    for key,start in (("knee_accel",8),("hand_accel",36)):
                        record(key,math.hypot(*(b[k]-2*a[k]+rows[n-2][k] for k in range(start,start+3))))
                record("shaft",angle(a[43:46],b[43:46]))
                record("face",angle(a[46:49],b[46:49]))
        flags = [f"{k}={v:.1f}@{n}{'LR'[s]}" for k,(v,n,s) in peaks.items() if v>limits[k]]
        if take<8 or 16<=take<20:
            print(f"{variant} #{shot} calf {peaks['calf'][0]:.1f}° wrist {peaks['wrist'][0]:.1f}°",*flags)
        if flags and variant=="C":
            failed.append((take,flags))
    if failed:
        raise ValueError(f"Hybrid review required: {failed}")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
