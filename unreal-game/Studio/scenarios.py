"""The launcher, Studio and repeatable on-court checks share these inputs."""
import sys
from configparser import ConfigParser
from pathlib import Path


def configured(section, names):
    config = ConfigParser(interpolation=None)
    config.read(Path(__file__).resolve().parents[1] / "Config/DefaultGame.ini")
    return {name: config[section][name] for name in names}


def game_strokes():
    return configured("Tennis.Strokes", ("Forehand", "Backhand"))


def footwork_study():
    return configured("Tennis.FootworkStudy", ("Ready", "Split", "Left", "Right"))


DRILL = "/Game/Generated/StrokeStudio/Forehand/A_4F4_"
CAMERAS = ("Close", "Match")
ANGLES = ("Side", "Front", "Overhead")

# Stick holds: seconds:forward:right[:keys]. The game owns the start position and ball feeds.
INPUTS = {
    "movement": ("1:0:0,1.3:0:1,1.3:0:-1,0.9:0:0,0.6:0:0.5,0.6:0:0,1:-1:0,1:1:0,1:0:0,"
                 "0.1:0:0:Gamepad_RightThumbstick,1.3:0:1,1.3:0:-1,1:0:0,"
                 "1.5:0:-1:Gamepad_LeftShoulder,1.5:0:1:Gamepad_LeftShoulder,1.3:0:0"),
    "swings": ("1.45:0:0,0.34:0:-1,0.1:0:0:Gamepad_FaceButton_Bottom,2.11:0:0,"
               "1.22:0:1,0.70:0:0,0.1:0:0:Gamepad_FaceButton_Bottom,2.98:0:0"),
    "centred": "1.35:0:0,0.1:0:0:SpaceBar,2.45:0:0,0.1:0:0:V,1.45:0:0,0.1:0:0:Gamepad_FaceButton_Bottom,2.45:0:0",
    "input": "1.36:0:0,0.08:0:1,0.16:0:1:SpaceBar,1.06:0:0,0.65:0:-1,2.79:0:0,0.1:0:0:Gamepad_FaceButton_Bottom,1.8:0:0",
}

MOVES = [
    ("idle", "Standing idle", 0, 59, 31, [], "Stick released",
     "The starting pose with a racket in the right hand. The player stands upright between movements. A two-handed tennis ready stance is still missing."),
    ("lateral", "Side steps", 40, 269, 124, [(60, "Right"), (138, "Reverse"), (216, "Release")], "Right, left, stop",
     "The player keeps facing the net, moves right, reverses to the left and slows to a stop when the stick is released."),
    ("adjust", "Short adjustment", 240, 341, 295, [(270, "Right"), (306, "Release")], "Small move right",
     "A short push right at one third stick deflection, then release. Watch how much ground the player covers before the feet settle."),
    ("retreat", "Retreat & advance", 315, 521, 384, [(342, "Back"), (402, "Forward"), (462, "Release")], "Back, forward, stop",
     "The player backs away from the baseline for a second, then steps forward while staying square to the net."),
    ("run", "Run & turn", 506, 743, 593, [(528, "Right"), (606, "Reverse"), (684, "Release")], "Turn to run",
     "Free turning is switched on. The torso turns towards the run, then the player brakes and changes direction."),
    ("sprint", "Sprint & brake", 711, 1001, 817, [(744, "Sprint left"), (834, "Reverse"), (924, "Release")], "Sprint left, then right",
     "With sprint held, the player runs left and cuts back right. Watch the extra distance needed to stop at speed."),
]


def play_flags(kind, camera, path=""):
    flags = ["-Close"] if camera == "Close" else []
    if kind in ("centred", "input"):
        flags += ["-ForehandDrill", "-Forehand=" + path, "-Backhand=None"]
    elif kind == "movement":
        flags += ["-NoFeed"]
    elif kind == "footwork":
        flags += ["-Footwork"]
    return flags


def film_flags(kind, camera, path="", duration=None):
    if kind == "isolated":
        return ["-StudioPreview=" + path, "-StudioAngle=" + camera, "-NoFeed", "-FilmSettle=12",
                f"-Stick={duration}:0:0"]
    flags = play_flags(kind, camera, path)
    if kind == "footwork":
        kind = "swings"
    if kind == "swings":
        flags += ["-StrokeTrace"]
    if kind in ("centred", "input"):
        flags += ["-FilmSettle=0", "-StrokeTrace"]
    return [*flags, "-Stick=" + INPUTS[kind]]


def expected_frames(flags):
    stick = next(f[7:] for f in flags if f.startswith("-Stick="))
    return sum(float(hold.split(":")[0]) for hold in stick.split(",")) * 60


def excerpts(kind, camera):
    if kind == "footwork":
        steps = footwork_study()

        def move(action, title, start, end, poster, detail, wing=None):
            return dict(id=steps[action], key=camera, scenario=title, camera=camera, start=start, end=end,
                        poster=poster, detail=detail, wing=wing)

        return [
            move("Ready", "Ready between feeds", 0, 100, 35, "Watch the weight shift and two-handed racket carry."),
            move("Split", "Split into the first step", 58, 119, 86, "Watch the hop as the machine feeds, then the push left."),
            move("Left", "Step left to the backhand", 60, 300, 100,
                 "Step left, hit a backhand and recover to the right.", "Backhand"),
            move("Right", "Recover to the forehand", 217, 539, 277,
                 "Recover across the baseline, settle and step into the forehand.", "Forehand"),
        ]
    if kind == "movement":
        return [dict(id=key, key=camera, scenario=scenario, camera=camera, start=start, end=end,
                     poster=poster, markers=markers, title=title, detail=description)
                for key, title, start, end, poster, markers, scenario, description in MOVES]
    if kind == "swings":
        return [dict(id="Forehand", key=camera, scenario="Wide ball to the right", camera=camera,
                     start=310, end=539, detail="Move right for the third feed and release the stick before swinging."),
                dict(id="Backhand", key=camera, scenario="Ball to the left", camera=camera,
                     start=60, end=300, detail="Step left to meet the second feed, release the stick and return down the middle.")]
    if kind == "centred":
        return [dict(key="close", scenario="Centred feed", camera="Close", start=234, end=479,
                     detail="Stick centred, early press on the second feed."),
                dict(key="match", scenario="Centred feed", camera="Match", start=0, end=233,
                     detail="Stick centred, early press on the first feed.")]
    if kind == "input":
        return [dict(key="move", scenario="Moving entry", camera="Close", start=0, end=255,
                     detail="Step right through the press, release, then hold left at F160.", markers=[(160, "Left input")]),
                dict(key="late", scenario="Late press", camera="Close", start=256, end=479,
                     detail="Press at the bounce on the second feed. Watch how much of the preparation survives.")]
    return [dict(key=camera, scenario="Isolated", camera=camera, start=0,
                 detail="The full Unreal animation at normal speed, without the ball, movement blends or shot timing.")]


if __name__ == "__main__":
    kind, path = sys.argv[1:]
    if kind == "forehand":
        print(game_strokes()["Forehand"])
        sys.exit()
    if kind == "stick":
        print("-Stick=" + INPUTS["movement"])
        sys.exit()
    camera = "Close" if kind == "input" else "Match"
    flags = play_flags("centred", camera, path) if kind == "play" else film_flags(kind, camera, path)
    print(*flags, sep="\n")
