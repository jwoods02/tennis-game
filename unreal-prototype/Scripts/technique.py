"""Run with uv run --with pillow Scripts/technique.py [video folder] after launch.command technique."""
import json
import re
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
rig = "--rig" in sys.argv
timing = "--timing" in sys.argv
hybrid = "--hybrid" in sys.argv
capture = "--capture" in sys.argv or hybrid
out = root / ("Saved/Hybrid" if hybrid else "Saved/Capture" if capture else "Saved/Timing" if timing else "Saved/Rig" if rig else "Saved/Technique")
out.mkdir(parents=True, exist_ok=True)
folder = next((Path(arg).expanduser() for arg in sys.argv[1:] if not arg.startswith("--")), Path.home() / "Downloads")
shots = [("Djokovic", "Backhand", [69.43, 86.78, 454.04]), ("Djokovic", "Forehand", [413.57])]
cases = [(1, "Step into the backhand"), (2, "Low backhand"), (8, "Late lateral adjustment"),
         (16, "Moving right into the forehand")]
clips = []
sheet = Image.new("RGB", (4*256, 144))
draw = ImageDraw.Draw(sheet)
for player, wing, times in shots:
    source = next(p for p in (folder, root.parent) if (p / f"{player} Technique.mp4").is_file())
    for t in times:
        name = f"{player}-{round(t*100)}"
        dest = out / f"{name}.jpg"
        if not dest.exists():
            subprocess.run(["ffmpeg", "-v", "error", "-ss", str(t-1), "-i", source / f"{player} Technique.mp4",
                            "-vf", "fps=30,scale=640:360,tile=10x6", "-frames:v", "1", "-q:v", "2", dest], check=True)
        with Image.open(dest) as image:
            assert image.size == (6400, 2160)
            x, y = len(clips) % 5 * 256, len(clips) // 5 * 144
            sheet.paste(image.crop((0, 1080, 640, 1440)).resize((256, 144)), (x, y))
            draw.text((x, y), str(t), stroke_width=2, stroke_fill="black")
        number, title = cases[len(clips)]
        clips.append(dict(player=player, wing=wing, time=t, name=name, number=number, title=title))
        joints = root / "Saved/Rig" / f"{name}.joints.json"
        if (timing or capture) and joints.exists():
            clips[-1]["poses"] = json.loads(joints.read_text())
sheet.save(out / "contacts.jpg", quality=91)
if "--references" in sys.argv:
    sys.exit()
logfile = out / ("hybrid.log" if hybrid else "capture.log")
if hybrid:
    from check_motion import check
    check(logfile)
log = logfile.read_text()
if rig or timing or capture:
    errors = re.findall(r"Rig palm \d error ([\d.]+)", log)
    if len(errors) != (48 if hybrid else 32 if capture else 8) or max(map(float, errors)) > 1:
        raise ValueError(f"Check palm targets at contact: {errors}")
if rig and not timing:
    def trace(index):
        return re.findall(rf"Technique {index} (\d+: hip .*?)$", log, re.MULTILINE)
    for i in range(0, 8, 2):
        if len(trace(i)) != 60 or trace(i) != trace(i+1):
            raise ValueError(f"Different simulation inputs for pair {i//2}")
for clip in range(24 if hybrid else 16 if capture else 8):
    if timing and clip%2 == 0:
        baseline = out / f"motion{clip+1}.jpg"
        if not baseline.exists():
            raise ValueError("Save the previous mannequin frames before comparing timing")
        with Image.open(baseline) as previous:
            if previous.size != (6400, 2160):
                raise ValueError(f"Invalid baseline frame sheet: {baseline}")
        (out / f"take{clip}.jpg").write_bytes(baseline.read_bytes())
        continue
    case = clip%8 if clip<16 else 2*(clip%4)+1
    rows = re.findall(rf"Technique {case} 30: .*gap ([\d.]+) pace ([\d.]+)", log)
    if not rows or any(float(gap)>5 or float(pace)==0 for gap,pace in rows):
        raise ValueError(f"Check contact in Unreal clip {clip}: {rows}")
    frames = Image.new("RGB", (6400, 2160))
    for i in range(60):
        with Image.open(out / f"u{clip}-{i:02}.png") as image:
            frames.paste(image.resize((640, 360)), (i % 10 * 640, i // 10 * 360))
    frames.save(out / f"{'take' if timing else 'motion'}{clip}.jpg", quality=93)
    control = clip-1 if clip<16 else (clip-16)*2+1
    if capture and (clip%2 or clip>=16) and (out / f"motion{clip}.jpg").read_bytes() == (out / f"motion{control}.jpg").read_bytes():
        raise ValueError(f"Identical renders: {clip}")
    if timing and (out / f"take{clip}.jpg").read_bytes() == (out / f"take{clip-1}.jpg").read_bytes():
        raise ValueError(f"Both takes for clip {clip} are identical")
template = Path(__file__).with_suffix(".html").read_text()
(out / "motion.html").write_text(template.replace("/*CLIPS*/", json.dumps(clips))
    .replace("/*RIG*/",json.dumps(rig)).replace("/*TIMING*/",json.dumps(timing))
    .replace("/*CAPTURE*/",json.dumps(capture)).replace("/*HYBRID*/",json.dumps(hybrid)))
