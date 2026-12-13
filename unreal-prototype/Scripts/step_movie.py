"""Make a 60 Hz rear-view footwork study from Unreal's exported rally geometry."""

import argparse
from math import isfinite
from pathlib import Path
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory
from time import monotonic

SCRIPTS = Path(__file__).resolve().parent
SAVED = SCRIPTS.parent / "Saved"
FPS = 60


def replay(value):
    path = Path(value).expanduser()
    if not path.is_absolute() and not path.exists():
        path = SAVED / path
    if path.is_dir() or path.suffix != ".bin":
        path /= "rally.bin"
    if not path.is_file():
        raise ValueError(f"Missing Unreal export {path}. Specify a replay folder or a .bin file.")
    return path.resolve()


def frames(path):
    with path.open("rb") as source:
        header = source.read(12)
    if len(header) != 12:
        raise ValueError(f"Missing mesh header in {path}")
    vertices, indices, parts = struct.unpack("<3I", header)
    size = path.stat().st_size - 12 - vertices*20 - indices*4
    count, remainder = divmod(size, parts*48 + 24)
    if not all((vertices, indices, parts)) or indices % 3 or count < 1 or remainder:
        raise ValueError(f"Incomplete mesh export in {path}")
    return count


def source_frame(value):
    seconds = float(value)
    if not isfinite(seconds * FPS) or seconds < 0:
        raise argparse.ArgumentTypeError("Use a non-negative time in seconds.")
    return round(seconds * FPS)


def selection(args, count):
    if args.at is not None:
        if any(v is not None for v in (args.start, args.end, args.poster)):
            raise ValueError("Use --at alone for a still, or --start/--end with an optional --poster.")
        if args.at >= count:
            raise ValueError(f"The last exported sample is at {(count-1)/FPS:.3f} s.")
        return args.at, args.at+1, args.at

    # ReviewSeconds=N.005 exports one extra boundary sample after the last movie frame.
    duration = count-1 if count > 1 and count % FPS == 1 else count
    first = args.start or 0
    end = args.end if args.end is not None else duration
    if not 0 <= first < end <= count:
        raise ValueError(f"Choose a nonempty range within the shared {duration/FPS:.3f} seconds.")
    poster = args.poster
    if poster is None:
        chase = 472
        poster = chase if not args.single and first <= chase < end else (first+end)//2
    if not first <= poster < end:
        raise ValueError("The poster time must fall inside the clip.")
    return first, end, poster


def output_stem(args, latest, first, end):
    if args.name is not None:
        if Path(args.name).name != args.name or not args.name.strip() or args.name in (".", ".."):
            raise ValueError("Use --name for the filename stem and --out for its directory.")
        return args.name
    source = latest.parent.name if latest.name == "rally.bin" else latest.stem
    name = ("Single-" if args.single else "Footwork-") + source
    if args.at is not None:
        return f"{name}-{first+1:04d}"
    if args.start is not None or args.end is not None:
        return f"{name}-{first+1:04d}-{end:04d}"
    return name


def encode(command, work, movie):
    ffmpeg = ["ffmpeg", "-nostdin", "-v", "error", "-threads", "1", "-filter_threads", "1",
              "-f", "image2pipe", "-vcodec", "pam", "-framerate", str(FPS), "-i"]
    if movie:
        options = ["-an", "-vf", "scale=out_color_matrix=bt709,format=yuv420p", "-colorspace", "bt709",
                   "-color_trc", "bt709", "-color_primaries", "bt709", "-c:v", "libx264", "-threads", "2",
                   "-crf", "15", "-preset", "veryfast", "-g", "12", "-movflags", "+faststart"]
        with subprocess.Popen(command, stdout=subprocess.PIPE) as renderer:
            try:
                subprocess.run(ffmpeg + ["-"] + options + [work/"movie.mp4"],
                               stdin=renderer.stdout, check=True)
            finally:
                renderer.stdout.close()
            if renderer.wait():
                raise ValueError("Incomplete replay, no film saved.")
    else:
        subprocess.run(command, stdout=subprocess.DEVNULL, check=True)
    subprocess.run(ffmpeg + [work/"poster.pam", "-frames:v", "1", "-threads", "1", work/"poster.png"],
                   check=True)


def render(args):
    before = None if args.single else replay(args.before)
    latest = replay(args.latest)
    count = frames(latest)
    if before:
        count = min(count, frames(before))
    first, end, poster = selection(args, count)
    name = output_stem(args, latest, first, end)
    title = args.title or ("Footwork comparison" if before else "Footwork review")
    for tool in ("clang++", "ffmpeg"):
        if not shutil.which(tool):
            raise ValueError(f"{tool} is required. See docs/footwork-reference.md for setup.")
    out = args.out.expanduser().resolve()
    out.mkdir(parents=True, exist_ok=True)
    png = out / (name + ".png")
    film = out / (name + ".mp4") if args.at is None else None
    with TemporaryDirectory(dir=out) as directory:
        work = Path(directory)
        renderer = work / "step_movie"
        subprocess.run(["clang++", "-std=c++17", "-O3", SCRIPTS/"step_movie.cpp", "-framework",
                        "CoreGraphics", "-framework", "CoreText", "-framework", "CoreFoundation",
                        "-o", renderer], check=True)
        command = [renderer, before or "", latest, str(first), str(end), str(poster),
                   work/"poster.pam", title, args.old_label, args.label]
        print(f"Source frames {first+1}–{end} · {FPS} Hz", flush=True)
        encode(command, work, film)
        if film:
            (work/"movie.mp4").replace(film)
            print(f"{film} · {(end-first)/FPS:.3f} s")
        (work/"poster.png").replace(png)
        print(f"{png} · frame {poster+1} · {poster/FPS:.3f} s")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("latest", nargs="?", default="Varied",
                        help="Saved folder name, directory or .bin file for D (default Varied)")
    reference = parser.add_mutually_exclusive_group()
    reference.add_argument("--before", default="CheckInMixed", help="Source for E (default CheckInMixed)")
    reference.add_argument("--single", action="store_true", help="Render the entire D recording alone")
    parser.add_argument("--start", type=source_frame, help="First source second to include")
    parser.add_argument("--end", type=source_frame, help="Stop before this source second")
    parser.add_argument("--poster", type=source_frame, help="Source second for the accompanying PNG")
    parser.add_argument("--at", type=source_frame, help="Produce just a PNG at this source second")
    parser.add_argument("--out", type=Path, default=SAVED/"StepMovies", help="Output directory")
    parser.add_argument("--name", help="Output filename stem, without an extension")
    parser.add_argument("--title", help="Movie heading")
    parser.add_argument("--old-label", default="First fit", help="E subtitle")
    parser.add_argument("--label", default="Court footwork", help="D subtitle")
    args = parser.parse_args()
    then = monotonic()
    try:
        render(args)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    except subprocess.CalledProcessError as error:
        parser.exit(1, f"{Path(error.cmd[0]).name} failed with status {error.returncode}.\n")
    print(f"Done in {monotonic()-then:.1f} s")


if __name__ == "__main__":
    main()
