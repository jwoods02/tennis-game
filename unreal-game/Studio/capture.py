"""Record the regular game with the same controls in both cameras."""

import fcntl
import json
import re
import subprocess
from datetime import datetime
from pathlib import Path

GAME = Path(__file__).resolve().parents[1]
FILMS = GAME / "Saved/Film"
INDEX = GAME / "Saved/TennisStudio/game.json"
SWINGS = ("1.6:0:0,0.55:0:-1,0.1:0:0:Gamepad_FaceButton_Bottom,2.05:0:0,"
          "1.25:0:1,0.75:0:0,0.1:0:0:Gamepad_FaceButton_Bottom,2.6:0:0")


def record(name, *flags):
    if not (FILMS / f"{name}.mp4").exists():
        subprocess.run(["./launch.command", "film", name, *flags], cwd=GAME, check=True)
    log = (FILMS / f"{name}.log").read_text(errors="replace")
    if "Rally: pawn SandboxCharacter_CMC_C" not in log:
        raise RuntimeError("Expected the Game Animation Sample character")
    if "-NoFeed" in flags:
        return name
    result = {"film": name}
    events = re.findall(r"\[\s*(\d+)\]LogTemp: Display: Rally: (.+)", log)

    # The recorder skips the first 120 ticks and numbers the first screenshot 1.
    def frame(prefix, after=-1):
        for n, line in events:
            if int(n) - 121 > after and line.startswith(prefix):
                return int(n) - 121
        raise RuntimeError(f"No {prefix} after frame {after} in {name}. Check the gameplay log.")

    for index, side in enumerate(("Backhand", "Forehand"), 1):
        marker = re.search(rf"Rally: {side} /Game/Tennis/Strokes/{side}, contact at ([\d.]+)", log)
        if not marker:
            raise RuntimeError(f"Missing game {side}")
        feed = frame(f"feed {index} ")
        swing = frame(f"{side} swing,", feed)
        contact = frame("hit,", swing)
        if not (60 <= contact <= 300 if side == "Backhand" else 350 <= contact <= 539):
            raise RuntimeError(f"The {side} hit falls outside the Studio excerpt. Check {name}.")
        result[side] = dict(feed=feed, swing=swing, bounce=frame("bounce at", feed),
                            contact=contact, assetContact=float(marker[1]))
    return result


def capture(prefix):
    if (FILMS / "Frames").exists():
        raise SystemExit("Another film may be recording. Check Saved/Film/Frames first.")
    game = {"commit": subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], cwd=GAME, text=True).strip()}
    for camera in ("Close", "Match"):
        flags = ["-Close"] if camera == "Close" else []
        game[camera] = record(f"{prefix}-Swings{camera}", *flags, "-Stick=" + SWINGS)
        game["Movement" + camera] = record(f"{prefix}-Movement{camera}", *flags, "-NoFeed")
    temp = INDEX.with_suffix(".tmp")
    temp.write_text(json.dumps(game, indent=2) + "\n")
    temp.replace(INDEX)
    print("Current game recorded. Reload Tennis Studio.")


if __name__ == "__main__":
    INDEX.parent.mkdir(parents=True, exist_ok=True)
    with (INDEX.parent / "capture.lock").open("w") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise SystemExit("Studio is already recording the game.")
        capture(datetime.now().strftime("Game-%Y%m%d-%H%M%S"))
