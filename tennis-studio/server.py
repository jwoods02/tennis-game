"""Local animation library, predefined Unreal captures and frame notes."""

import argparse
import json
import mimetypes
import re
import subprocess
import sys
import threading
import time
import webbrowser
from fractions import Fraction
from functools import lru_cache
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote, urlsplit
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / "unreal-game/Studio"))

import capture
from capture import FILMS, STUDIO
from scenarios import expected_frames, play_flags

REVIEWS = STUDIO / "reviews.json"
STATIC = {"index.html", "studio.css", "studio.mjs", "library.mjs", "icons.svg"}
review_lock = threading.Lock()
render_slots = threading.Semaphore(2)
job_lock = threading.Lock()
job = {"running": False}


def films():
    return {p.name: p for p in sorted(FILMS.glob("*.mp4"))
            if p.is_file() and not p.is_symlink() and not p.name.startswith(".")}


def film_path(name):
    path = FILMS / name
    if (name != path.name or name.startswith(".") or path.suffix != ".mp4" or
            not path.is_file() or path.is_symlink()):
        raise FileNotFoundError
    return path


@lru_cache(maxsize=512)
def probe(path, modified):
    result = subprocess.check_output([
        "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
        "stream=avg_frame_rate,nb_frames,duration", "-of", "json", str(path)
    ], timeout=10)
    stream = json.loads(result)["streams"][0]
    fps = float(Fraction(stream["avg_frame_rate"]))
    frames = int(stream["nb_frames"]) if "nb_frames" in stream else round(float(stream["duration"]) * fps)
    if not frames or not fps:
        raise ValueError("Empty film")
    return {"fps": fps, "frames": frames, "version": str(modified)}


def library():
    result = {}
    saved = {r["film"] + ".mp4": r for r in capture.read(capture.RECORDINGS).values()}
    for name, path in films().items():
        try:
            modified = path.stat().st_mtime_ns
            row = saved.get(name)
            if row and row["version"] == str(modified):
                result[name] = dict(fps=60, frames=row["frames"], version=row["version"])
            else:
                result[name] = probe(path, modified)
        except (OSError, subprocess.SubprocessError, IndexError, KeyError, ValueError, ZeroDivisionError):
            print(f"Skipping unreadable or unfinished film: {name}")
    return result


def generation():
    return ":".join(str(p.stat().st_mtime_ns) if p.exists() else "0" for p in (capture.INDEX, capture.RECORDINGS))


def status():
    with job_lock:
        if not job["running"] and capture.recorder_busy():
            return dict(running=True, action="external", generation=generation())
        state = dict(job, generation=generation())
    if state["running"] and state.get("frames"):
        state["completed"] = sum(1 for _ in (FILMS / "Frames").glob("Frame*.png"))
    return state


def run_job(action, selected, rows):
    error = None
    try:
        with capture.exclusive():
            if action == "sync":
                capture.sync()
            elif action == "play":
                plan = selected[0]
                capture.verify(plan)
                capture.launch("play", *play_flags(plan["kind"], plan["camera"], plan["path"]))
            else:
                for i, plan in enumerate(selected, 1):
                    names = dict(swings="Mixed feeds", movement="Movement", footwork="Footwork study", input="Moving entry & late press",
                                 centred="Centred feed · Match & Close", isolated="Isolated")
                    label = names[plan["kind"]]
                    if plan["kind"] != "centred":
                        label += " · " + plan["camera"]
                    with job_lock:
                        job.update(index=i, slot=plan["slot"], label=label, frames=round(expected_frames(plan["flags"])))
                    capture.publish({plan["slot"]: capture.record(plan, rows)})
    except Exception as exc:
        error = str(exc)
    finally:
        with job_lock:
            job.update(running=False, error=error)


def start(data):
    if not isinstance(data, dict) or data.get("action") not in ("sync", "record", "play", "missing"):
        raise ValueError("Unknown Studio action")
    action = data["action"]
    rows, _ = capture.assets()
    selected = []
    if action != "sync":
        choices = capture.plans(rows)
        slot = data.get("slot")
        if not isinstance(slot, str) or slot not in choices:
            raise ValueError("Choose a recording from the library")
        plan = choices[slot]
        selected = [plan]
        if action == "play":
            if plan["kind"] == "isolated" or data.get("camera") not in [v["camera"] for v in plan["views"]]:
                raise ValueError("Choose a gameplay view")
            plan["camera"] = data["camera"]
        if action == "missing":
            if not plan["path"]:
                raise ValueError("Choose an animation")
            saved = capture.playback()
            selected = [choices[p["slot"]] for p in saved["previews"] if not p["record"] and
                        (p["path"] == plan["path"] or any(saved["game"].get(v.get("id"), v.get("id")) == plan["path"]
                                                          for v in p["views"]))]
            if not selected:
                raise ValueError("No missing recordings")
        for item in selected:
            capture.verify(item)
    with job_lock:
        if job["running"] or capture.recorder_busy():
            return None
        job.clear()
        job.update(running=True, id=str(time.time_ns()), action=action, total=len(selected), index=1,
                   slot=selected[0]["slot"] if selected else None)
        threading.Thread(target=run_job, args=(action, selected, rows)).start()
        return dict(job)


@lru_cache(maxsize=256)
def preview(path, modified, first, last):
    info = probe(path, modified)
    if not 0 <= first <= last < info["frames"]:
        raise ValueError("Frame outside film")
    count = 1 if first == last else 12
    step = (last + 1 - first) / info["fps"] / count
    filters = "scale=192:108:force_original_aspect_ratio=increase,crop=192:108"
    if count > 1:
        filters = f"fps={1 / step},{filters},tile={count}x1"
    with render_slots:
        return subprocess.check_output([
            "ffmpeg", "-loglevel", "error", "-threads", "2", "-ss", str(first / info["fps"]),
            "-i", str(path), "-an", "-vf", filters, "-frames:v", "1", "-q:v", "3",
            "-f", "image2pipe", "-vcodec", "mjpeg", "-"
        ], timeout=25)


def read_reviews():
    if not REVIEWS.exists():
        return {"revision": 0, "notes": []}
    return json.loads(REVIEWS.read_text())


def save_reviews(data):
    if not isinstance(data, dict) or not isinstance(data.get("notes"), list):
        raise ValueError("Invalid review file")
    with review_lock:
        current = read_reviews()
        if data.get("revision") != current["revision"]:
            return None
        data["revision"] += 1
        STUDIO.mkdir(parents=True, exist_ok=True)
        temp = REVIEWS.with_suffix(".tmp")
        temp.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n")
        temp.replace(REVIEWS)
        return data["revision"]


def byte_range(header, size):
    if header is None:
        return 0, size - 1
    match = re.fullmatch(r"bytes=(\d*)-(\d*)", header)
    if not match or not any(match.groups()):
        raise ValueError("Invalid range")
    first, last = match.groups()
    start = int(first) if first else max(0, size - int(last))
    end = min(size - 1, int(last)) if first and last else size - 1
    if start > end:
        raise ValueError("Range outside film")
    return start, end


class Studio(BaseHTTPRequestHandler):
    def log_request(self, code="-", size="-"):
        if int(code) >= 400:
            super().log_request(code, size)

    def allowed(self):
        host = f"127.0.0.1:{self.server.server_port}"
        return self.headers.get("Host") == host and self.headers.get("Origin", f"http://{host}") == f"http://{host}"

    def send(self, body, mime="application/json", cache="no-store"):
        if not isinstance(body, bytes):
            body = json.dumps(body).encode()
        self.send_response(200)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", cache)
        self.send_header("Content-Security-Policy", "default-src 'self'; style-src 'self' 'unsafe-inline'; object-src 'none'; frame-ancestors 'none'")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def video(self, path):
        size = path.stat().st_size
        header = self.headers.get("Range")
        try:
            first, last = byte_range(header, size)
        except ValueError:
            self.send_response(HTTPStatus.REQUESTED_RANGE_NOT_SATISFIABLE)
            self.send_header("Content-Range", f"bytes */{size}")
            self.end_headers()
            return
        self.send_response(206 if header else 200)
        self.send_header("Accept-Ranges", "bytes")
        self.send_header("Content-Type", "video/mp4")
        if header:
            self.send_header("Content-Range", f"bytes {first}-{last}/{size}")
        remaining = last - first + 1
        self.send_header("Content-Length", str(remaining))
        self.end_headers()
        if self.command == "HEAD":
            return
        with path.open("rb") as stream:
            stream.seek(first)
            while remaining:
                chunk = stream.read(min(remaining, 256 * 1024))
                if not chunk:
                    break
                self.wfile.write(chunk)
                remaining -= len(chunk)

    def do_GET(self):
        if not self.allowed():
            return self.send_error(403)
        route = unquote(urlsplit(self.path).path[1:]) or "index.html"
        try:
            if route in STATIC:
                mime = "text/javascript" if route.endswith(".mjs") else mimetypes.guess_type(route)[0]
                return self.send((ROOT / route).read_bytes(), mime)
            if route == "studio":
                return self.send({"name": "Baseline Tennis Studio"})
            if route == "library":
                return self.send(library())
            if route == "playback":
                return self.send(capture.playback())
            if route == "job":
                return self.send(status())
            if route == "reviews":
                return self.send(read_reviews())
            if route.startswith("film/"):
                return self.video(film_path(route[5:]))
            match = re.fullmatch(r"preview/(\d+)/(\d+)/([^/]+)", route)
            if match:
                first, last, name = match.groups()
                path = film_path(name)
                image = preview(path, path.stat().st_mtime_ns, int(first), int(last))
                return self.send(image, "image/jpeg", "private, max-age=86400")
            self.send_error(404)
        except (ConnectionResetError, BrokenPipeError):
            pass
        except (FileNotFoundError, KeyError):
            self.send_error(404)
        except (ValueError, subprocess.SubprocessError):
            self.send_error(500)

    do_HEAD = do_GET

    def do_POST(self):
        if not self.allowed() or self.headers.get_content_type() != "application/json":
            return self.send_error(403)
        if self.path not in ("/reviews", "/job"):
            return self.send_error(404)
        try:
            size = int(self.headers.get("Content-Length", 0))
            if not 0 < size <= 8 * 1024 * 1024:
                return self.send_error(413)
            data = json.loads(self.rfile.read(size))
            if self.path == "/job":
                try:
                    task = start(data)
                except ValueError as error:
                    return self.send({"error": str(error)})
                return self.send(task or {"error": "Studio is busy. Wait for the current task to finish."})
            revision = save_reviews(data)
            if revision is None:
                return self.send_error(409)
            self.send({"revision": revision})
        except (ValueError, OSError):
            self.send_error(400)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--open", action="store_true")
    parser.add_argument("--port", type=int, default=8724)
    args = parser.parse_args()
    url = f"http://127.0.0.1:{args.port}"
    if args.open:
        try:
            if json.load(urlopen(url + "/studio", timeout=1)).get("name") == "Baseline Tennis Studio":
                webbrowser.open(url)
                raise SystemExit
        except (OSError, ValueError):
            pass
    with ThreadingHTTPServer(("127.0.0.1", args.port), Studio) as server:
        print(f"Tennis Studio · {url}  (Ctrl+C to stop)", flush=True)
        if args.open:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
