"""Local film review. Only the browser writes the review file."""

import argparse
import json
import mimetypes
import re
import subprocess
import threading
import webbrowser
from fractions import Fraction
from functools import lru_cache
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote, urlsplit
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parent
SAVED = ROOT.parent / "Saved"
FILMS = SAVED / "Film"
STUDIO = SAVED / "TennisStudio"
REVIEWS = STUDIO / "reviews.json"
GAME = STUDIO / "game.json"
STATIC = {"index.html", "studio.css", "studio.mjs", "library.mjs", "icons.svg"}
review_lock = threading.Lock()
render_slots = threading.Semaphore(2)


def films():
    return {p.name: p for p in sorted(FILMS.glob("*.mp4"))
            if p.is_file() and not p.is_symlink() and not p.name.startswith(".")}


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
    for name, path in films().items():
        try:
            result[name] = probe(path, path.stat().st_mtime_ns)
        except (subprocess.SubprocessError, IndexError, KeyError, ValueError, ZeroDivisionError):
            print(f"Skipping unreadable or unfinished film: {name}")
    return result


def playback():
    folder = ROOT.parent / "Content/Generated/StrokeStudio/Forehand"
    takes = [p.stem.removeprefix("A_4F4_") for p in folder.glob("A_4F4_v*.uasset")
             if re.fullmatch(r"A_4F4_v\d+", p.stem)]
    drill = max(takes, key=lambda name: int(name[1:]), default=None)
    game = json.loads(GAME.read_text()) if GAME.exists() else None
    if game:
        game["current"] = subprocess.run(
            ["git", "diff", "--quiet", game["commit"], "--", "Source/Rally", "Content/Tennis", "Config"],
            cwd=ROOT.parent).returncode == 0
    return {"game": game, "drill": drill}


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
                return self.send(playback())
            if route == "reviews":
                return self.send(read_reviews())
            if route.startswith("film/"):
                return self.video(films()[route[5:]])
            match = re.fullmatch(r"preview/(\d+)/(\d+)/([^/]+)", route)
            if match:
                first, last, name = match.groups()
                path = films()[name]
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
        if self.path != "/reviews":
            return self.send_error(404)
        try:
            size = int(self.headers.get("Content-Length", 0))
            if not 0 < size <= 8 * 1024 * 1024:
                return self.send_error(413)
            revision = save_reviews(json.loads(self.rfile.read(size)))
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
