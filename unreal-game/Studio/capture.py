"""Resolve saved Unreal assets into repeatable recordings and keep their provenance."""
import fcntl
import hashlib
import json
import re
import subprocess
from contextlib import contextmanager
from datetime import datetime, timezone
from functools import lru_cache
from pathlib import Path

from scenarios import ANGLES, CAMERAS, DRILL, excerpts, expected_frames, film_flags, footwork_study, game_strokes

GAME = Path(__file__).resolve().parents[1]
FILMS = GAME / "Saved/Film"
STUDIO = GAME / "Saved/TennisStudio"
INDEX = STUDIO / "animations.json"
RECORDINGS = STUDIO / "recordings.json"


def read(path):
    return json.loads(path.read_text()) if path.is_file() else {}


def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()[:16]


@lru_cache(maxsize=8192)
def file_digest(path, stamp):
    return hashlib.sha256(path.read_bytes()).hexdigest()[:16]


def revision(path):
    if not path.is_file():
        return None
    stat = path.stat()
    return file_digest(path, (stat.st_mtime_ns, stat.st_ctime_ns, stat.st_size))


def package(path):
    if not re.fullmatch(r"/Game/(Tennis|Generated/StrokeStudio)/[\w/]+", path):
        raise ValueError("Invalid tennis asset path")
    return GAME / "Content" / (path[6:] + ".uasset")


def game_files():
    paths = [GAME / "Rally.uproject", GAME / "launch.command"]
    for folder in ("Source/Rally", "Config", "Content/Academy"):
        paths.extend(sorted(p for p in (GAME / folder).rglob("*") if p.is_file()))
    return {str(p.relative_to(GAME)): revision(p) for p in paths}


def build():
    return digest(game_files())


def assets():
    index = read(INDEX)
    rows = [row for row in index.get("assets", []) if not row["path"].startswith("/Game/Generated/Takes/")]
    for row in rows:
        row["fileRevision"] = revision(package(row["path"]))
        row["changed"] = row["revision"] != row["fileRevision"]
    return rows, index.get("updated")


def plans(rows):
    strokes = game_strokes()

    def plan(kind, camera, asset=None):
        path = asset["path"] if asset else ""
        slot = f"{kind}:{camera}:{path}"
        flags = film_flags(kind, camera, path, asset and asset["duration"])
        views = excerpts(kind, camera)
        paths = [path] if path else []
        if kind in ("swings", "footwork"):
            paths.extend(strokes.values())
        if kind == "footwork":
            paths.extend(v["id"] for v in views)
        relevant = [by_path[p] for p in paths if p in by_path]
        blocked = len(relevant) != len(paths) or any(row["changed"] for row in relevant)
        return slot, dict(slot=slot, kind=kind, camera=camera, path=path, flags=flags, views=views,
                          scenarioRevision=digest([flags, views]), blocked=blocked,
                          assets={a["path"]: a.get("fileRevision", a["revision"]) for a in relevant})

    by_path = {a["path"]: a for a in rows}
    result = dict(plan(kind, camera) for camera in CAMERAS for kind in ("swings", "movement"))
    if any(path in by_path for path in footwork_study().values()):
        result.update(plan("footwork", camera) for camera in CAMERAS)
    for asset in rows:
        if not asset["compatible"] or asset["duration"] <= 0:
            continue
        if asset["labels"].get("Wing") == "Forehand" and asset["contact"]:
            result.update([plan("centred", "Match", asset), plan("input", "Close", asset)])
        result.update(plan("isolated", angle, asset) for angle in ANGLES)
    return result


def inspect_log(name, plan, rows):
    log = (FILMS / f"{name}.log").read_text(errors="replace")
    if "Rally: pawn SandboxCharacter_CMC_C" not in log:
        raise ValueError("Expected the Game Animation Sample character")
    kind = plan["kind"]
    settle = 0 if kind in ("centred", "input") else 120
    events = [(int(n) - settle - 1, line) for n, line in
              re.findall(r"\[\s*(\d+)\]LogTemp: Display: Rally: (.+)", log)]
    by_path = {a["path"]: a for a in rows}
    views = []
    strokes = game_strokes()
    steps = {path: name for name, path in footwork_study().items()} if kind == "footwork" else {}
    moves = [(frame, line.removeprefix("footwork ").partition(".")[0])
             for frame, line in events if line.startswith("footwork ")]
    for spec in plan["views"]:
        view = dict(spec)
        views.append(view)
        if kind == "movement":
            continue
        side = spec["wing"] if kind == "footwork" else spec.get("id", "Forehand")
        path = spec["id"] if kind == "footwork" else plan["path"] or strokes[side]
        asset = by_path[path]
        view.update(animation=path, sequence=asset["sequence"], assetContact=asset["contact"])
        if kind == "footwork":
            view["markers"] = [[frame, steps[step]] for frame, step in moves
                               if spec["start"] <= frame <= spec["end"] and step in steps]
            start = spec["start"] or -settle
            if not any(step == path and start <= frame <= spec["end"] for frame, step in moves):
                raise ValueError(f"Unreal did not play {path} during {spec['scenario']}")
            if not side:
                view["markers"].extend([frame, "Feed"] for frame, line in events
                                       if spec["start"] <= frame <= spec["end"] and line.startswith("feed "))
                continue
            path = view["stroke"] = strokes[side]
        if kind == "isolated":
            if f"Rally: isolated {path}." not in log:
                raise ValueError("Unreal did not play the requested animation")
            if asset["contact"] is not None:
                frame = round(asset["contact"] * 60)
                view.update(contact=frame, markers=[[frame, "Contact"]], poster=max(0, frame - 10))
            continue
        marker = re.search(rf"Rally: {side} {re.escape(path)}, contact at ([\d.]+)", log)
        if not marker:
            raise ValueError(f"Unreal did not load {path} with a Contact marker")
        view["assetContact"] = float(marker[1])
        markers = list(view.get("markers", []))
        for frame, line in events:
            if not spec["start"] <= frame <= spec["end"]:
                continue
            if line.startswith("feed "):
                markers.append([frame, "Feed"])
            elif line.startswith(f"{side} swing,"):
                markers.append([frame, "Swing"])
            elif line.startswith(("Forehand swing,", "Backhand swing,")):
                raise ValueError(f"Expected a {side.lower()} in {name} · {spec['scenario']}")
            elif line.startswith("bounce at") and any(m[1] == "Feed" for m in markers):
                markers.append([frame, "Return bounce" if "contact" in view else "Bounce"])
            elif line.startswith(("hit,", "miss,")):
                if not any(m[1] == "Swing" for m in markers):
                    raise ValueError(f"Missing {side.lower()} swing in {name} · {spec['scenario']}")
                gap = re.search(r"live ball ([\d.]+) cm", line)
                view.update(contact=frame, poster=spec.get("poster", frame - 16), outcome=line.split(",")[0],
                            gap=float(gap[1]) if gap else None)
                markers.append([frame, "Contact" if view["outcome"] == "hit" else "Miss"])
        if not any(m[1] == "Feed" for m in markers):
            raise ValueError(f"Missing feed in {name} · {spec['scenario']}")
        if "contact" not in view:
            view["outcome"] = "No hit decision"
        view["markers"] = markers
    return views


def legacy(plan, rows, game):
    """Match older footage by logged package; it predates content fingerprints."""
    kind, camera, path = plan["kind"], plan["camera"], plan["path"]
    if kind == "swings":
        name = game.get(camera, {}).get("film")
    elif kind == "movement":
        name = game.get("Movement" + camera)
    elif kind in ("centred", "input") and path.startswith(DRILL):
        name = "4F4-" + path[len(DRILL):] + ("-input" if kind == "input" else "")
    else:
        return
    if not name or not (FILMS / f"{name}.mp4").is_file():
        return
    try:
        return dict(film=name, views=inspect_log(name, plan, rows),
                    commit=game.get("commit") if not path else None)
    except (OSError, KeyError, ValueError):
        return


def changed_files(before, after):
    return sorted(path for path in before.keys() | after.keys() if before.get(path) != after.get(path))


def check_recording(record, plan, version, current, files, builds):
    changes = {}
    if isinstance(record.get("assets"), dict):
        paths = changed_files(record["assets"], plan["assets"])
        if paths:
            names = ", ".join(path.split("/")[-1] for path in paths)
            changes["Animation file changed"] = f"{names}. The saved package differs. A metadata edit can also change the file."
    if plan["blocked"]:
        changes["Sync needed"] = "An animation is missing or differs from the Unreal index. Sync Unreal to refresh its details."
    scenario_changed = record.get("scenarioRevision") and record["scenarioRevision"] != plan["scenarioRevision"]
    same_inputs = record.get("flags") == plan["flags"]
    if scenario_changed and not same_inputs:
        changes["Scenario changed"] = "The recording settings differ from this test."
    record["stale"] = bool(changes)
    if scenario_changed and same_inputs:
        changes["View details changed"] = "The recorded views differ, but the game launch options and inputs match."
    if record.get("build") and record["build"] != current:
        previous = builds.get(record["build"])
        paths = changed_files(previous, files) if previous else []
        detail = ", ".join(paths) + "." if paths else "Rally code, config, launcher, project or court files differ."
        record["gameNote"] = detail + " The effect on this motion is unknown."
    if record.get("version") and record["version"] != version:
        changes["Film timestamp changed"] = "The movie’s modification time differs. Studio has not compared its frames."
    if not isinstance(record.get("assets"), dict) or not all(record.get(k) for k in ("build", "scenarioRevision", "version")):
        changes["Unverified recording"] = "Recording data is incomplete. Studio cannot confirm whether all inputs still match."
    record["changes"] = changes


def playback():
    rows, updated = assets()
    saved, game = read(RECORDINGS), read(STUDIO / "game.json")
    files = game_files()
    current = digest(files)
    builds = read(STUDIO / "builds.json")
    previews = []
    for slot, plan in plans(rows).items():
        record = saved.get(slot)
        if record and plan["kind"] in ("swings", "footwork") and record.get("assets", {}).keys() != plan["assets"].keys():
            record = None
        if not record:
            record = legacy(plan, rows, game)
        if record:
            movie = FILMS / (record["film"] + ".mp4")
            if not movie.is_file():
                record = None
        if record:
            stat = movie.stat()
            record["recorded"] = record.get("recorded") or datetime.fromtimestamp(stat.st_mtime, timezone.utc).isoformat()
            check_recording(record, plan, str(stat.st_mtime_ns), current, files, builds)
        previews.append(dict(slot=slot, kind=plan["kind"], path=plan["path"], views=plan["views"],
                             blocked=plan["blocked"], record=record))
    takes = [a["path"] for a in rows if re.fullmatch(DRILL + r"v\d+", a["path"]) and not a["changed"]]
    drill = max(takes, key=lambda p: int(p[len(DRILL) + 1:]), default=None)
    strokes = game_strokes()
    return dict(assets=rows, updated=updated, drill=drill or strokes["Forehand"], game=strokes, previews=previews)


def recorder_busy():
    for path, lock in ((STUDIO / "capture.lock", fcntl.flock), (FILMS / "film.lock", fcntl.lockf)):
        if path.exists():
            with path.open("rb") as file:
                try:
                    lock(file, fcntl.LOCK_SH | fcntl.LOCK_NB)
                except (BlockingIOError, PermissionError):
                    return True
    return False


@contextmanager
def exclusive():
    STUDIO.mkdir(parents=True, exist_ok=True)
    with (STUDIO / "capture.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise RuntimeError("Studio is busy. Try again when the current task finishes.") from None
        yield


def launch(*args):
    with (STUDIO / "launch.log").open("w") as console:
        result = subprocess.run(["./launch.command", *args], cwd=GAME, stdout=console, stderr=subprocess.STDOUT)
    if result.returncode == 75 and args[0] == "film":
        raise RuntimeError("Another film is recording. Try again when it finishes.")
    if result.returncode:
        raise RuntimeError(f"Unreal {args[0]} failed. See Saved/TennisStudio/launch.log.")


def sync():
    before = revision(INDEX)
    launch("index")
    if not INDEX.exists() or revision(INDEX) == before:
        raise RuntimeError("Unreal did not publish the library. See Saved/TennisStudio/index.log.")


def verify(plan):
    if plan["blocked"] or any(revision(package(p)) != rev for p, rev in plan["assets"].items()):
        raise ValueError("Saved animations changed. Sync Unreal before recording.")


def check_preview(log, frames):
    poses = re.findall(r"PreviewPose: (\d+),([\d.]+),([\d.]+),", log)
    if [int(frame) for frame, _, _ in poses] != list(range(frames)):
        raise ValueError("Missing isolated pose samples. Check the Unreal film log.")
    for frame, distance, angle in poses:
        if float(distance) > .5 or float(angle) > .5:
            raise ValueError(f"Preview root differs from the animation at F{frame}: {distance} cm, {angle}°.")


def record(plan, rows):
    verify(plan)
    current = build()
    commit = subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], cwd=GAME, text=True).strip()
    name = datetime.now().strftime("Studio-%Y%m%d-%H%M%S-%f-") + plan["kind"] + "-" + plan["camera"]
    launch("film", name, *plan["flags"])
    verify(plan)
    if current != build():
        raise ValueError("The game changed while recording. Please record again.")
    views = inspect_log(name, plan, rows)
    movie = FILMS / (name + ".mp4")
    stream = json.loads(subprocess.check_output([
        "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
        "stream=avg_frame_rate,nb_frames", "-of", "json", movie]))["streams"][0]
    frames = int(stream["nb_frames"])
    expected = expected_frames(plan["flags"])
    if stream["avg_frame_rate"] != "60/1" or abs(frames - expected) >= 1:
        raise ValueError(f"Incomplete recording: {name}")
    if plan["kind"] == "isolated":
        check_preview(movie.with_suffix(".log").read_text(errors="replace"), frames)
    return dict(film=name, version=str(movie.stat().st_mtime_ns), views=views, frames=frames,
                assets=plan["assets"], flags=plan["flags"], scenarioRevision=plan["scenarioRevision"],
                build=current, commit=commit, recorded=datetime.now(timezone.utc).isoformat())


def update(path, entries):
    temp = path.with_suffix(".tmp")
    temp.write_text(json.dumps({**read(path), **entries}, indent=2) + "\n")
    temp.replace(path)


def publish(updates):
    files = game_files()
    update(STUDIO / "builds.json", {digest(files): files})
    update(RECORDINGS, updates)


if __name__ == "__main__":
    with exclusive():
        print("Reading saved Unreal animations…", flush=True)
        sync()
        rows, _ = assets()
        updates = {}
        for slot, plan in plans(rows).items():
            if plan["kind"] in ("swings", "movement"):
                print("Recording", plan["kind"], plan["camera"], flush=True)
                updates[slot] = record(plan, rows)
        publish(updates)
        print("Current game recorded. Reload Tennis Studio.")
