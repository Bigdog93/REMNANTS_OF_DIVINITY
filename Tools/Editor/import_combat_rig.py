"""Import only new articulated combat parts; existing level and asset edits are preserved."""
from pathlib import Path
import os
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
refresh = set(os.environ.get("REMNANTS_RIG_REFRESH", "").split(","))
for name in ("Pauldron", "Bracer", "Gauntlet", "Cuisse", "Greave", "Sabaton", "VigilLongsword",
             "VigilCuirass", "PilgrimHelm", "KeeperHelm", "PilgrimMantle", "KeeperMantle","OathGreatsword"):
    asset = "SM_" + name
    path = "/Game/CombatRig/" + asset
    if not unreal.EditorAssetLibrary.does_asset_exist(path) or name in refresh:
        task = unreal.AssetImportTask()
        task.filename = str(root / "ArtSource" / "CombatRig" / (asset + ".fbx"))
        task.destination_path = "/Game/CombatRig"
        task.automated = task.save = True
        task.replace_existing = name in refresh
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    if not mesh:
        raise RuntimeError("Import failed: " + path)
    unreal.log("Combat rig ready: " + path + " " + str(mesh.get_bounding_box()))

path = "/Game/CombatRig/M_BladeWake"
if not unreal.EditorAssetLibrary.does_asset_exist(path):
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_BladeWake", "/Game/CombatRig", unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    graph = unreal.MaterialEditingLibrary
    vertex = graph.create_material_expression(material, unreal.MaterialExpressionVertexColor, -240, 0)
    assert graph.connect_material_property(vertex, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert graph.connect_material_property(vertex, "A", unreal.MaterialProperty.MP_OPACITY)
    graph.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
