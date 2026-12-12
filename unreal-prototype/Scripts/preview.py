import unreal as u

editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
if (editor.get_editor_world().get_path_name() != "/Engine/Maps/Entry.Entry"
        or u.EditorLoadingAndSavingUtils.get_dirty_map_packages()):
    raise RuntimeError("Start from the unmodified Entry map")

world = u.EditorLoadingAndSavingUtils.new_blank_map(False)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
cube = u.load_asset("/Engine/BasicShapes/Cube")


def box(name, x, y, z, width, depth, height):
    actor = actors.spawn_actor_from_object(cube, u.Vector(x, y, z))
    actor.set_actor_label(name)
    actor.set_actor_scale3d(u.Vector(width / 100, depth / 100, height / 100))
    return actor


surface = box("Practice surface", 0, 0, -5, 3600, 1800, 10)
surface.static_mesh_component.set_material(0, u.load_asset("/Engine/EditorMeshes/ColorCalibrator/M_GreyBall"))
for side in (-1, 1):
    box("Baseline", 1188.5 * side, 0, 1, 10, 823, 2)
    box("Sideline", 0, 411.5 * side, 1, 2377, 5, 2)
    box("Service line", 640 * side, 0, 1, 5, 823, 2)
    box("Post", 0, 503 * side, 53.5, 8, 8, 107)
box("Centre service line", 0, 0, 1, 1280, 5, 2)
box("Net tape", 0, 0, 98, 4, 1006, 6)
actors.spawn_actor_from_class(u.DirectionalLight, u.Vector(0, 0, 900),
                              u.Rotator(roll=0, pitch=-32, yaw=50))
actors.spawn_actor_from_class(u.SkyAtmosphere, u.Vector(0, 0, 0))
editor.set_level_viewport_camera_info(u.Vector(-2600, 0, 1250),
                                      u.Rotator(roll=0, pitch=-36, yaw=0))
actors.set_selected_level_actors([])
print(world.get_path_name(), len(actors.get_all_level_actors()))
