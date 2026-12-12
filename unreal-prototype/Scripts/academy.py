"""Build the editor level from the Blender export in Saved/Academy."""
from pathlib import Path
import unreal as u

source = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / "Academy"
folder = "/Game/Academy"
assets = u.AssetToolsHelpers.get_asset_tools()
lib = u.EditorAssetLibrary
mat = u.MaterialEditingLibrary
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)


def load(name):
    path = folder + "/" + name
    return lib.load_asset(path) if lib.does_asset_exist(path) else None


def imported(name, suffix):
    if load(name):
        return load(name)
    task = u.AssetImportTask()
    task.filename = str(source / (name + suffix))
    task.destination_path = folder
    task.automated = True
    task.save = True
    if suffix == ".fbx":
        options = u.FbxImportUI()
        options.import_materials = False
        options.import_textures = False
        options.static_mesh_import_data.set_editor_property("generate_lightmap_u_vs", False)
        options.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
        task.options = options
    assets.import_asset_tasks([task])
    if not load(name):
        raise RuntimeError(str(task.imported_object_paths))
    return load(name)


def material(name, texture, rgb, emissive=False, net=False):
    if load(name):
        return load(name)
    m = assets.create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    m.set_editor_property("two_sided", True)
    tex = mat.create_material_expression(m, u.MaterialExpressionTextureSample, -600, 0)
    tex.texture = texture
    color = mat.create_material_expression(m, u.MaterialExpressionConstant3Vector, -600, 260)
    color.constant = u.LinearColor(*rgb, 1)
    product = mat.create_material_expression(m, u.MaterialExpressionMultiply, -260, 0)
    mat.connect_material_expressions(tex, "RGB", product, "A")
    mat.connect_material_expressions(color, "", product, "B")
    if net:
        m.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
        mat.connect_material_property(color, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
        mat.connect_material_property(tex, "R", u.MaterialProperty.MP_OPACITY)
    elif emissive:
        m.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
        mat.connect_material_property(product, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        mat.connect_material_property(product, "", u.MaterialProperty.MP_BASE_COLOR)
        rough = mat.create_material_expression(m, u.MaterialExpressionConstant, -260, 200)
        rough.r = .83
        mat.connect_material_property(rough, "", u.MaterialProperty.MP_ROUGHNESS)
        if name in ("M_Acrylic","M_Surround"):
            spec = mat.create_material_expression(m, u.MaterialExpressionConstant, -260, 350)
            spec.r = .12
            mat.connect_material_property(spec, "", u.MaterialProperty.MP_SPECULAR)
        if name == "M_Paint":
            mat.connect_material_property(product,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    mat.recompile_material(m)
    lib.save_loaded_asset(m)
    return m


def prepare():
    court = imported("AcademyCourt", ".fbx")
    grain = imported("Grain", ".png")
    ridge = imported("Range", ".png")
    for i, slot in enumerate(court.get_editor_property("static_materials")):
        name = str(slot.material_slot_name)
        if not name.startswith("C_"):
            raise RuntimeError(name)
        rgb = [(v/255)**2.2 for v in bytes.fromhex(name[2:])]
        names = {"C_285293":"M_Acrylic","C_57765e":"M_Surround","C_f5f3e6":"M_Paint"}
        if name == "C_101719":
            surface = material("M_Net", imported("Cord",".png"), rgb, net=True)
        else:
            surface = material(names.get(name,"M_"+name), grain, rgb)
        court.set_material(i, surface)
    lib.save_loaded_asset(court)
    material("M_Range", ridge, [3.0]*3, True)
    return str(court.get_bounding_box())


def spawn(asset, name, location, pitch=0, yaw=0, roll=0):
    create = actors.spawn_actor_from_class if isinstance(asset, type) else actors.spawn_actor_from_object
    a = create(asset, u.Vector(*location),
                                       u.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    a.set_actor_label(name)
    return a


def build():
    if lib.does_asset_exist(folder + "/California"):
        raise RuntimeError("California already exists")
    if u.EditorLoadingAndSavingUtils.get_dirty_map_packages():
        raise RuntimeError("Save the current level first")
    world = u.EditorLoadingAndSavingUtils.new_blank_map(False)
    spawn(load("AcademyCourt"), "Academy", (0,0,0))
    for name, center, size in [
        ("Side screen", (950,-1000,170), (3,.04,3.4)),
        ("Clubhouse return", (1000,-1120,180), (.08,2.5,3.6)),
    ]:
        p = spawn(u.load_asset("/Engine/BasicShapes/Cube"), name, center)
        p.set_actor_scale3d(u.Vector(*size))
        p.static_mesh_component.set_material(0,load("M_C_174137"))
    sky = spawn(u.load_asset("/Engine/BasicShapes/Plane"), "Santa Rosa foothills",
                (10500,0,1760), roll=90, yaw=90)
    sky.set_actor_scale3d(u.Vector(267,77,1))
    sky.static_mesh_component.set_material(0,load("M_Range"))
    sky.static_mesh_component.set_cast_shadow(False)
    sun = spawn(u.DirectionalLight, "Afternoon", (0,0,1600), -39, -33)
    sun.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sun.light_component.set_intensity(6.5)
    sun.light_component.set_light_color(u.LinearColor(1,.85,.67,1))
    spawn(u.SkyAtmosphere, "Desert sky", (0,0,0))
    fill = spawn(u.SkyLight, "Skylight", (0,0,800))
    fill.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    fill.light_component.set_intensity(4)
    fill.light_component.recapture_sky()
    camera = spawn(u.CameraActor, "Baseline view", (-1860,0,385), -15)
    camera.camera_component.set_field_of_view(82)
    camera.set_editor_property("auto_activate_for_player", u.AutoReceiveInput.PLAYER0)
    editor.set_level_viewport_camera_info(camera.get_actor_location(), camera.get_actor_rotation())
    level = u.get_editor_subsystem(u.LevelEditorSubsystem)
    level.set_level_viewport_fov(82,level.get_active_viewport_config_key())
    actors.set_selected_level_actors([])
    return u.EditorLoadingAndSavingUtils.save_map(world, folder+"/California")


if __name__ == "__main__":
    if lib.does_asset_exist(folder + "/California"):
        raise RuntimeError("Open the existing California map instead of rebuilding it")
    prepare()
    build()
