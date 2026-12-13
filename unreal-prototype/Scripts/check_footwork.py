"""Verify paired gameplay and evaluated poses before publishing the local comparison."""
import csv
import json
import math
import re
import subprocess
import sys
from pathlib import Path

from check_motion import angle
from footwork import foot, root, frames, trace


def require(condition, message):
    if not condition:
        raise ValueError(message)


def inverse_rotate(q, vector):
    def cross(a, b):
        x,y,z = a
        i,j,k = b
        return y*k-z*j, z*i-x*k, x*j-y*i

    axis, w = q[:3], q[3]
    turn = cross(axis, vector)
    return [v + 2*(a-w*b) for v,a,b in zip(vector,cross(axis,turn),turn)]


def check_racket(right, pose):
    for start in (7,10):
        local = {f: inverse_rotate(right[f][12:],pose[f][start:start+3]) for f in range(304,451)}
        reference = local[383]
        for f in local:
            require(angle(local[f],reference) < .1, f"Handle turns in the hand at {f}")
            require(angle(pose[f][start:start+3],pose[f-1][start:start+3]) < 23, f"Racket snap at {f}")

    require(max(angle(pose[305][10:],pose[f][10:]) for f in range(306,321)) < 5, "Face drifts in ready")
    require(pose[375][12] < -.6, "Face stays open during the drop")
    require(max(pose[f][12] for f in range(386,392)) < .08, "Face opens during extension")
    require(right[378][9] - pose[378][4] > 20, "Hand fails to lead the head")
    require(pose[388][4] > right[388][9], "Head fails to pass the hand")
    require(all(pose[f][6] > pose[f-1][6] for f in range(382,392)), "Racket stops rising through contact")


def check_arms(log, pose):
    left, right = (trace(log, f"StudyArm{i}") for i in range(2))

    def wrist(sample):
        elbow, hand, palm = sample[3:6], sample[6:9], sample[9:12]
        forearm = [w-e for w,e in zip(hand,elbow)]
        fingers = [p-w for p,w in zip(palm,hand)]
        return angle(forearm, fingers)

    for track in (left, right):
        for f in frames:
            require(len(track[f]) == 16 and all(map(math.isfinite, track[f])), f"Invalid arm at {f}")
            require(wrist(track[f]) < 45, f"Wrist kink at {f}")
            if f > frames.start:
                require(angle(track[f][12:],track[f-1][12:]) < 26, f"Wrist snap at {f}")
                require(math.dist(track[f][3:6],track[f-1][3:6]) < 17, f"Elbow snap at {f}")
    check_racket(right, pose)
    gap = {f: math.dist(left[f][9:12],right[f][9:12]) for f in frames}
    require(min(gap.values()) > 12, "Hands overlap")
    require(gap[320] < 19 and gap[428] < 19, "Free hand misses the return to ready")
    require(left[369][10]-left[369][1] > 60, "Free arm stops short of the reach")
    require(math.dist(left[390][:3],left[390][9:12]) < 40, "Free arm stays extended through finish")
    print("Peak forearm to palm (degrees)", *(round(max(wrist(t[f]) for f in frames),1) for t in (left,right)),
          "· minimum palm spacing (cm)", round(min(gap.values()),1))


def check_recovery(legs, pelvis, pose):
    def clearance(side, f):
        # Subtract the ankle lift due to heel roll about a grounded forefoot.
        return legs[side][f][5] - 5.4657 - foot(0,0,0,0,pose[f][2+side])[2]

    def airborne(f):
        return min(clearance(i,f) for i in (0,1))

    require(pelvis[398][0]-pelvis[385][0] > 15, "Missing forward transfer through the forehand")
    require(clearance(1,395) < .1 and clearance(0,395) > 2, "Outside shoe must land first")
    require(pelvis[395][2]-pelvis[400][2] > 7, "Outside leg fails to absorb landing")
    for f in range(390,417):
        require(pelvis[f][1]-pelvis[f+4][1] > 2, f"Recovery stalls after {f}")
    require(pose[402][1]-pose[396][1] > 6, "Shoulders hold the finish")

    split = max(airborne(f) for f in range(310,318))
    flight = [f for f in range(401,418) if airborne(f) > .1]
    require(2 <= len(flight) <= 6 and flight[-1]-flight[0]+1 == len(flight), "Expected one short hop")
    require(max(airborne(f) for f in flight) < .6*split, "Recovery hop rivals the split")
    rise = max(pelvis[f][2] for f in flight)-pelvis[400][2]
    require(3 < rise < .5*(pelvis[313][2]-pelvis[322][2]), "Recovery lift out of range")
    require(clearance(0,414) < .1 and clearance(1,414) > 2, "Missing left landing")
    print(f"Recovery · {len(flight)} frames in flight, {rise:.1f} cm rise, "
          f"{pelvis[400][1]-pelvis[414][1]:.1f} cm towards centre")


def check(take, camera, reference):
    folder = root / f"{take}-{camera}"
    log = (folder / "run.log").read_text()
    playtest = Path(re.search(r"Playtest: (.+[.]jsonl)", log)[1]).name
    events = (root.parent / "Playtests" / playtest).read_bytes()
    game = trace(log, "StudyGame")
    pose = trace(log, "StudyPose")
    grip = trace(log, "StudyGrip")
    pelvis = trace(log, "StudyPelvis")
    require("Animation mismatch" not in log and "Animation missed" not in log, folder)
    require(all((folder / f"{f}.png").is_file() for f in frames), f"Missing frames in {folder}")
    require(game[383][0] == 4 and game[384][0] == 5, "Forehand contact moved")
    if reference:
        require(events == reference[0] and game == reference[1], f"Gameplay changed in {folder}")
        for f in (382,383,384,385):
            require(math.dist(pose[f][4:], reference[2][f][4:]) < .001, f"Contact changed at {f}")
    require(max(grip[f][0] for f in frames) < 1, f"Grip error in {folder}")
    if take == "C":
        check_arms(log, pose)
    legs = [{}, {}]
    for row in log.splitlines():
        if "RallyLeg " in row:
            f, _, far, side, _, *bones = map(float,row.split("RallyLeg ")[1].split())
            if not far and f in frames:
                legs[int(side)][int(f)] = bones
    for leg in legs:
        require(len(leg) == len(frames), f"Missing leg samples in {folder}")
        require(max(angle(leg[f][6:], leg[f-1][6:]) for f in frames[1:]) < 26, "Calf snap")
        require(max(math.hypot(*(a-2*b+c for a,b,c in zip(leg[f][:3],leg[f-1],leg[f-2])))
                    for f in frames[2:]) < 12, "Knee snap")
    if take != "A":
        with (root / f"{take}.csv").open() as stream:
            targets = {int(row[0]): list(map(float,row[1:])) for row in csv.reader(stream)}
        for f in frames:
            require(math.dist(legs[0][f][3:6], legs[1][f][3:6]) > 18, f"Feet converge at {f}")
            for i in (0,1):
                x,y,z = targets[f][12+3*i:15+3*i]
                require(math.dist(legs[i][f][3:6], [x,y,z+5.4657]) < .1, f"Missed ankle at {f}")
        if take == "C":
            check_recovery(legs, pelvis, pose)
            for f in range(318,361):
                require(legs[1][f][4]-legs[0][f][4] > 15, f"Lost lateral spacing at {f}")
                require(abs(pelvis[f][2]-targets[f][2]) < 2, f"Leg reach pulls pelvis down at {f}")
            for side, start, end in ((0,321,328),(1,336,338),(0,344,345),(1,398,401)):
                plant = legs[side][start][3:6]
                require(abs(plant[2]-13.4657) < .1 and
                        all(math.dist(plant,legs[side][f][3:6]) < .1 for f in range(start+1,end+1)),
                        f"Lost support at {start}")
        anchor = legs[0][418][3:6]
        require(max(math.dist(anchor, legs[0][f][3:6]) for f in range(418,426)) < .1,
                f"Lost braking plant in {folder}")
        require(abs(anchor[2]-13.4657) < .1, "Braking foot off ground")
        require(pelvis[313][2]-pelvis[322][2] > 12, "Missing split step")
        require(pelvis[390][2]-pelvis[375][2] > 15, "Missing leg drive")
    values = [[round(pelvis[f][2],1), round(pose[f][0]), round(pose[f][1])] for f in frames]
    print(f"{take} {camera} · split, load, rise (cm)", *(values[f-285][0] for f in (313,322,375,390)))
    return events,game,pose,values


def movie(camera, crop, label):
    inputs, filters = [], []
    for index,take in enumerate("ABC"):
        inputs.extend(["-framerate","60","-start_number","285","-i",root/f"{take}-{camera}/%03d.png"])
        filters.append(f"[{index}:v]crop={crop},scale=640:-2:flags=lanczos,setsar=1[v{index}]")
    filters.append("[v0][v1][v2]hstack=inputs=3")
    subprocess.run(["ffmpeg","-v","error","-y",*inputs,"-filter_complex",";".join(filters),
                    "-frames:v","180","-an","-c:v","libx264","-crf","15","-g","12",
                    "-pix_fmt","yuv420p","-movflags","+faststart",root/f"{label}.mp4"],check=True)


if __name__ == "__main__":
    reference = None
    stats = {}
    for take in "ABC":
        rally = check(take, "rally", reference)
        reference = reference or rally
        court = check(take, "court", reference)
        require(rally[2:] == court[2:], f"Different takes across cameras for {take}")
        stats[take] = rally[3]
        if take == "C" and "--grip" in sys.argv:
            close = check(take,"grip",reference)
            require(close[2:] == court[2:], "Grip camera changed the take")
    if "--render" in sys.argv:
        if "--grip" in sys.argv:
            subprocess.run(["ffmpeg","-v","error","-y","-framerate","60","-start_number","285",
                            "-i",root/"C-grip/%03d.png","-frames:v","180","-an","-c:v","libx264",
                            "-crf","15","-g","12","-pix_fmt","yuv420p",root/"grip.mp4"],check=True)
        movie("court","816:680:172:40","court")
        movie("rally","456:380:460:292","rear")
        movie("rally","1280:720:0:0","rally")
        html = Path(__file__).with_suffix(".html").read_text()
        (root / "index.html").write_text(html.replace("/*DATA*/",json.dumps(stats)))
