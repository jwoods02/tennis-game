"""Run with uv run --with pillow Scripts/technique.py [video folder] after launch.command technique."""
import json
import re
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
out = root / "Saved/Technique"
out.mkdir(parents=True, exist_ok=True)
folder = Path(sys.argv[1]).expanduser() if len(sys.argv) > 1 else Path.home() / "Downloads"
shots = [
    ("Djokovic", "Backhand", [69.43, 86.78, 100.90, 411.12, 426.73, 434.18, 449.27, 454.04, 456.58]),
    ("Djokovic", "Forehand", [63.92, 66.82, 78.89, 81.47, 91.98, 106.44, 413.57, 461.50]),
    ("Federer", "Backhand", [64.29, 80.71, 83.80, 89.40, 92.43, 94.93, 106.68]),
    ("Federer", "Forehand", [61.37, 67.15, 86.52, 100.95, 103.87, 109.14]),
]
clips = []
sheet = Image.new("RGB", (5*256, 6*144))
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
        clips.append(dict(player=player, wing=wing, time=t, name=name))
sheet.save(out / "contacts.jpg", quality=91)
if "--references" in sys.argv:
    sys.exit()
log = (out / "capture.log").read_text()
for clip in range(8):
    rows = re.findall(rf"Technique {clip} 30: .*gap ([\d.]+) pace ([\d.]+)", log)
    if not rows or float(rows[-1][0]) > 5 or float(rows[-1][1]) == 0:
        raise ValueError(f"Check contact in Unreal clip {clip}: {rows}")
    frames = Image.new("RGB", (6400, 2160))
    for i in range(60):
        with Image.open(out / f"u{clip}-{i:02}.png") as image:
            frames.paste(image.resize((640, 360)), (i % 10 * 640, i // 10 * 360))
    frames.save(out / f"u{clip}.jpg", quality=93)
template = Path(__file__).with_suffix(".html").read_text()
(out / "index.html").write_text(template.replace("/*CLIPS*/", json.dumps(clips)))
