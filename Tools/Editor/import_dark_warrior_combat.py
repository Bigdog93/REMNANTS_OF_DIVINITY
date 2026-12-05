"""Import the checked-in target-bind FBXs as combat-only Unreal assets."""
import os
from pathlib import Path
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
source = root/"ArtSource/Meshy/DarkFantasyWarrior/Combat"
base = "/Game/Characters/DarkFantasyWarrior"
combat = base+"/Combat"
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()

def import_fbx(name, folder, skeleton=None):
    path = folder+"/"+name
    existing = assets.load_asset(path) if assets.does_asset_exist(path) else None
    replace = name in os.environ.get("REMNANTS_REFRESH_WARRIOR","").split(",")
    if existing and not replace:
        return existing
    job = ue.AssetImportTask()
    job.filename = str(source/(name+".fbx"))
    job.destination_path = folder
    job.destination_name = name
    job.automated = True
    job.replace_existing = replace
    options = ue.FbxImportUI()
    options.set_editor_property("automated_import_should_detect_type",False)
    options.set_editor_property("import_as_skeletal",True)
    import_type = ue.FBXImportType.FBXIT_ANIMATION if skeleton else ue.FBXImportType.FBXIT_SKELETAL_MESH
    options.set_editor_property("mesh_type_to_import",import_type)
    options.set_editor_property("original_import_type",import_type)
    options.set_editor_property("import_mesh",not skeleton)
    options.set_editor_property("import_materials",False)
    options.set_editor_property("import_textures",False)
    options.set_editor_property("create_physics_asset",False)
    options.set_editor_property("import_animations",bool(skeleton))
    if skeleton:
        options.set_editor_property("skeleton",skeleton)
        data = options.get_editor_property("anim_sequence_import_data")
        data.set_editor_property("use_default_sample_rate",True)
        # Tiny rotation round-offs on the target may remain, but use the target's full root motion.
    job.options = options
    tools.import_asset_tasks([job])
    paths = [str(item) for item in job.get_editor_property("imported_object_paths")]
    ue.log("WARRIOR_IMPORT "+str(paths))
    result = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if not result or not paths:
        raise RuntimeError("Missing import "+path)
    return result

mesh_name = "SK_DarkFantasyWarriorCombat"
mesh = import_fbx(mesh_name,combat)
skeleton = mesh.get_editor_property("skeleton")
assert skeleton.get_path_name().startswith(combat+"/")
def combat_material(name, source_folder, prefix, color_suffix, skeletal):
    path = combat+"/"+name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    material = tools.create_asset(name,combat,ue.Material,ue.MaterialFactoryNew())
    material.set_editor_property("two_sided",True)
    edit = ue.MaterialEditingLibrary
    if skeletal:
        edit.set_base_material_usage(material,ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    for index,(suffix,sampler,channel,prop) in enumerate((
        (color_suffix,ue.MaterialSamplerType.SAMPLERTYPE_COLOR,"RGB",ue.MaterialProperty.MP_BASE_COLOR),
        ("_normal",ue.MaterialSamplerType.SAMPLERTYPE_NORMAL,"RGB",ue.MaterialProperty.MP_NORMAL),
        ("_roughness",ue.MaterialSamplerType.SAMPLERTYPE_MASKS,"R",ue.MaterialProperty.MP_ROUGHNESS),
        ("_metallic",ue.MaterialSamplerType.SAMPLERTYPE_MASKS,"R",ue.MaterialProperty.MP_METALLIC),
    )):
        node = edit.create_material_expression(material,ue.MaterialExpressionTextureSample,-550,index*220)
        texture = assets.load_asset(base+"/"+source_folder+"/"+prefix+suffix)
        assert texture
        node.set_editor_property("texture",texture)
        node.set_editor_property("sampler_type",sampler)
        assert edit.connect_material_property(node,channel,prop)
    edit.recompile_material(material)
    assert assets.save_loaded_asset(material,only_if_is_dirty=False)
    return material

material = combat_material("M_WarriorCombat","Character","Material_0","_baseColor",True)
sword_material = combat_material("M_WarriorGreatsword","Weapon","texture_0","",False)
sword_path = combat+"/SM_DarkSteelGreatswordCombat"
sword = assets.load_asset(sword_path) if assets.does_asset_exist(sword_path) else assets.duplicate_asset(
    base+"/Weapon/SM_DarkSteelGreatsword",sword_path)
assert sword
sword.set_material(0,sword_material)
assert assets.save_loaded_asset(sword,only_if_is_dirty=False)
ue.log("WARRIOR_COMBAT_SWORD "+str(sword.get_bounding_box()))
materials = list(mesh.get_editor_property("materials"))
for entry in materials:
    entry.set_editor_property("material_interface",material)
mesh.set_editor_property("materials",materials)

if not assets.save_loaded_asset(mesh,only_if_is_dirty=False):
    raise RuntimeError("Cannot save derived mesh")
if not assets.save_loaded_asset(skeleton,only_if_is_dirty=False):
    raise RuntimeError("Cannot save derived skeleton")
ue.log("WARRIOR_COMBAT_BOUNDS "+str(mesh.get_bounds()))
pose = ue.AnimPoseExtensions.get_reference_pose(skeleton)
def bone_transform(name):
    return ue.AnimPoseExtensions.get_ref_bone_pose(pose,name,ue.AnimPoseSpaces.WORLD)

locations = {name:bone_transform(name).translation for name in
    ("Head","headfront","RightHand","RightForeArm","LeftHand","GripOrigin","GripForward","GripTop")}
ue.log("WARRIOR_REF "+str(locations))
assert ue.WarriorRigAuthoringLibrary.author_greatsword_socket(mesh)
assert assets.save_loaded_asset(mesh,only_if_is_dirty=False)
for fbx in sorted(source.glob("A_Warrior*.fbx")):
    animation = import_fbx(fbx.stem,combat+"/Animation",skeleton)
    assert animation.get_editor_property("skeleton")==skeleton
    if not assets.save_loaded_asset(animation,only_if_is_dirty=False):
        raise RuntimeError("Cannot save "+fbx.stem)
    ue.log("WARRIOR_COMBAT_CLIP "+fbx.stem+" "+str(animation.get_play_length()))
    for fraction in (0.,.4,.6):
        sample = ue.AnimPoseExtensions.get_anim_pose_at_time(animation,animation.get_play_length()*fraction,
                                                            ue.AnimPoseEvaluationOptions())
        arm = [ue.AnimPoseExtensions.get_bone_pose(sample,name,ue.AnimPoseSpaces.WORLD).translation for name in
               ("RightForeArm","RightHand","GripOrigin","GripForward","LeftHand")]
        ue.log(f"WARRIOR_ARM {fbx.stem} {fraction} length={(arm[0]-arm[1]).length():.2f} {arm}")

