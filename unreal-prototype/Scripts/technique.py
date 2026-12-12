"""Run with uv run --with pillow Scripts/technique.py [video folder] after launch.command technique."""
import json
import re
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
rig = "--rig" in sys.argv
out = root / ("Saved/Rig" if rig else "Saved/Technique")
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
sheet.save(out / "contacts.jpg", quality=91)
if "--references" in sys.argv:
    sys.exit()
log = (out / "capture.log").read_text()
if rig:
    errors = re.findall(r"Rig palm \d error ([\d.]+)", log)
    if len(errors) != 8 or max(map(float, errors)) > 1:
        raise ValueError(f"Check palm targets at contact: {errors}")
    for i in range(0, 8, 2):
        def trace(index):
            return re.findall(rf"Technique {index} (\d+: hip .*?)$", log, re.MULTILINE)
        if len(trace(i)) != 60 or trace(i) != trace(i+1):
            raise ValueError(f"Different simulation inputs for pair {i//2}")
for clip in range(8):
    rows = re.findall(rf"Technique {clip} 30: .*gap ([\d.]+) pace ([\d.]+)", log)
    if not rows or float(rows[-1][0]) > 5 or float(rows[-1][1]) == 0:
        raise ValueError(f"Check contact in Unreal clip {clip}: {rows}")
    frames = Image.new("RGB", (6400, 2160))
    for i in range(60):
        with Image.open(out / f"u{clip}-{i:02}.png") as image:
            frames.paste(image.resize((640, 360)), (i % 10 * 640, i // 10 * 360))
    frames.save(out / f"motion{clip}.jpg", quality=93)
template = Path(__file__).with_suffix(".html").read_text()
(out / "motion.html").write_text(template.replace("/*CLIPS*/", json.dumps(clips)).replace("/*RIG*/",json.dumps(rig)))
