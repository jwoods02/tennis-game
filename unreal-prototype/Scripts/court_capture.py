"""Extract the full-resolution court drills by Emmerson et al. (2026), CC BY 4.0.
https://doi.org/10.6084/m9.figshare.32085123.v1
"""
import argparse
from pathlib import Path
import struct
import subprocess
import zipfile
import zlib

import numpy as np

root = Path(__file__).resolve().parents[1]
cache = root / 'Saved/Locomotion'
archive = 'https://ndownloader.figshare.com/files/63962058'
size = 3868082567


def fetch(first, length):
    return subprocess.check_output([
        'curl', '--silent', '--show-error', '--location', '--fail', '--retry', '3',
        '--range', f'{first}-{first+length-1}', '--max-filesize', str(length), archive,
    ])


def first_trial(number, drill):
    return drill or (2 if number == 2 else 1)


def download(players, drill):
    cache.mkdir(parents=True, exist_ok=True)
    tail = cache / 'tail.zip'
    if not tail.is_file():
        tail.write_bytes(fetch(size-2097152, 2097152))
    # Read the central directory and only the selected 8-camera trials of the 3.9 GB ZIP.
    with zipfile.ZipFile(tail) as index:
        start = -index.getinfo('data/').header_offset
        for number in players:
            name = f'P{number:02d}'
            trial = first_trial(number, drill)
            path = cache / f'{name}-{trial:02d}.trc'
            entry = f'data/{name}/drill_{trial:02d}/full_resolution/8cam_200fps_keypoints.trc'
            info = index.getinfo(entry)
            if path.is_file() and zlib.crc32(path.read_bytes()) == info.CRC:
                print(f'{path.name} verified', flush=True)
                continue
            data = fetch(start+info.header_offset, info.compress_size+512)
            n, extra = struct.unpack_from('<HH', data, 26)
            if data[:4] != b'PK\x03\x04' or data[30:30+n] != entry.encode() or info.compress_type != 8:
                raise ValueError(f'Unexpected file at {entry}')
            offset = 30+n+extra
            raw = zlib.decompress(data[offset:offset+info.compress_size], -15)
            if len(raw) != info.file_size or zlib.crc32(raw) != info.CRC:
                raise ValueError(f'Damaged capture {entry}')
            path.write_bytes(raw)
            print(f'{path.name} · {len(raw):,} bytes · {info.CRC:08x}', flush=True)


def read(path):
    with path.open() as stream:
        stream.readline()
        stream.readline()
        rate, _, count, markers, units, *_ = stream.readline().split()
        if (float(rate), int(markers), units) != (200., 33, 'mm'):
            raise ValueError(f'Unexpected sampling in {path.name}')
        values = np.loadtxt(stream, skiprows=3)
    if values.shape != (int(count), 101) or not np.isfinite(values).all():
        raise ValueError(f'Incomplete keypoints in {path.name}')
    raw = values[:, 2:].reshape((-1, 33, 3))
    return raw[:, :, [2, 0, 1]] * [-.1, .1, .1]


def norm(x):
    return np.linalg.norm(x, axis=-1)


def smooth(data, radius):
    padded = np.pad(data, [(radius+1, radius)]+[(0, 0)]*(data.ndim-1), mode='edge')
    total = np.cumsum(padded, axis=0)
    return (total[2*radius+1:]-total[:-2*radius-1])/(2*radius+1)


def intervals(mask):
    edges = np.diff(np.r_[False, mask, False].astype(int))
    return zip(np.flatnonzero(edges > 0), np.flatnonzero(edges < 0))


def supports(p, leg):
    toe, ankle = p[:, 17+3*leg], p[:, 15+leg]
    speed = norm(smooth(np.gradient(ankle[:, :2], axis=0)*200, 4))
    toespeed = norm(smooth(np.gradient(toe[:, :2], axis=0)*200, 4))
    ground = np.percentile(ankle[1000:4800, 2], 8)
    down = ((speed < 132) & (ankle[:, 2] < ground+5.8)) | (
        (toespeed < 106) & (ankle[:, 2] < ground+11.) & (toe[:, 2] < ground-2))
    down = smooth(down.astype(float), 4) > .44
    for a, b in intervals(~down):
        if b-a < 12:
            down[a:b] = True
    return [(a, b) for a, b in intervals(down) if b-a >= 14]

samples = 17
pack = root / 'Content/Player/CourtSteps.opt'


def delta(angle):
    return (angle+180) % 360-180


def heading(vector):
    return np.degrees(np.arctan2(vector[:, 1], vector[:, 0]))


def resample(values, phase):
    return np.stack([np.interp(phase, np.arange(len(v)), v) for v in values.T], axis=1)


def track(points, leg):
    sign = 1 if leg else -1
    p = points * [1, sign, 1]
    pelvis = p[:, 11:13].mean(axis=1)
    spine = p[:, 5:7].mean(axis=1)-pelvis
    ankle, knee, root = p[:, 15+leg], p[:, 13+leg], p[:, 11+leg]
    length = norm(root-knee)+norm(knee-ankle)
    scale = 82.77/np.median(length[1000:4800])
    ground = np.percentile(ankle[1000:4800, 2], 8)
    hip = delta(heading((p[:, 12]-p[:, 11])*sign)-90.)
    turn = delta(heading((p[:, 6]-p[:, 5])*sign)-90.)
    velocity = smooth(np.gradient(pelvis[:, :2], axis=0)*200*scale, 10)

    shoe = p[:, 17+leg*3]-p[:, 19+leg*3]
    span = norm(shoe[:, :2])
    roll = np.degrees(np.arctan2(-shoe[:, 2], span))
    flat = np.median(roll[(ankle[:, 2] < ground+1.5) & (ankle[:, 2] > ground-2)])
    roll = np.clip(smooth(roll-flat, 3), 0, 58)
    # A toe pointing straight down is a poor estimate of facing.
    valid = (span > 9) & (np.abs(delta(heading(shoe)-hip)) < 92)
    indices = np.flatnonzero(valid)
    yaw = smooth(np.interp(np.arange(len(p)), indices, delta(heading(shoe)[valid]-hip[valid])), 6)+hip
    line = ankle-root
    f = (knee-root)-line*(np.sum((knee-root)*line, axis=1)/np.maximum(1., norm(line)**2))[:, None]
    guide = hip+.6*(yaw-hip)
    bend = smooth(np.clip(delta(heading(f)-guide), -33, 33)*np.clip(norm(f)/10, 0, 1), 5)

    pitch = np.radians(roll)
    rise = 16*np.sin(pitch)+13.4657*(np.cos(pitch)-1)
    advance = 16*(1-np.cos(pitch))+13.4657*np.sin(pitch)
    forward = np.stack((np.cos(np.radians(yaw)), np.sin(np.radians(yaw))), axis=1)
    floor = ankle[:, :2]*scale-forward*advance[:, None]
    lift = np.maximum(0., (ankle[:, 2]-ground)*scale-rise)
    height = (pelvis[:, 2]-ground)*scale+14.92
    lean = spine[:, :2]*48/np.maximum(20., norm(spine))[:, None]
    contacts = supports(points, leg)
    for (a, b), (c, d) in zip(contacts, contacts[1:]):
        if b < 1100 or c > 4740 or not 20 <= c-b <= 106:
            continue
        segment = slice(b, c+1)
        if (np.max(np.abs(length[segment]*scale-82.77)) > 10 or np.max(lift[segment]) > 31
                or np.max(np.abs(hip[segment])) > 148 or np.max(np.abs(yaw[segment])) > 167
                or np.max(np.abs(roll[segment])) >= 58 and np.max(np.abs(velocity[segment])) < 80):
            continue
        start, end = floor[b], floor[c]
        stride = end-start
        reach = norm(stride)
        if not 14 < reach < 300:
            continue
        run = stride/reach
        plane = np.array([-run[1], run[0]])
        columns = np.column_stack((
            ((floor[segment]-start)@run)/reach, (floor[segment]-start)@plane, lift[segment],
            roll[segment], yaw[segment], bend[segment], height[segment], hip[segment],
            turn[segment], lean[segment]))
        phase = np.linspace(0, c-b, samples)
        curve = resample(smooth(columns, 4), phase)
        curve[:, 0] = np.maximum.accumulate(np.clip(curve[:, 0], 0, 1))
        curve[0, 0], curve[-1, 0] = 0, 1
        if (np.max(np.abs(curve[:, 1])) > 33 or np.max(np.diff(curve[:, 0])) > .29
                or np.max(np.abs(np.diff(curve[:, 4]))) > 28 or np.max(np.abs(curve[:, 8])) > 156):
            continue
        feature = np.array([(c-b)/200, (b-a)/200, (d-c)/200, *stride,
                            *velocity[b], *velocity[c], yaw[b], yaw[c],
                            *(start-pelvis[b, :2]*scale), *(end-pelvis[c, :2]*scale), hip[b], hip[c]])
        yield b, feature, curve


def build(paths):
    entries = []
    for path in paths:
        points = read(path)
        player = int(path.stem[1:3])
        drill = int(path.stem[4:])
        for leg in (0, 1):
            for frame, features, curve in track(points, leg):
                sequence = struct.pack('<4i', player, drill, leg, frame)
                data = np.concatenate((features, curve.ravel())).astype('<f4')
                if not np.all(np.isfinite(data)):
                    raise ValueError(f'Invalid step in {path.name} at {frame}')
                entries.append(sequence+data.tobytes())
    if not entries:
        raise ValueError('No usable steps')
    return struct.pack('<4s3i', b'STP1', len(entries), samples, len(entries[0]))+b''.join(entries)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--download', action='store_true')
    parser.add_argument('--output', type=Path, default=pack)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--players', nargs='+', type=int, default=list(range(1, 16)))
    parser.add_argument('--drill', type=int, help="Defaults to each player's first available drill")
    args = parser.parse_args()
    if args.download:
        download(args.players, args.drill)
    sources = [cache / f'P{i:02d}-{first_trial(i, args.drill):02d}.trc' for i in args.players]
    binary = build(sources)
    if args.check:
        if binary != args.output.read_bytes():
            raise SystemExit(f'{args.output.name} differs')
    else:
        args.output.write_bytes(binary)
    print(f'{args.output.name} · {len(sources)} players · {struct.unpack_from("<i", binary, 4)[0]} steps · {len(binary):,} bytes')
