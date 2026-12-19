"""Stroke Studio's local Sequencer workbench for the Lublin 4F4 trial."""

import re

import unreal

FOLDER = "/Game/Generated/StrokeStudio/Forehand"
MESH = "/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin"
BODY = "/Game/Characters/Mannequins/Rigs/CR_Mannequin_Body"
RATE = 100
COUNT = 85
BASELINE = -1330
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


def create(name, factory, kind):
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, kind, factory)
    if not asset:
        raise RuntimeError(f"Could not create {name}")
    return asset


def animation(name, mesh):
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", mesh.get_editor_property("skeleton"))
    return create(name, factory, unreal.AnimSequence)


def finish(clip, contact):
    library.set_root_motion_enabled(clip, True)
    library.add_animation_notify_track(clip, "Stroke")
    library.add_animation_sync_marker(clip, "Contact", contact / RATE, "Stroke")
    if not assets.save_loaded_asset(clip, False):
        raise RuntimeError(f"Could not save {clip.get_name()}")


def source(mesh):
    name = "A_4F4_Source"
    if assets.does_asset_exist(f"{FOLDER}/{name}"):
        return unreal.load_asset(f"{FOLDER}/{name}")
    import forehand_capture
    tracks, strike = forehand_capture.retarget(reference_pose(mesh))
    if len(tracks["root"][0]) != COUNT:
        raise ValueError("Expected 85 samples of 4F4")
    clip = animation(name, mesh)
    data = clip.controller
    data.open_bracket("Import 4F4", False)
    try:
        data.remove_all_bone_tracks(False)
        # A new asset starts at 30 Hz. Unreal requires a common multiple when changing rates.
        data.set_number_of_frames(unreal.FrameNumber(3), False)
        data.set_frame_rate(unreal.FrameRate(300, 1), False)
        data.set_frame_rate(unreal.FrameRate(RATE, 1), False)
        data.set_number_of_frames(unreal.FrameNumber(COUNT - 1), False)
        scale = [unreal.Vector(1, 1, 1)] * COUNT
        for name, (translation, rotation) in tracks.items():
            positions = [unreal.Vector(*v) for v in translation.tolist()]
            rotations = [unreal.Quat(*q) for q in rotation.tolist()]
            if not data.add_bone_curve(name, False) or not data.set_bone_track_keys(name, positions, rotations, scale, False):
                raise RuntimeError(f"Failed to import {name}")
    finally:
        unreal.StrokeStudioLibrary.complete_import(clip)
        data.close_bracket(False)
    assets.set_metadata_tag(clip, "Source", forehand_capture.optical.CREDIT)
    finish(clip, strike)
    return clip


def setup(mesh, clip):
    sequence = create("LS_4F4", unreal.LevelSequenceFactoryNew(), unreal.LevelSequence)
    sequence.set_display_rate(unreal.FrameRate(RATE, 1))
    sequence.set_playback_start(0)
    sequence.set_playback_end(COUNT)
    sequence.set_view_range(-.03, .88)
    contact = unreal.FrameNumber(round(library.get_animation_sync_markers(clip)[0].get_editor_property("time") * RATE))
    sequence.add_marked_frame_range_to_sequence(contact, contact, label="Contact")
    editor.open_level_sequence(sequence)
    subsystem = unreal.get_editor_subsystem(unreal.LevelSequenceEditorSubsystem)
    binding = subsystem.add_spawnable_from_instance(sequence, mesh)
    binding.set_name("4F4 Forehand")
    transform = next(t for t in binding.get_tracks() if isinstance(t, unreal.MovieScene3DTransformTrack))
    section = transform.get_sections()[0]
    section.set_range(0, COUNT)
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
            section, clip, component, zero, False, zero, zero, interpolation=unreal.MovieSceneKeyInterpolation.LINEAR):
        raise RuntimeError("The body rig could not solve 4F4")
    # The solve ends the section on the last key. Sequencer's end is exclusive.
    section.set_range(0, COUNT)
    editor.refresh_current_level_sequence()
    editor.force_update()
    controls(sequence, False)
    if not assets.save_loaded_asset(sequence, False):
        raise RuntimeError("Could not save the 4F4 sequence")
    return sequence


def current():
    sequence = editor.get_current_level_sequence()
    if not sequence or sequence.get_path_name() != f"{FOLDER}/LS_4F4.LS_4F4":
        raise RuntimeError("Open 4F4 in Sequencer first.")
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


def marker(sequence):
    for mark in sequence.get_marked_frames_from_sequence():
        if mark.label == "Contact":
            return mark.get_start_frame().value
    raise RuntimeError("Add a Contact mark in Sequencer first.")


def contact():
    index = marker(current())
    seek(index)
    return f"Contact   /   frame {index}   ·   {index / RATE:.2f} s"


def play(speed):
    current()
    seek(0)
    editor.set_playback_speed(speed)
    editor.play()
    return "Real time" if speed == 1 else "Quarter speed"


def view(angle):
    current()
    focus = unreal.Vector(BASELINE + 50, 12, 90)
    offset = {"Court": (-202, 166, 50), "Side": (0, 280, 15), "Front": (186, 176, 22)}[angle]
    camera = focus + unreal.Vector(*offset)
    rotation = unreal.MathLibrary.find_look_at_rotation(camera, focus)
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(camera, rotation)
    return angle + " view"


def open_studio():
    if not assets.does_asset_exist(MESH) or not assets.does_asset_exist(BODY):
        raise RuntimeError("Launch studio with Game Animation Sample and the template mannequin installed.")
    path = FOLDER + "/LS_4F4"
    if assets.does_asset_exist(path):
        sequence = unreal.load_asset(path)
        editor.open_level_sequence(sequence)
    else:
        mesh = unreal.load_asset(MESH)
        sequence = setup(mesh, source(mesh))
    contact()
    preview(sequence)
    view("Court")
    return "Paused at estimated contact. Toggle rig to edit in Sequencer."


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


def bake():
    sequence = current()
    editor.pause()
    index = marker(sequence)
    versions = [int(m[1]) for path in assets.list_assets(FOLDER, False) if (m := re.search(r"/A_4F4_v(\d+)\.", path))]
    number = max(versions, default=0) + 1
    clip = animation(f"A_4F4_v{number:03}", unreal.load_asset(MESH))
    options = unreal.AnimSeqExportOption()
    options.record_in_world_space = False
    if not rigs.export_anim_sequence_from_sequencer(clip, options, binding_for(sequence), False):
        raise RuntimeError("Animation export failed")
    # The sample's Leg IK pins the visible feet to these targets after the montage plays.
    match_foot_targets(clip)
    finish(clip, index)
    return f"Saved {clip.get_name()} in StrokeStudio/Forehand"
