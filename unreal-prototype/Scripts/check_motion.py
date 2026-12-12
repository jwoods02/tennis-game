"""Check 30 Hz stroke samples or 60 Hz evaluated rally legs, excluding resets."""
import math
from pathlib import Path
import sys


def angle(a,b):
    dot = sum(x*y for x,y in zip(a,b)) / (math.hypot(*a)*math.hypot(*b))
    return math.degrees(math.acos(min(1,max(-1,abs(dot) if len(a)==4 else dot)))) * (2 if len(a)==4 else 1)


def check_rally(path):
    tracks={}
    peaks={k:(0,0,0,0) for k in ("calf","knee","slip")}
    for line in path.read_text().splitlines():
        if "RallyLeg " not in line:
            continue
        frame,point,far,leg,progress,*pose=map(float,line.split("RallyLeg ")[1].split())
        if len(pose)!=10 or not all(map(math.isfinite,pose)):
            raise ValueError(line)
        history=tracks.setdefault((far,leg),[])
        if history and point!=history[-1][1]:
            history.clear()
        def record(name,value):
            peaks[name]=max(peaks[name],(value,int(frame),int(far),int(leg)))
        if history:
            last,_,planted,prev=history[-1]
            if frame!=last+1:
                raise ValueError(f"Missing evaluation before {frame}")
            record("calf",angle(prev[6:],pose[6:]))
            if planted==progress==1:
                record("slip",math.dist(prev[3:6],pose[3:6]))
            if len(history)>1:
                earlier=history[-2][3]
                record("knee",math.hypot(*(a-2*b+c for a,b,c in zip(pose[:3],prev,earlier))))
        history.append((frame,point,progress,pose))
    if len(tracks)!=4 or any(not h or h[-1][0]<1000 for h in tracks.values()):
        raise ValueError("Expected a fixed-step rallycheck with both players")
    for name,(value,frame,far,leg) in peaks.items():
        print(f"{name}: {value:.2f} at frame {frame}, player {far}, leg {leg}")
    # Regression guards for this fixed replay, not biomechanical limits.
    if peaks["calf"][0]>26 or peaks["knee"][0]>12 or peaks["slip"][0]>.1:
        raise ValueError("Inspect the flagged rally transitions")


def check(path, baseline=None):
    samples = {}
    grips = {}
    for line in path.read_text().splitlines():
        if "Grip sample " in line:
            frame,hand,roll,gap=map(float,line.split("Grip sample ")[1].split())
            grips[int(frame),int(hand)]=roll,gap
        if "MotionSample " not in line:
            continue
        frame, leg, *values = map(float,line.split("MotionSample ")[1].split())
        if len(values)!=49 or not all(map(math.isfinite,values)):
            raise ValueError(line)
        samples[int(frame),int(leg)] = values
    if set(samples)!={(i,s) for i in range(1440) for s in (0,1)}:
        raise ValueError(f"Expected 2880 samples, got {len(samples)}")
    for take in range(16,24):
        forehand=take%4==3
        for n in (26,27,28):
            if samples[take*60+n,1][-1]>=0:
                raise ValueError(f"Open strings in the drop at take {take}, frame {n}")
        for n in (30,31):
            before=samples[take*60+n-1,1]
            after=samples[take*60+n,1]
            if angle(before[39:43],after[39:43])>24:
                raise ValueError(f"Wrist snap at impact in take {take}, frame {n}")
        for n in range(26,35):
            for hand in ([1] if forehand else [0,1]):
                roll,gap=grips[take*60+n,hand]
                target=-22.5 if forehand else (-135 if hand else 0)
                if not (abs(roll-target)<1 and gap<1):
                    raise ValueError(f"Grip changed at take {take}, frame {n}, hand {hand}: {roll} deg, {gap} cm")
    if baseline:
        def weight(log):
            for line in log.read_text().splitlines():
                if "MotionSample " in line:
                    yield tuple(map(float,line.split("MotionSample ")[1].split()[:24]))
                elif "Technique " in line and " hip " in line:
                    yield line.split("Technique ")[1].split(" gap ")[0]
        for n,(current,previous) in enumerate(zip(weight(path),weight(baseline),strict=True)):
            if current!=previous:
                raise ValueError(f"Leg, hip or turn changed at record {n}: {current} vs {previous}")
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
    if sys.argv[1]=="--rally":
        check_rally(Path(sys.argv[2]))
    else:
        check(Path(sys.argv[1]),Path(sys.argv[2]) if len(sys.argv)>2 else None)
