"""Stroke Studio's local Sequencer workbench for captured groundstrokes."""

import re

import unreal

FOLDER = "/Game/Generated/StrokeStudio/Forehand"
BACKHAND = "/Game/Generated/StrokeStudio/Backhand"
MESH = "/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin"
BODY = "/Game/Characters/Mannequins/Rigs/CR_Mannequin_Body"
RATE = 100
COUNT = 85
BASELINE = -1330
ORIGINAL = "LS_4F4"
TAKE = "LS_4F4_Take"
assets = unreal.EditorAssetLibrary
editor = unreal.LevelSequenceEditorBlueprintLibrary
rigs = unreal.ControlRigSequencerLibrary
library = unreal.AnimationLibrary
_preview_tick = None


def reference_pose(mesh):
    ref = mesh.get_editor_property("skeleton").get_reference_pose()
    bones = {}
    for bone in ref.get_bone_names():
        if not str(bone).startswith("VB "):
            transform = ref.get_ref_bone_pose(bone, unreal.AnimPoseSpaces.WORLD)
            v, q = transform.translation, transform.rotation
            bones[str(bone)] = str(mesh.get_bone_parent(bone)), (v.x, v.y, v.z), (q.x, q.y, q.z, q.w)
    return bones


def create(name, factory, kind, folder=FOLDER):
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, kind, factory)
    if not asset:
        raise RuntimeError(f"Could not create {name}")
    return asset


def animation(name, mesh, folder=FOLDER):
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", mesh.get_editor_property("skeleton"))
    return create(name, factory, unreal.AnimSequence, folder)


def finish(clip, contact):
    library.set_root_motion_enabled(clip, True)
    library.add_animation_notify_track(clip, "Stroke")
    library.add_animation_sync_marker(clip, "Contact", contact / RATE, "Stroke")
    if not assets.save_loaded_asset(clip, False):
        raise RuntimeError(f"Could not save {clip.get_name()}")


def source(mesh, trial="4F4", folder=FOLDER):
    name = f"A_{trial}_Source"
    if assets.does_asset_exist(f"{folder}/{name}"):
        return unreal.load_asset(f"{folder}/{name}")
    import groundstroke_capture
    tracks, strike = groundstroke_capture.retarget(reference_pose(mesh), trial)
    count = len(tracks["root"][0])
    if count != {"4F4": COUNT, "3B5": 94}[trial]:
        raise ValueError(f"Unexpected sample count for {trial}: {count}")
    clip = animation(name, mesh, folder)
    data = clip.controller
    data.open_bracket(f"Import {trial}", False)
    try:
        data.remove_all_bone_tracks(False)
        # A new asset starts at 30 Hz. Unreal requires a common multiple when changing rates.
        data.set_number_of_frames(unreal.FrameNumber(3), False)
        data.set_frame_rate(unreal.FrameRate(300, 1), False)
        data.set_frame_rate(unreal.FrameRate(RATE, 1), False)
        data.set_number_of_frames(unreal.FrameNumber(count - 1), False)
        scale = [unreal.Vector(1, 1, 1)] * count
        for name, (translation, rotation) in tracks.items():
            positions = [unreal.Vector(*v) for v in translation.tolist()]
            rotations = [unreal.Quat(*q) for q in rotation.tolist()]
            if not data.add_bone_curve(name, False) or not data.set_bone_track_keys(name, positions, rotations, scale, False):
                raise RuntimeError(f"Failed to import {name}")
    finally:
        unreal.StrokeStudioLibrary.complete_import(clip)
        data.close_bracket(False)
    assets.set_metadata_tag(clip, "Source", groundstroke_capture.optical.CREDIT)
    assets.set_metadata_tag(clip, "TennisTrial", trial)
    assets.set_metadata_tag(clip, "TennisSource", f"3DTennisDS · {trial}")
    finish(clip, strike)
    return clip


def setup(mesh, clip, trial="4F4", folder=FOLDER, *, pose_only=False):
    count = 1 if pose_only else round(clip.get_play_length() * RATE) + 1
    sequence = create(f"LS_{trial}", unreal.LevelSequenceFactoryNew(), unreal.LevelSequence, folder)
    sequence.set_display_rate(unreal.FrameRate(RATE, 1))
    sequence.set_playback_start(0)
    sequence.set_playback_end(count)
    sequence.set_view_range(-.03, count / RATE + .03)
    if not pose_only:
        contact = unreal.FrameNumber(round(library.get_animation_sync_markers(clip)[0].get_editor_property("time") * RATE))
        sequence.add_marked_frame_range_to_sequence(contact, contact, label="Contact")
    editor.open_level_sequence(sequence)
    subsystem = unreal.get_editor_subsystem(unreal.LevelSequenceEditorSubsystem)
    binding = subsystem.add_spawnable_from_instance(sequence, mesh)
    binding.set_name(f"{trial} {folder.split('/')[-1]}")
    transform = next(t for t in binding.get_tracks() if isinstance(t, unreal.MovieScene3DTransformTrack))
    section = transform.get_sections()[0]
    section.set_range(0, count)
    for channel, value in zip(section.get_all_channels(), [BASELINE, 0, 0, 0, 0, -90, 1, 1, 1]):
        channel.set_default(value)
    editor.refresh_current_level_sequence()
    editor.force_update()
    component = editor.get_bound_objects(sequence.get_binding_id(binding))[0].skeletal_mesh_component
    component.set_forced_lod(1)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    rig = rigs.make_control_rig_reference(BODY)
    track = rigs.find_or_create_control_rig_track_from_reference(world, sequence, rig, binding)
    editor.force_update()
    section = track.get_sections()[0]
    zero = unreal.FrameNumber(0)
    if not rigs.load_anim_sequence_into_control_rig_section_with_range(
            section, clip, component, zero, pose_only, zero, zero, interpolation=unreal.MovieSceneKeyInterpolation.LINEAR):
        raise RuntimeError(f"The body rig could not solve {trial}")
    # The solve ends the section on the last key. Sequencer's end is exclusive.
    section.set_range(0, count)
    editor.refresh_current_level_sequence()
    editor.force_update()
    controls(sequence, False)
    if not assets.save_loaded_asset(sequence, False):
        raise RuntimeError(f"Could not save the {trial} sequence")
    return sequence


def current():
    sequence = editor.get_current_level_sequence()
    if not sequence or not re.fullmatch(rf"(?:{FOLDER}/{ORIGINAL}|{BACKHAND}/LS_3B5)(?:_Take\d+)?",
                                        sequence.get_path_name().split(".")[0]):
        raise RuntimeError("Open 4F4 or 3B5 in Sequencer first.")
    return sequence


def binding_for(sequence):
    return next(b for b in sequence.get_bindings()
                if any(isinstance(t, unreal.MovieSceneControlRigParameterTrack) for t in b.get_tracks()))


def preview(sequence):
    # Sequencer replaces its transient actor on rebind and export.
    global _preview_tick
    if _preview_tick is not None:
        unreal.unregister_slate_post_tick_callback(_preview_tick)
    binding = sequence.get_binding_id(binding_for(sequence))
    player = None

    def update(_delta):
        global _preview_tick
        nonlocal player
        if editor.get_current_level_sequence() != sequence:
            unreal.unregister_slate_post_tick_callback(_preview_tick)
            _preview_tick = None
            return
        actors = editor.get_bound_objects(binding)
        if actors and actors[0] != player:
            player = actors[0]
            player.skeletal_mesh_component.set_forced_lod(1)
            if not unreal.StrokeStudioLibrary.fit_racket(player):
                unreal.log_error("Could not attach the Studio racket")

    _preview_tick = unreal.register_slate_post_tick_callback(update)
    update(0)


def controls(sequence, visible=None):
    rig = rigs.get_control_rigs(sequence)[0].control_rig
    if visible is None:
        visible = not rigs.get_control_rig_controls_visible(rig)
    if rigs.get_control_rig_controls_visible(rig) != visible:
        rigs.set_control_rig_controls_visible(rig, visible)
    return visible


def toggle_rig():
    return "Select a control in Animation Mode to edit." if controls(current()) else "Rig hidden for playback."


def seek(index):
    editor.pause()
    params = unreal.MovieSceneSequencePlaybackParams()
    params.frame = unreal.FrameTime(unreal.FrameNumber(index), 0.)
    editor.set_local_position(params)
    # A seek after export can leave the preview mesh on the old pose. Sampling the root evaluates the rig.
    sequence = current()
    rig = rigs.get_control_rigs(sequence)[0].control_rig
    rigs.get_control_rig_world_transform(sequence, rig, "root_ctrl", unreal.FrameNumber(index))


def marker(sequence):
    for mark in sequence.get_marked_frames_from_sequence():
        if mark.label == "Contact":
            return mark.get_start_frame().value
    raise RuntimeError("Add a Contact mark in Sequencer first.")


def phase(name):
    sequence = current()
    backhand = sequence.get_name().startswith("LS_3B5")
    index = {"Start": sequence.get_playback_start(), "Coil": 26 if backhand else 17,
             "Plant": 21 if backhand else 32, "Contact": marker(sequence), "Finish": 93 if backhand else COUNT - 1}[name]
    seek(index)
    return f"{name}   /   frame {index}   ·   {(index - sequence.get_playback_start()) / RATE:.2f} s"


def play(speed):
    seek(current().get_playback_start())
    editor.set_playback_speed(speed)
    editor.play()
    return "Real time" if speed == 1 else "Quarter speed"


def view(angle):
    current()
    focus = unreal.Vector(BASELINE + 50, 12, 90)
    offset = {"Court": (-202, 166, 50), "Side": (0, 280, 15), "Front": (186, 176, 22),
              "Overhead": (-1, 0, 285)}[angle]
    camera = focus + unreal.Vector(*offset)
    rotation = unreal.MathLibrary.find_look_at_rotation(camera, focus)
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(camera, rotation)
    return angle + " view"


def latest_number(prefix, folder=FOLDER):
    folders = [folder]
    if prefix.startswith("A_"):
        folders.append("/Game/Tennis/Strokes/" + folder.split("/")[-1])
    versions = [int(m[1]) for root in folders for path in assets.list_assets(root, False)
                if (m := re.search(rf"/{prefix}(\d+)\.", path))]
    return max(versions, default=0)


def show(sequence):
    editor.open_level_sequence(sequence)
    phase("Contact")
    preview(sequence)
    view("Court")
    return f"{sequence.get_name()}   ·   Contact at {(marker(sequence) - sequence.get_playback_start()) / RATE:.2f} s"


def open_studio(latest=False):
    if not assets.does_asset_exist(MESH) or not assets.does_asset_exist(BODY):
        raise RuntimeError("Launch studio with Game Animation Sample and the template mannequin installed.")
    number = latest_number(TAKE) if latest else 0
    if number:
        return show(unreal.load_asset(f"{FOLDER}/{TAKE}{number:03}"))
    original = FOLDER + "/" + ORIGINAL
    if assets.does_asset_exist(original):
        return show(unreal.load_asset(original))
    mesh = unreal.load_asset(MESH)
    return show(setup(mesh, source(mesh)))


def new_take(turn, width, finish, *, step=False, drive=False):
    if not (16 <= turn <= 30 and 48 <= width <= 72 and 12 <= finish <= 30):
        raise ValueError("Check turn, stance and finish settings.")
    if step and (turn, finish) != (28, 30):
        raise ValueError("The 4F4 step keys need a 28-frame turn and 30-frame finish.")
    if drive and not step:
        raise ValueError("The drive starts from the 4F4 step.")
    original = FOLDER + "/" + ORIGINAL
    base = unreal.load_asset(original)
    if not base or base.get_playback_start() != 0 or base.get_playback_end() != COUNT:
        raise RuntimeError("Open the original 85-frame 4F4 sequence first.")
    if marker(base) + turn > 80 or COUNT - 1 + finish - marker(base) > 70:
        raise ValueError("Shorten the turn or finish to fit the game's playback window.")
    sequence, channels, key = extend(base, turn, finish)
    end = COUNT - 1 + finish
    with unreal.ScopedEditorTransaction("Shape the 4F4 turn and finish"):
        # 4F4 starts mid-step. The loaded right foot is 27 cm out and the left control rests 15 cm out.
        lift = -round(turn * .55)
        for frame in (-turn, lift):
            key(frame, "foot_l_ik", TX=width - 42, TY=-2, TZ=0, RX=0, RZ=15)
        key(-turn, "foot_r_ik", RX=0, RZ=-28)
        key(-turn, "leg_l_pv_ik", TX=1, TY=17, TZ=30)
        key(-turn, "body", RZ=14, TZ=-16)
        key(lift, "body", RZ=42, TZ=-18)
        key(-turn, "head", RZ=-9)
        key(-turn, "neck_02", RZ=-5)
        key(-turn, "neck_01", RZ=-4)

        if step:
            step_keys(channels, key)
            assets.set_metadata_tag(sequence, "StrokeStudioFootContacts", "4F4_Step")
            if drive:
                drive_keys(sequence, channels, key, width)
                assets.set_metadata_tag(sequence, "StrokeStudioDrive", "4F4")
        else:
            key(end, "body", TZ=-14, RZ=-8)
            key(end, "foot_l_ik", TX=14, TY=3, TZ=0, RX=0, RZ=4)
    return review(sequence, lift)


def extend(base, turn, finish):
    folder, name = base.get_path_name().partition(".")[0].rsplit("/", 1)
    prefix = name + "_Take"
    number = latest_number(prefix, folder) + 1
    sequence = assets.duplicate_asset(f"{folder}/{name}", f"{folder}/{prefix}{number:03}")
    if not sequence:
        raise RuntimeError(f"Could not duplicate {name}.")
    editor.open_level_sequence(sequence)
    editor.pause()
    tracks = binding_for(sequence).get_tracks()
    rig = next(t for t in tracks if isinstance(t, unreal.MovieSceneControlRigParameterTrack)).get_sections()[0]
    transform = next(t for t in tracks if isinstance(t, unreal.MovieScene3DTransformTrack)).get_sections()[0]
    channels = {str(c.get_editor_property("channel_name")): c for c in rig.get_all_channels()}

    def key(frame, control, **values):
        for axis, value in values.items():
            prop = "Location" if axis[0] == "T" else "Rotation"
            channel = channels[f"{control}_ctrl.{prop}.{axis[1]}"]
            channel.add_key(unreal.FrameNumber(frame), value, interpolation=unreal.MovieSceneKeyInterpolation.LINEAR)

    end = base.get_playback_end() - 1 + finish
    with unreal.ScopedEditorTransaction("Extend the captured stroke"):
        sequence.get_movie_scene().modify()
        sequence.set_playback_start(-turn)
        sequence.set_playback_end(end + 1)
        sequence.set_view_range(-turn / RATE - .04, end / RATE + .04)
        for section in (rig, transform):
            section.modify()
            section.set_range(-turn, end + 1)

    return sequence, channels, key


def review(sequence, lift):
    name = sequence.get_name()
    editor.refresh_current_level_sequence()
    editor.force_update()
    if not assets.save_loaded_asset(sequence, False):
        raise RuntimeError(f"Could not save {name}.")
    show(sequence)
    seek(lift)
    return f"{name}   ·   Paused before the step. Play to review, then bake."


def step_keys(channels, key):
    # The first weight transfer happens during the montage's 0.20 s blend from locomotion.
    key(-28, "foot_r_ik", TZ=7)
    key(-21, "foot_r_ik", TZ=12)
    key(-17, "foot_r_ik", TZ=5)
    key(-14, "foot_r_ik", TZ=0, RX=0)
    key(-8, "foot_l_ik", TZ=8)

    for k in channels["foot_r_ik_ctrl.Location.Z"].get_keys():
        frame = k.get_time().frame_number.value
        if 66 <= frame < 81:
            k.set_value(k.get_value() + min((frame - 65) * .42, (81 - frame) * .76))

    # Lift the wrap clear of the mannequin's left shoulder, retaining the captured timing.
    for control, axis, degrees in (("upperarm_r_fk", "X", -17), ("upperarm_r_fk", "Z", -8), ("hand_r_fk", "Y", 19)):
        for k in channels[f"{control}_ctrl.Rotation.{axis}"].get_keys():
            frame = k.get_time().frame_number.value
            if 65 <= frame <= 84:
                k.set_value(k.get_value() + degrees * min(1, (frame - 64) / 11))

    key(89, "foot_l_ik", TX=12, TY=5, TZ=4, RX=8, RZ=-12)
    key(94, "foot_l_ik", TX=14, TY=-2, TZ=0, RX=0, RZ=-6)
    key(92, "foot_r_ik", TX=17, TY=15, TZ=0, RX=0, RZ=15)
    key(96, "foot_r_ik", TX=16, TY=14, TZ=9, RX=14, RZ=14)
    key(101, "foot_r_ik", TX=12, TY=5, TZ=16, RX=18, RZ=9)
    key(107, "foot_r_ik", TX=8, TY=-9, TZ=9, RX=10, RZ=1)
    key(114, "foot_r_ik", TX=6, TY=-16, TZ=0, RX=0, RZ=-6)
    key(90, "body", TX=1, TY=0, TZ=-16, RZ=-13)
    key(97, "body", TX=6, TY=-3, TZ=-17, RZ=-7)
    key(106, "body", TX=8, TY=-6, TZ=-14, RZ=1)
    key(114, "body", TX=5, TY=-7, TZ=-13, RZ=5)
    key(114, "head", RX=-14, RZ=3)
    key(114, "neck_01", RX=-7, RZ=1)
    key(114, "neck_02", RX=-3, RZ=1)
    key(114, "clavicle_l", RZ=-2)
    key(114, "clavicle_r", RZ=-9)
    key(114, "upperarm_l_fk", RX=-38, RY=-27, RZ=23)
    key(114, "lowerarm_l_fk", RZ=90)
    key(114, "hand_l_fk", RX=32, RY=28, RZ=20)
    key(94, "upperarm_r_fk", RX=4, RY=-36, RZ=88)
    key(114, "upperarm_r_fk", RX=-42, RY=-29, RZ=45)
    key(114, "lowerarm_r_fk", RZ=80)
    key(94, "hand_r_fk", RX=64, RY=40, RZ=44)
    key(114, "hand_r_fk", RX=-25, RY=24, RZ=-39)


def join_capture(channel, start, value, join, ticks, *, arrival=None):
    """Leave a pose at rest and meet the next captured sample at its recorded speed."""
    keys = {k.get_time().frame_number.value: k for k in channel.get_keys()}
    end = keys[join]
    speed = keys[join + 1].get_value() - end.get_value()
    for frame, k in keys.items():
        if start <= frame < join:
            channel.remove_key(k)
    first = channel.add_key(unreal.FrameNumber(start), value, interpolation=unreal.MovieSceneKeyInterpolation.USER)
    first.set_arrive_tangent(0.)
    first.set_leave_tangent(0.)
    # Sequencer stores tangents per tick, while the capture uses display frames.
    end.set_interpolation_mode(unreal.RichCurveInterpMode.RCIM_CUBIC)
    end.set_tangent_mode(unreal.RichCurveTangentMode.RCTM_BREAK)
    end.set_arrive_tangent((speed if arrival is None else arrival) / ticks)
    end.set_leave_tangent(speed / ticks)
    return end.get_value(), speed


def drive_keys(sequence, channels, key, width):
    resolution = sequence.get_tick_resolution()
    ticks = resolution.numerator / (resolution.denominator * RATE)
    plant, join = -14, 12

    def connect(control, start, end, **values):
        for axis, value in values.items():
            prop = "Location" if axis[0] == "T" else "Rotation"
            join_capture(channels[f"{control}_ctrl.{prop}.{axis[1]}"], start, value, end, ticks)

    key(-28, "foot_r_ik", TX=4, TY=0)
    # The right IK control's X axis is mirrored. Cancel root travel under the planted shoe.
    for axis, sign in (("X", -1), ("Y", 1)):
        at, speed = join_capture(channels[f"root_ctrl.Location.{axis}"], plant, 0, join, ticks)
        join_capture(channels[f"body_offset_ctrl.Location.{axis}"], plant, 0, join, ticks)
        foot = channels[f"foot_r_ik_ctrl.Location.{axis}"]
        target = next(k.get_value() for k in foot.get_keys() if k.get_time().frame_number.value == join)
        join_capture(foot, plant, target + sign * at, join, ticks, arrival=-sign * speed)
    connect("foot_r_ik", plant, join, TZ=0, RX=0, RZ=-72)
    connect("leg_r_pv_ik", plant, join, TX=-3, TY=16, TZ=25)
    connect("foot_l_ik", -15, join, TX=width - 42, TY=-2)
    connect("foot_l_ik", -15, 8, TZ=0, RX=0, RZ=15)
    connect("leg_l_pv_ik", -28, join, TX=1, TY=17, TZ=30)
    connect("body", -28, 0, RZ=14)
    connect("body", -15, 5, TZ=-20)


def support_hand(sequence, channels):
    # Measure the rig's control-to-bone offsets at contact, before switching the support arm to IK.
    rig = rigs.get_control_rigs(sequence)[0].control_rig
    frames = [unreal.FrameNumber(i) for i in range(sequence.get_playback_start(), sequence.get_playback_end())]
    right = rigs.get_control_rig_world_transforms(sequence, rig, "hand_r_fk_ctrl", frames)
    for transform in right:
        transform.scale3d = unreal.Vector(1, 1, 1)
    hit = marker(sequence)
    left = rigs.get_control_rig_world_transform(sequence, rig, "hand_l_ik_ctrl", unreal.FrameNumber(hit))
    seek(hit)
    editor.force_update()
    mesh = editor.get_bound_objects(sequence.get_binding_id(binding_for(sequence)))[0].skeletal_mesh_component
    math = unreal.MathLibrary
    shaft = unreal.Vector(-.42, 0, .91).normal()
    target = math.transform_location(mesh.get_socket_transform("weapon_r"), unreal.Vector(-6.5, .5, .4) + shaft * 9)
    palm = math.transform_location(mesh.get_socket_transform("weapon_l"), unreal.Vector(6.5, -.5, -.4))
    left.translation += target - palm
    offset = math.make_relative_transform(left, right[hit - sequence.get_playback_start()])
    switch = channels["arm_l_fk_ik_switch"]
    for k in switch.get_keys():
        k.set_value(True)
    switch.add_key(frames[0], True)
    rigs.set_control_rig_world_transforms(sequence, rig, "hand_l_ik_ctrl", frames,
                                          [math.compose_transforms(offset, t) for t in right])


def backhand_take():
    mesh = unreal.load_asset(MESH)
    original = BACKHAND + "/LS_3B5"
    base = (assets.load_asset(original) if assets.does_asset_exist(original)
            else setup(mesh, source(mesh, "3B5", BACKHAND), "3B5", BACKHAND))
    if base.get_playback_start() != 0 or base.get_playback_end() != 94 or marker(base) != 62:
        raise ValueError("Expected the original 3B5 sequence with contact at 62.")
    sequence, channels, key = extend(base, 18, 34)
    resolution = sequence.get_tick_resolution()
    ticks = resolution.numerator / (resolution.denominator * RATE)
    with unreal.ScopedEditorTransaction("Shape the 3B5 step, grip and recovery"):
        for axis in ("X", "Y"):
            at, speed = join_capture(channels[f"root_ctrl.Location.{axis}"], -15, 0, 10, ticks)
            join_capture(channels[f"body_offset_ctrl.Location.{axis}"], -15, 0, 10, ticks)
            foot = channels[f"foot_l_ik_ctrl.Location.{axis}"]
            plant = foot.get_keys()[10].get_value() + at
            join_capture(foot, -15, plant, 10, ticks, arrival=-speed)
        join_capture(channels["body_ctrl.Rotation.Z"], -18, -24, 1, ticks)
        join_capture(channels["body_ctrl.Location.Z"], -18, -14, 10, ticks)
        key(-18, "head", RZ=12, RY=6)
        key(-18, "neck_01", RZ=3, RY=2)
        key(-18, "neck_02", RZ=4, RY=1)
        key(-18, "arm_l_pv_ik", TX=7, TY=5, TZ=-22)
        for prop in ("Location.Z", "Rotation.X"):
            join_capture(channels["foot_l_ik_ctrl." + prop], -18, 0, 10, ticks, arrival=0)
        key(-18, "leg_l_pv_ik", TX=2, TY=16, TZ=24)
        key(-18, "leg_r_pv_ik", TX=0, TY=13, TZ=27)
        key(-18, "foot_r_ik", TX=11, TY=-1, TZ=0, RX=0, RZ=-10)
        key(-12, "foot_r_ik", TX=9, TY=1, TZ=2, RX=7, RZ=9)
        key(-4, "foot_r_ik", TX=-1, TY=14, TZ=13, RX=34, RZ=69)

        # The captured wrap passes through the mannequin's right shoulder. Open the elbow and lift the head of the racket.
        for control, axis, degrees in (("upperarm", "X", 12), ("lowerarm", "Z", -17),
                                       ("hand", "X", -12), ("hand", "Z", -30)):
            for k in channels[f"{control}_r_fk_ctrl.Rotation.{axis}"].get_keys():
                frame = k.get_time().frame_number.value
                if 79 <= frame <= 93:
                    t = (frame - 78) / 15
                    k.set_value(k.get_value() + degrees * t * t * (3 - 2 * t))

        key(97, "foot_l_ik", TX=12, TY=2, TZ=0, RX=0, RZ=-7)
        key(98, "foot_r_ik", TX=-9, TY=-1, TZ=0, RX=0, RZ=-6)
        key(106, "foot_r_ik", TX=-4, TY=-3, TZ=9, RX=13, RZ=-9)
        key(115, "foot_r_ik", TX=8, TY=-5, TZ=7, RX=8, RZ=-7)
        key(123, "foot_r_ik", TX=13, TY=-6, TZ=0, RX=0, RZ=-6)
        key(100, "body", TX=3, TY=2, TZ=-9, RZ=12)
        key(112, "body", TX=5, TY=1, TZ=-16, RZ=5)
        key(127, "body", TX=0, TY=0, TZ=-14, RZ=0)
        key(127, "leg_r_pv_ik", TX=0, TY=15, TZ=25)
        key(127, "leg_l_pv_ik", TX=0, TY=15, TZ=25)
        for n in ("spine_01", "spine_02", "spine_03", "neck_01", "neck_02", "head"):
            key(127, n, RZ=0)
        key(127, "clavicle_r", RZ=-6)
        key(127, "clavicle_l", RZ=4, RY=0)
        key(127, "upperarm_r_fk", RX=-42, RY=-29, RZ=53)
        key(127, "lowerarm_r_fk", RZ=85)
        key(127, "hand_r_fk", RX=-25, RY=24, RZ=-39)
        key(127, "arm_l_pv_ik", TX=-3, TY=17, TZ=-20)
        editor.refresh_current_level_sequence()
        editor.force_update()
        support_hand(sequence, channels)
        assets.set_metadata_tag(sequence, "StrokeStudioFootContacts", "3B5")
    return review(sequence, -12)


def step_contacts(clip, start, pattern):
    # Epic's Foot Placement reads 1 as planted. Frames here are on the original 100 Hz Studio timeline.
    def curve(name, frames, values):
        library.add_curve(clip, name)
        library.add_float_curve_keys(clip, name, [(f - start) / RATE for f in frames], values)

    if pattern == "3B5":
        curve("contact_r", [-17, -12, 16, 21, 79, 86, 119, 123], [1., 0., 0., 1., 1., 0., 0., 1.])
        curve("contact_l", [-18, 21, 29, 93, 97], [1., 1., 0., 0., 1.])
    else:
        curve("contact_r", [-17, -13, 32, 37, 75, 80, 92, 96, 108, 113], [0., 1., 1., 0., 0., 1., 1., 0., 0., 1.])
        curve("contact_l", [-16, -12, 30, 35, 66, 71, 91, 95], [1., 0., 0., 1., 1., 0., 0., 1.])


def match_foot_targets(clip):
    modifier = unreal.CopyBonesModifier()
    pairs = []
    for foot in ("foot_l", "foot_r"):
        pair = unreal.BoneReferencePair()
        pair.get_editor_property("source_bone").set_editor_property("bone_name", foot)
        pair.get_editor_property("target_bone").set_editor_property("bone_name", "ik_" + foot)
        pairs.append(pair)
    modifier.set_editor_property("bone_pairs", pairs)
    modifier.on_apply(clip)


def bake(*, study=None):
    sequence = current()
    editor.pause()
    index = marker(sequence) - sequence.get_playback_start()
    if not 0 < index < sequence.get_playback_end() - sequence.get_playback_start():
        raise ValueError("Move Contact inside the playback range before baking.")
    trial = sequence.get_name().split("_")[1]
    folder = sequence.get_path_name().rsplit("/", 1)[0]
    step = assets.get_metadata_tag(sequence, "StrokeStudioFootContacts")
    if step:
        first, last = {"4F4_Step": (-17, 113), "3B5": (-18, 123)}[step]
        if sequence.get_playback_start() > first or sequence.get_playback_end() <= last:
            raise ValueError(f"Keep the {trial} foot contact keys inside the playback range.")
    number = latest_number(f"A_{trial}_v", folder)
    if study is not None and (not number or not re.fullmatch("[A-Za-z]+", study)):
        raise ValueError("A study needs a numbered baseline and a letters-only name.")
    name = f"A_{trial}_v{number:03}_{study}" if study else f"A_{trial}_v{number + 1:03}"
    if any(assets.does_asset_exist(f"{root}/{name}") for root in (folder, "/Game/Tennis/Strokes/" + folder.split("/")[-1])):
        raise ValueError(f"{name} already exists.")
    clip = animation(name, unreal.load_asset(MESH), folder)
    options = unreal.AnimSeqExportOption()
    options.record_in_world_space = False
    if not rigs.export_anim_sequence_from_sequencer(clip, options, binding_for(sequence), False):
        raise RuntimeError("Animation export failed")
    # The sample's Leg IK pins the visible feet to these targets after the montage plays.
    match_foot_targets(clip)
    if step:
        step_contacts(clip, sequence.get_playback_start(), step)
    original = assets.load_asset(f"{folder}/A_{trial}_Source")
    if original:
        assets.set_metadata_tag(clip, "Source", assets.get_metadata_tag(original, "Source"))
    assets.set_metadata_tag(clip, "StrokeStudioSequence", sequence.get_path_name())
    assets.set_metadata_tag(clip, "TennisWing", folder.split("/")[-1])
    assets.set_metadata_tag(clip, "TennisTrial", trial)
    assets.set_metadata_tag(clip, "TennisSource", f"3DTennisDS · {trial}")
    assets.set_metadata_tag(clip, "TennisVersion", name.removeprefix(f"A_{trial}_"))
    if step == "3B5":
        assets.set_metadata_tag(clip, "TennisTitle", "Two-handed backhand")
        assets.set_metadata_tag(clip, "TennisDescription", "Step across with the right foot, drive through waist-high contact and bring the left foot through.")
    if assets.get_metadata_tag(sequence, "StrokeStudioDrive") == "4F4":
        assets.set_metadata_tag(clip, "TennisTitle", "Load & drive")
        assets.set_metadata_tag(clip, "TennisDescription", "A deeper bend over the right leg and a gradual push into the captured stride. Compare the first step with Step & recovery.")
    finish(clip, index)
    import tennis_index
    tennis_index.export()
    return f"Saved {clip.get_name()} in {folder}"
