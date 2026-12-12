"""Convert camera-space Vision samples to pelvis-relative Unreal centimetres."""
import json
from math import dist, isfinite
from pathlib import Path
from statistics import median

saved = Path(__file__).resolve().parents[1] / "Saved"
output = saved / "Capture"
output.mkdir(exist_ok=True)
names = ["center_shoulder"] + [f"{side}_{bone}" for side in ("left","right")
    for bone in ("hip","shoulder","elbow","wrist","knee","ankle")]

def sample(frame):
    if not frame:
        return None
    x,y,z,u,v = frame["human_root_3D"]
    if not 20 < u < 620 or not 50 < v < 325:
        return None
    points = [frame[f"human_{name}_3D"] for name in names]
    if max(p[4] for p in points)-min(p[4] for p in points)<100:
        return None
    return [value for a,b,c,*_ in points for value in ((z-c)*100,(a-x)*100,(b-y)*100)]

for index, stamp in enumerate((6943,8678,45404,41357)):
    source = saved / "Rig" / f"Djokovic-{stamp}.3d.json"
    frames = [sample(frame) for frame in json.loads(source.read_text())]
    valid = [i for i,row in enumerate(frames) if row and all(map(isfinite,row))]
    if len(frames)!=60 or 30 not in valid:
        raise ValueError(source)
    smooth = {}
    for i in valid:
        window = [frames[j] for j in valid if abs(j-i)<=2]
        smooth[i] = [median(axis) for axis in zip(*window)]
    with (output / f"stroke{index}.csv").open("w") as file:
        for i in range(60):
            window = [j for j in valid if abs(j-i)<=2]
            weights = [3-abs(i-j) for j in window]
            if window:
                row = [sum(w*p for w,p in zip(weights,axis))/sum(weights)
                       for axis in zip(*(smooth[j] for j in window))]
            else:
                row = [0.] * (len(names)*3)
            # Fade into the game pose at tracking gaps rather than freezing the player.
            confidence = min(1,len(window)/4) if i in valid else len(window)/8
            file.write(",".join(f"{v:.5f}" for v in [confidence,*row])+"\n")
    print(stamp, len(valid), "usable frames; wrist separation at impact (cm)",
          round(dist(frames[30][12:15], frames[30][30:33])))
