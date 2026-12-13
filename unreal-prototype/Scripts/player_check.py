"""Check the skinned player in exported Unreal .bin files against corresponding pose logs."""
import argparse
import math
from pathlib import Path
import struct

from check_drives import require, samples
from footwork import foot


def check(path, log):
    skin = (Path(__file__).resolve().parents[1] / "Content/Player/Athlete.skin").read_bytes()
    magic, count, size, corners = struct.unpack_from("<4sIII", skin)
    require(magic == b"SKN1" and len(skin) == 16+4*count+24*size+2*corners, "Invalid player asset")
    start = 16+4*count
    groups = list(struct.iter_unpack("<BBH", skin[16:start]))
    bind = skin[start:start+16*size]
    points = list(struct.iter_unpack("<4f", bind))
    raw = path.read_bytes()
    vertices, indices, parts = struct.unpack_from("<III", raw)
    header, stride = 12+20*vertices+4*indices, (parts*12+6)*4
    require(raw[12:12+len(bind)] == bind, "Capture uses different geometry")
    require(raw[12+16*vertices:12+16*vertices+4*size] == skin[start+16*size:start+20*size], "Home kit differs")
    require(struct.unpack_from(f"<{corners}I", raw, 12+20*vertices) ==
            struct.unpack_from(f"<{corners}H", skin, start+24*size), "Player topology differs")
    text = log.read_text()
    bodies = samples(text, "DrivePose", (0,2), 16)
    arms = samples(text, "DriveArm", (0,1,2), 30)
    legs = samples(text, "RallyLeg", (0,2,3), 15)
    frames = len(bodies)//2
    require(frames and len(raw) == header+frames*stride, "Incomplete capture")
    joint_error = sole_error = 0.
    for side, sign in enumerate((-1,1)):
        sole = [(x,y,z,12*int(k)) for x,y,z,k in points if z < -96 and sign*y > 0]
        require(sole, "Missing sole geometry")
        base = 5+28*side
        joints = [(2,(0,sign*20,48)), (3,(0,sign*50.34,48)), (5,(0,sign*77.315,48)),
                  (9,(.53,sign*9.01,-44.022)), (11,(.53,sign*9.01,-84.219))]
        pivots = [(12*groups.index((base+i,base+i,0)), rest) for i,rest in joints]
        for f in range(1,frames+1):
            basis = memoryview(raw)[header+(f-1)*stride:header+f*stride].cast("f")
            arm, leg = arms[f,0,side], legs[f,0,side]
            target = (arm[2:5],arm[5:8],arm[8:11],leg[1:4],leg[4:7])
            for (k,(x,y,z)), expected in zip(pivots,target):
                actual = [basis[k+j]+x*basis[k+j+3]+y*basis[k+j+6]+z*basis[k+j+9] for j in range(3)]
                error = math.dist(expected, actual)
                require(error < .01, f"Joint drift at frame {f}, side {side}, transform {k//12}")
                joint_error = max(joint_error, error)
            low = min(basis[k+2]+x*basis[k+5]+y*basis[k+8]+z*basis[k+11] for x,y,z,k in sole)
            height = leg[6]-5.4657-foot(0,0,0,0,bodies[f,0][11+side])[2]
            require(abs(low-height) < .1, f"Foot height drift at frame {f}, side {side}")
            sole_error = max(sole_error, abs(low-height))
    print(f"{path} · {frames} frames · max joint error {joint_error:.5f} cm · max sole error {sole_error:.3f} cm")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--log", type=Path, help="Defaults to the capture name with the .log extension")
    args = parser.parse_args()
    check(args.capture, args.log or args.capture.with_suffix(".log"))
