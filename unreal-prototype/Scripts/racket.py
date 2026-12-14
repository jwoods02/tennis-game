"""Transfer the optical groundstrokes' racket motion to the court player's forearm."""
from functools import cache

import numpy as np

from continuous_capture import rate
from court_capture import intervals, norm, root, smooth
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


def recover(pose, axes, hits):
    """Settle the racket in front of the chest between the finish and the next preparation."""
    frames = np.arange(len(pose))
    ready = np.ones(len(pose))
    settle = np.ones(len(pose))
    for hit in hits:
        t = (frames-hit)/rate
        distance = np.where(t < 0, (-t-.30)/.40, (t-.24)/.34)
        ready = np.minimum(ready, np.clip(distance, 0, 1))
        settle = np.minimum(settle, np.clip((np.abs(t)-.08)/.08, 0, 1))
    weight = (.5-.5*np.cos(np.pi*ready))[:, None, None]
    pose += weight*(smooth(smooth(pose, 5), 5)-pose)

    right = unit(smooth(pose[:, 4]-pose[:, 3], 12)*[1, 1, 0])
    front = np.cross(right, UP)
    chest = pose[:, 3:5].mean(axis=1)
    # Some recovery steps come from the sprint after the drill, with the arms pumping freely.
    for arm, side in enumerate((-1, 1)):
        elbow = chest+front*(8-3*side)+right*22*side-UP*28
        wrist = chest+front*(29-3*side)+right*(2+8*side)-UP*(24+5*side)
        palm = wrist+front*7-right*side*5+UP*2
        joints = [5+arm, 7+arm, 19+arm]
        pose[:, joints] += .8*weight*(np.stack((elbow, wrist, palm), axis=1)-pose[:, joints])

    ahead = unit(front+[1., 0, 0])
    across = np.cross(UP, ahead)
    shaft = unit(ahead*.6-across*.3+UP*.8)
    hold = orthogonal(np.stack((shaft, across), axis=1))
    # Both signs describe the same string bed. Turn the shorter way into each hold.
    for a, b in intervals((ready > 0) & (ready < 1)):
        middle = (a+b)//2
        if axes[middle, 1] @ hold[middle, 1] < 0:
            hold[a:b, 1] *= -1
    swing = orthogonal(axes+weight*(hold-axes))
    flips = np.sum(swing[1:, 1]*swing[:-1, 1], axis=1) < 0
    swing[1:, 1] *= np.cumprod(np.where(flips, -1, 1))[:, None]
    axes[:] = orthogonal(swing+settle[:, None, None]*(smooth(smooth(swing, 7), 7)-swing))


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
