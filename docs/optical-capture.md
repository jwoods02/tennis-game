# Groundstroke capture

The used tennis motion capture dataset was obtained from https://tennisdb.cs.pollub.pl at the Lublin University of Technology.

This is the acknowledgement requested by the [3DTennisDS terms of use](https://tennisdb.cs.pollub.pl/). Keep it with derived motion and in the game credits. For publications the university asks for citations to [its articles](https://tennisdb.cs.pollub.pl/publications/), including [Skublewska-Paszkowska, Powroznik, Lukasik and Smolka, 2024](https://doi.org/10.12913/22998624/191264). The article’s publication licence applies to the paper. The dataset page gives attribution instructions without naming a separate standard licence.

[Groundstrokes.opt](../unreal-prototype/Content/Player/Groundstrokes.opt) contains 20 anonymous derived clips, ten per wing. There are no source ZIPs, camera calibration files, personal details or C3D headers in the pack. The numbers identify public trial folders. For example, [2F2](https://tennisdb.cs.pollub.pl/wp-content/uploads/2022/12/tp2_fhb.zip) and [2B2](https://tennisdb.cs.pollub.pl/wp-content/uploads/2022/12/tp2_bhb.zip) are the second forehand and backhand of participant 2.

## Rebuild and verify

Run from `unreal-prototype` with Python 3, NumPy and curl. The original build used Blender 5.3’s Python 3.13 and NumPy 2.3.4. On this Mac the interpreter is `/Applications/Blender.app/Contents/Resources/5.3/python/bin/python3.13`.

```sh
python3 Scripts/optical_capture.py --curated --download --output Saved/Optical/curated.bin
python3 Scripts/optical_test.py -v
```

The [converter](../unreal-prototype/Scripts/optical_capture.py) caches missing archives in `Saved/Optical/raw`. Omit `--download` for an offline rebuild. The adjacent JSON records attribution, SHA-256 digests, trial IDs, derived features and rejections. The [tests](../unreal-prototype/Scripts/optical_test.py) check the shipped pack offline and compare a fresh build byte for byte when the raw directory is present. The pack is 519,792 bytes with SHA-256 `c641dbcf037cf7dd936770db070b4e3452d23fc5721397d302b0681adcd64659`.

Use `--select 2F2 2B2` in place of `--curated` for a small comparison. Omit both to scan all 20 archives. The first scan covered 201 named trials. It accepted 62 forehands and 80 backhands and rejected 59 trials. The parser uses the trial directory number because the file in `tp4_fhb/s5` ends in `s4`. It ignores the extra unnumbered-player file under `tp2_fhb/s3`.

## How to read the motion

One low backhand, 3B8, has an inverted local head frame. Its superior axis points down and its anterior axis points back for most of the recording. Clamping that yaw could switch the head from one side to the other in a single frame. The converter reverses the forward axis once for that trial, before mirroring and filtering. The manifest records this in `head_reversed`. The tests check the direction at the estimated strike and continuity across each recording. Head direction estimates where the face points. The eyes are untracked.

The source is 100 Hz Vicon Plug-in Gait point data in millimetres. The converter retains that cadence, interpolates bounded gaps of at most three samples and smooths body tracks with a symmetric five-sample quadratic fit. It fits a rigid racket to seven markers using a median template per trial. Markers with inconsistent pair distances are excluded. The shaft keeps the game’s 68.5 cm length. The string centre is 50.74 cm from the butt. The face points towards the net at the estimated strike and stays continuous through the swing. This repairs a single-frame reversal at frame 51 of 2B2.

The strike estimate uses the fastest forward crossing of the shaft through zero X direction. This is a fractional timing landmark. There is no measured ball impact in these tracks. The engine must align it to simulated contact. The converter mirrors opposite-side swings and swaps left and right joints to produce right-handed strokes. In the curated set that affects 1F4 and 1B11. The backhand filter checks support-wrist proximity around contact. Knuckles are hand markers, heel and toe are shoe markers above the ground, and neither grip pressure nor a planted foot is directly observed.

The converter rejects unreliable rigid fits, large body or face jumps, short windows, inconsistent limb lengths, detached wrists and implausible crossings. The score favours clean markers, forward faces, preparation and follow-through coverage, and forward speed. It is a ranking heuristic. Manifest features include the string position and velocity in cm and cm/s, ankle separation (right minus left), and pelvis displacement over up to 250 ms before and after the crossing.

The [curated list](../unreal-prototype/Scripts/optical_capture.py) includes a running wide forehand (1F4), a lower stretched forehand (2F7), a low backhand (3B8), high drives (5F10 and 5B7), and gentler, more open stances (7F7 and 7B1). Most trials use a closed stance. Some end while the player is still travelling outwards. These short lab swings provide limited evidence for recovery into court, sustained running or an extreme open stance. They contain no labelled slice or shot-power calibration.

## OPT1 binary layout

All integers are signed little-endian 32-bit values and floats are little-endian IEEE float32. The file starts with four ASCII bytes `OPT1`, the clip count and the vector count (25). Each clip starts with four integers (participant, wing +1 forehand or −1 backhand, trial, frame count) and two floats (Hz, zero-based fractional strike frame). The frames follow immediately, each with 25 XYZ triples in the order below.

| Indices | Contents |
| --- | --- |
| 0–3 | Pelvis, head, shoulder midpoint, unit head-forward vector |
| 4–11 | Left hip, knee, ankle, heel, toe, shoulder, elbow, wrist |
| 12–19 | Right side in the same order |
| 20–21 | Left and right knuckle markers |
| 22–24 | Racket butt, tip, unit face normal |

Positions are centimetres in Unreal axes, forward +X (lab −X), right +Y, up +Z. The origin is directly under the pelvis at the crossing, with the lab floor at Z=0. Interpolate positions at fractional frames and restore orthonormal racket axes after interpolation.
