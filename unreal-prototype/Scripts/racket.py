"""Transfer the optical groundstrokes' racket motion to the court player's forearm."""
from functools import cache

import numpy as np

from continuous_capture import rate
from court_capture import norm, root, smooth
from optical_capture import CENTER, CLIP, HEADER, RATE, strike_frame

GRIP = 8.5
PALM_TO_CENTER = CENTER-5
BEFORE, AFTER = 30, 50
UP = np.array([0., 0, 1])


def unit(v):
    return v/np.maximum(norm(v), 1e-9)[..., None]


def sample(values, frames):
    at = np.clip(frames, 0, len(values)-1)
    low = at.astype(int)
    part = (at-low).reshape((-1,)+(1,)*(values.ndim-1))
    return values[low]*(1-part)+values[np.minimum(low+1, len(values)-1)]*part


def forearm_frame(elbow, wrist):
    along = unit(wrist-elbow)
    across = unit(np.cross(UP, along))
    return np.stack((along, across, np.cross(along, across)), axis=-2)


@cache
def curves():
    """Mean shaft and face relative to the right forearm, aligned at the optical strike."""
    data = (root / "Content/Player/Groundstrokes.opt").read_bytes()
    magic, count, vectors = HEADER.unpack_from(data)
    if magic != b"OPT1" or vectors != 25:
        raise ValueError("Invalid optical stroke pack")
    offset, found = HEADER.size, {1: [], -1: []}
    for _ in range(count):
        _, wing, _, frames, hz, strike = CLIP.unpack_from(data, offset)
        offset += CLIP.size
        clip = np.frombuffer(data, "<f4", frames*vectors*3, offset).reshape(frames, vectors, 3)
        offset += clip.nbytes
        pose = sample(clip, strike+np.arange(-BEFORE, AFTER+1)*hz/RATE)
        frame = forearm_frame(pose[:, 18], pose[:, 19])
        axes = unit(np.stack((pose[:, 23]-pose[:, 22], pose[:, 24]), axis=1))
        found[wing].append(axes @ frame.transpose(0, 2, 1))
    return {wing: unit(np.mean(clips, axis=0)) for wing, clips in found.items()}


def hand(pose):
    """Match PoseFromJoints, which draws the athlete at fixed proportions."""
    hip, shoulders = pose[:, 9:11].mean(axis=1), pose[:, 3:5].mean(axis=1)
    chest = hip+unit(shoulders-hip)*48
    shoulder = chest+unit(pose[:, 4]-pose[:, 3])*20
    elbow = shoulder+unit(pose[:, 6]-pose[:, 4])*30.34
    wrist = elbow+unit(pose[:, 8]-pose[:, 6])*26.975
    return wrist+unit(pose[:, 20]-pose[:, 8])*GRIP


def string_centres(pose, axes, frames):
    return hand(sample(pose, frames))+unit(sample(axes[:, 0], frames))*PALM_TO_CENTER


def orthogonal(axes):
    shaft = unit(axes[:, 0])
    width = unit(np.cross(axes[:, 1], shaft))
    return np.stack((shaft, np.cross(shaft, width)), axis=1)


def track(pose, strokes):
    """Lay the optical motion onto each swing and interpolate the hold between swings."""
    times, holds = [], []
    for hit, side in strokes:
        if side:
            times.extend(hit+np.arange(-BEFORE, AFTER+1)*rate/RATE)
            holds.extend(curves()[side])
    cursor = np.interp(np.arange(len(pose)), times, np.arange(len(times)))
    frame = forearm_frame(smooth(pose[:, 6], 3), smooth(pose[:, 8], 3))
    return orthogonal(sample(np.array(holds), cursor) @ frame)


def crossing(axes, strings, peak, side):
    """The shaft passes through the plane parallel to the net near peak hand speed."""
    start = max(0, peak-rate//10)
    window = slice(start, peak+rate//10+1)
    shaft = axes[window, 0]
    try:
        return start+round(strike_frame(shaft, strings[window]))
    except ValueError:
        return start+int(np.argmax(side*shaft[:, 1]))


def fit(axes, index, side, height, normal):
    """Rotate the racket about the hand through contact, fading back to the recorded swing."""
    rise = np.clip(height/PALM_TO_CENTER, -1, 1)
    shaft = side*np.cross(UP, normal)*np.sqrt(1-rise*rise)+UP*rise
    source = axes[index]
    rotation = np.vstack((source, np.cross(*source))).T @ np.array([shaft, normal, np.cross(shaft, normal)])
    radius = rate//6
    window = slice(max(0, index-radius), index+radius+1)
    weight = .5+.5*np.cos(np.pi*(np.arange(len(axes))[window]-index)/radius)
    swing = axes[window]
    axes[window] = orthogonal(swing+(swing @ rotation-swing)*weight[:, None, None])
