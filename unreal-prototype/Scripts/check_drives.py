"""Check the live mannequin in a fixed rally or six-feed drive review."""
import argparse
import json
import math
from pathlib import Path
import re
import subprocess

from check_motion import angle, check_rally
from footwork import foot

saved = Path(__file__).resolve().parents[1] / "Saved"
folder = saved / "Drives"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def playtest(log):
    match = re.search(r"Playtest: (.+[.]jsonl)", log)
    require(match, "Missing playtest file name")
    return (saved / "Playtests" / Path(match[1]).name).read_bytes()


def samples(log, name, fields, width, points=None):
    rows = {}
    for line in log.splitlines():
        if f" {name} " not in line:
            continue
        values = list(map(float, line.split(f" {name} ")[1].split()))
        require(len(values) == width and all(map(math.isfinite, values)), line)
        row = tuple(int(values[i]) for i in fields)
        require(row not in rows, f"Duplicate {name} at {row}")
        if points is not None:
            require(points.setdefault(row[0], int(values[1])) == values[1], f"Wrong point at {row}")
        rows[row] = values[max(fields)+1:]
    return rows


def check(logfile, reference=None):
    log = logfile.read_text()
    events = playtest(log)
    if reference:
        require(playtest(reference.read_text()) == events, "Playtest events differ")
    require("Animation mismatch" not in log and "Animation missed" not in log, "Pose evaluation failed")
    check_rally(logfile)
    review = "Drives complete:" in log
    count = 1044 if review else 1081
    points = {}
    bodies = samples(log, "DrivePose", (0, 2), 16, points)
    arms = samples(log, "DriveArm", (0, 1, 2), 30)
    legs = samples(log, "RallyLeg", (0, 2, 3), 15, points)
    require(len(bodies) == 2*count and len(arms) == len(legs) == 4*count, "Incomplete skeletal samples")
    peak = 0
    for side in (0, 1):
        for f in range(1, count+1):
            for hand in (0, 1):
                arm = arms[f, side, hand]
                if arm[0] >= .999:
                    require(arm[1] < 1, f"Loose grip at {f}, player {side}, hand {hand}")
                if f == 1 or points[f] != points[f-1]:
                    continue
                prev = arms[f-1, side, hand]
                peak = max(peak, angle(prev[-4:], arm[-4:]))
                require(math.dist(prev[5:8], arm[5:8]) < 22, f"Elbow jump at {f}, player {side}")
    require(peak < 28, f"Wrist jump of {peak:.1f} degrees")
    contacts = []
    errors = []
    for event in map(json.loads, events.splitlines()):
        if event["event"] != "shot":
            continue
        side = int(event["actor"] == "cpu")
        hit = event["ms"]*.06
        candidates = [k for k in {math.floor(hit), math.ceil(hit), math.ceil(hit)+1}
                      if 1 < k <= count and points[k] == event["point"] and 0 <= bodies[k, side][1] < 1]
        require(len(candidates) == 1 and abs(candidates[0]-hit) < 1.1, f"Missed contact near frame {hit}")
        f = candidates[0]
        wing, t, height = bodies[f, side][:3]
        require((wing > 0) == (event["wing"] == "forehand"), f"Wrong wing at {f}")
        before, after = (arms[k, side, 1][14:17] for k in (f-1, f))
        centre = [a+(b-a)*t for a, b in zip(after, before)]
        x, y, z = event["contact"]
        target = [-x-3.35, -y, z] if side else [x-3.35, y, z]
        errors.append(math.dist(centre, target))
        support = wing < 0 and event["stroke"] != "slice"
        require(abs(arms[f, side, 0][0]-int(support)) < .01, f"Wrong support grip at {f}")
        if not side:
            contacts.append((f, wing, height))
    require(errors and max(errors) < 1.5, f"String centre error {errors}")
    print(f"{len(errors)} hits · max interpolated impact error {max(errors):.2f} cm · peak wrist step {peak:.1f}°")
    if not review:
        return
    require(len(contacts) == 6, "Expected all six shots")
    stats = []
    for i, (f, wing, height) in enumerate(contacts):
        def pose(t):
            return bodies[f+t, 0]

        def lift(t, leg):
            roll = pose(t)[11+leg]
            return legs[f+t, 0, leg][6] - 5.4657 - foot(0, 0, 0, 0, roll)[2]

        require(wing == (1 if i < 3 else -1), "Shots out of order")
        require(abs(height-[60, 104, 132][i%3]) < 6, f"Unexpected height at {f}")
        forward = pose(15)[3]-pose(0)[3]
        lateral = (pose(17)[4]-pose(31)[4])*wing
        rise = max(pose(t)[5] for t in range(17, 32))-pose(17)[5]
        outside = int(wing > 0)
        require(lift(12, outside) < .2 and lift(12, 1-outside) > .2, f"Outside plant at {f}")
        require(forward > 15 and lateral > 27 and 2 < rise < 10, f"Transfer or recovery at {f}")
        require(all(wing*(pose(t)[4]-pose(t+4)[4]) > 1 for t in range(12, 29)), f"Pause after {f}")
        def opening(t, hand):
            a = arms[f+t, 0, hand]
            return angle([x-y for x,y in zip(a[2:5], a[5:8])], [x-y for x,y in zip(a[8:11], a[5:8])])

        for hand in ([1] if wing > 0 else [0,1]):
            require(opening(-19, hand)+25 < opening(0, hand) and 130 < opening(0, hand) < 170,
                    f"Arm {hand} fails to open through contact at {f}")
        require(all(arms[f+t, 0, 0][0] == int(wing < 0) for t in range(-18, 18)), f"Support grip at {f}")
        load = pose(-9)[5]
        swing = arms[f+3, 0, 1][16]-arms[f-3, 0, 1][16]
        stats.append((f, round(height), round(load), round(swing), round(forward), round(lateral),
                      round(opening(0, 1)), round(opening(0, 0))))
        print(f"{f} · contact {height:.1f}, load {load:.1f}, racket rise {swing:.1f}, forward {forward:.1f}, return {lateral:.1f} cm")
    for low, mid, high in (stats[:3], stats[3:]):
        require(low[2] < mid[2] < high[2] and low[3] > high[3]+8, "Height response lost")
    return stats


def encode(inputs, filters, output):
    subprocess.run(["ffmpeg", "-v", "error", "-y", *inputs, *filters, "-an",
                    "-c:v", "libx264", "-crf", "15", "-g", "12", "-pix_fmt", "yuv420p",
                    "-movflags", "+faststart", output], check=True)


def check_view(video, frames):
    thumbnails = subprocess.check_output(["ffmpeg", "-v", "error", "-i", video, "-vf",
                                          "scale=48:27:flags=area,format=gray", "-f", "rawvideo", "-"])
    size = 48*27
    require(len(thumbnails) == frames*size, f"Unexpected frame count in {video}")
    for i in range(frames):
        pixels = thumbnails[i*size:(i+1)*size]
        require(max(pixels)-min(pixels) > 60, f"Check for a blocked camera in {video} at {i}")


def render(camera, stats):
    source = folder / camera
    for i in range(6):
        video = folder / f"{camera}-{i}.mp4"
        encode(["-framerate", "60", "-start_number", str(i*174), "-i", source / "%04d.png"],
               ["-frames:v", "174"], video)
        check_view(video, 174)
    encode(["-i", folder / f"{camera}-1.mp4", "-i", folder / f"{camera}-4.mp4"],
           ["-filter_complex", "[0:v][1:v]concat=n=2:v=1:a=0"], folder / f"Unreal-{camera}-pair.mp4")
    for start in (0, 3):
        inputs, views = [], []
        for j in range(3):
            i = start+j
            inputs.extend(["-i", folder / f"{camera}-{i}.mp4"])
            frame = stats[i][0]-1-i*174-64
            left = (0 if start else 160) if camera == "court" and j == 2 else 80
            views.append(f"[{j}]trim=start_frame={frame}:end_frame={frame+120},setpts=PTS-STARTPTS,"
                         f"crop=1120:720:{left}:0,scale=672:432:flags=lanczos,setsar=1[v{j}]")
        views.append("[v0][v1][v2]hstack=inputs=3")
        encode(inputs, ["-filter_complex", ";".join(views)], folder / f"{camera}-all{start}.mp4")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, nargs="?", help="One fixed-step rally or drive log")
    parser.add_argument("--reference", type=Path, help="Legacy animation log from the same scenario")
    parser.add_argument("--render", action="store_true", help="Build the viewer from both drive cameras")
    parser.add_argument("--rally", action="store_true", help="Include an 18-second rally from Saved/Frames")
    args = parser.parse_args()
    if args.log:
        check(args.log, args.reference)
    if args.render:
        court, rear = [folder / camera / "run.log" for camera in ("court", "rear")]
        data = check(court, args.reference if not args.log else None)
        require(check(rear, court) == data, "Camera measurements differ")
        for camera in ("court", "rear"):
            render(camera, data)
        template = Path(__file__).with_suffix(".html").read_text()
        (folder / "index.html").write_text(template.replace("/*SHOTS*/", json.dumps(data)))
    if args.rally:
        check(saved / "rallycheck.log", args.reference if not args.log and not args.render else None)
        encode(["-framerate", "60", "-start_number", "1", "-i", saved / "Frames/Frame%d.png"],
               ["-frames:v", "1080"], folder / "Rally.mp4")
        check_view(folder / "Rally.mp4", 1080)
    if not (args.log or args.render or args.rally):
        parser.error("Give a log file, --render or --rally")
