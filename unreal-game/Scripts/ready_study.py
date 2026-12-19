"""Author an in-place movement comparison on the same Control Rig as the strokes."""
import unreal as u

import stroke_studio as st

WORK = "/Game/Generated/StrokeStudio/Movement"
DEST = "/Game/Tennis/Movement"
SEED = "/Game/Tennis/Strokes/Backhand/A_3B5_v002"
M = u.MathLibrary
V = u.Vector
F = u.FrameNumber


def grip_offsets(sequence, rig, clip):
    pose = u.AnimPoseExtensions.get_anim_pose_at_time(clip, 0, u.AnimPoseEvaluationOptions())
    weapon = u.AnimPoseExtensions.get_bone_pose(pose, "weapon_r", u.AnimPoseSpaces.WORLD)
    origin = u.Transform(location=[st.BASELINE, 0, 0], rotation=u.Rotator(yaw=-90))
    weapon = M.compose_transforms(weapon, origin)
    handle = u.Transform(location=M.transform_location(weapon, V(-6.5, .5, .4)),
                         rotation=M.make_rot_from_xz(M.transform_direction(weapon, V(-.42, 0, .91)),
                                                     M.transform_direction(weapon, V(0, 1, 0))))
    return {side: M.make_relative_transform(st.rigs.get_control_rig_world_transform(
        sequence, rig, f"hand_{side}_ik_ctrl", F(0)), handle) for side in "lr"}


def ready(key, plant):
    for frame, lean, dip in [(0, 0, 0), (21, 2, -1.4), (43, 3, .4), (65, 0, -1.6),
                             (89, -3, .3), (107, -2, -1.4), (128, 0, 0)]:
        key(frame, "body", TX=lean, TZ=-14 + dip, RZ=lean * .6)
    for side in "lr":
        plant(side, [0, 128], [1., 1.])
    return 128


def split(key, plant):
    for frame, dip in [(0, -14), (8, -18), (16, -10), (23, -6), (29, -10), (37, -20), (49, -14)]:
        key(frame, "body", TZ=dip)
    for side in "lr":
        for frame, width, height, pitch in [(0, 14, 0, 0), (10, 14, 0, 0), (15, 14, 2, 8), (21, 7, 7, 10),
                                            (29, 14, 2, 8), (34, 14, 0, 0), (49, 14, 0, 0)]:
            key(frame, f"foot_{side}_ik", TX=width, TZ=height, RX=pitch)
        plant(side, [0, 10, 15, 29, 34, 49], [1., 1., 0., 0., 1., 1.])
    return 49


def shuffle(key, plant, direction):
    # A 40-frame cycle at the sample's 3.5 m/s strafe. Each support phase covers 42 cm.
    trailing, leading = "lr" if direction == 1 else "rl"
    for side, shift in ((trailing, 0), (leading, 20)):
        for i, spread, height in [(0, 8, 0), (6, 29, 0), (12, 50, 0), (16, 52, 5),
                                  (20, 42, 10), (28, 19, 12), (35, 9, 6), (38, 8, 2)]:
            if side == leading:
                spread = 58 - spread
            frame = (i + shift) % 40
            for at in ([0, 40] if not frame else [frame]):
                key(at, f"foot_{side}_ik", TX=spread - 15, TZ=height, RX=height * .8, linear=True)
        if shift:
            plant(side, [0, 18, 20, 32, 34, 40], [0., 0., 1., 1., 0., 0.])
        else:
            plant(side, [0, 12, 14, 38, 40], [1., 1., 0., 0., 1.])
    for frame, dip in [(0, -14), (6, -17), (16, -12), (20, -14), (26, -17), (36, -12), (40, -14)]:
        key(frame, "body", TZ=dip, RZ=direction * 9, RY=-direction * 5)
    return 40


def make(name):
    if name not in ("Ready", "Split", "Right", "Left"):
        raise ValueError(name)
    if st.assets.does_asset_exist(f"{DEST}/A_{name}") or st.assets.does_asset_exist(f"{WORK}/LS_{name}"):
        raise ValueError(f"{name} already exists")
    source = u.load_asset(SEED)
    mesh = u.load_asset(st.MESH)
    path = WORK + "/LS_ReadyPose"
    if not st.assets.does_asset_exist(path):
        st.setup(mesh, source, "ReadyPose", WORK, pose_only=True)
    sequence = st.assets.duplicate_asset(path, f"{WORK}/LS_{name}")
    if not sequence:
        raise ValueError(f"Could not create LS_{name}")
    st.editor.open_level_sequence(sequence)
    st.editor.refresh_current_level_sequence()
    st.editor.force_update()
    rig = st.rigs.get_control_rigs(sequence)[0].control_rig
    tracks = st.binding_for(sequence).get_tracks()
    section = next(t for t in tracks if isinstance(t, u.MovieSceneControlRigParameterTrack)).get_sections()[0]
    channels = {str(c.get_editor_property("channel_name")): c for c in section.get_all_channels()}
    offsets = grip_offsets(sequence, rig, source)
    contacts = {}

    def key(i, control, linear=False, **axes):
        mode = u.MovieSceneKeyInterpolation.LINEAR if linear else u.MovieSceneKeyInterpolation.SMART_AUTO
        for axis, value in axes.items():
            prop = "Location" if axis[0] == "T" else "Rotation"
            channels[f"{control}_ctrl.{prop}.{axis[1]}"].add_key(F(i), value, interpolation=mode)

    def plant(side, frames, values):
        contacts["contact_" + side] = [i / st.RATE for i in frames], values

    key(0, "body", TX=0, TY=-2, TZ=-14, RX=14, RY=0, RZ=0)
    for n in ("spine_01", "spine_02", "spine_03", "chest", "neck_01", "neck_02", "head"):
        key(0, n, RY=0, RZ=0)
    for side in "lr":
        key(0, f"clavicle_{side}", RY=0, RZ=4)
        key(0, f"foot_{side}_ik", TX=14, TY=-4, TZ=0, RX=0, RZ=-12)
        key(0, f"leg_{side}_pv_ik", TX=6, TY=14, TZ=27)
        channels[f"arm_{side}_fk_ik_switch"].add_key(F(0), True)
    direction = {"Right": 1, "Left": -1}.get(name, 0)
    if direction:
        end = shuffle(key, plant, direction)
    else:
        end = {"Ready": ready, "Split": split}[name](key, plant)
    # Leave a guard sample for the Sequencer recorder so the loop includes its closing key.
    sequence.set_playback_end(end + 2)
    sequence.set_view_range(-.05, end / st.RATE + .05)
    for track in tracks:
        for part in track.get_sections():
            part.set_range(0, end + 2)
    st.editor.refresh_current_level_sequence()
    st.editor.force_update()
    times = [F(i) for i in range(end + 1)]
    hips = st.rigs.get_control_rig_world_transforms(sequence, rig, "body_ctrl", times)
    for side, sign in (("l", -1), ("r", 1)):
        hands, elbows = [], []
        for hip in hips:
            body = hip.translation
            handle = u.Transform(location=body + V(37, 2 + direction * 7, 8),
                                 rotation=M.make_rot_from_xz(V(.68, -.13 + direction * .12, .74), V(0, -1, 0)))
            hands.append(M.compose_transforms(offsets[side], handle))
            elbows.append(u.Transform(location=body + V(2, sign * 37, -2)))
        st.rigs.set_control_rig_world_transforms(sequence, rig, f"arm_{side}_pv_ik_ctrl", times, elbows)
        st.rigs.set_control_rig_world_transforms(sequence, rig, f"hand_{side}_ik_ctrl", times, hands)
    if not st.assets.save_loaded_asset(sequence, False):
        raise RuntimeError("Could not save movement sequence")
    clip = st.animation("A_" + name, mesh, DEST)
    options = u.AnimSeqExportOption()
    options.record_in_world_space = False
    if not st.rigs.export_anim_sequence_from_sequencer(clip, options, st.binding_for(sequence), False):
        raise RuntimeError("Movement bake failed")
    if st.library.get_num_frames(clip) != end:
        raise RuntimeError(f"Expected {end} intervals, got {st.library.get_num_frames(clip)}")
    st.match_foot_targets(clip)
    for curve, (frames, values) in contacts.items():
        st.library.add_curve(clip, curve)
        st.library.add_float_curve_keys(clip, curve, frames, values)
    action = "Side step" if direction else "Ready stance" if name == "Ready" else "Split step"
    tags = dict(TennisTitle=action + (" · " + name if direction else ""), TennisFamily="Movement",
                TennisAction=action, TennisSource="Control Rig · 3B5 grip", StrokeStudioSequence=sequence.get_path_name(),
                Source=st.assets.get_metadata_tag(source, "Source"))
    if direction:
        tags["TennisDirection"] = name
    for tag, value in tags.items():
        st.assets.set_metadata_tag(clip, tag, value)
    if not st.assets.save_loaded_asset(clip, False):
        raise RuntimeError("Could not save movement animation")
    return clip.get_path_name()
