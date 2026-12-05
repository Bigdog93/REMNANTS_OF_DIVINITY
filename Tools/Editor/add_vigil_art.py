"""Import missing armour parts and add the original belfry backdrop to FirstSanctum."""
from pathlib import Path
from datetime import datetime
import shutil
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
names = ("SM_PilgrimHarness", "SM_WardenHarness", "SM_VigilLeg", "SM_VigilArm", "SM_DrownedBelfries")
for name in names:
    path = "/Game/Vigil/" + name
    if ue.EditorAssetLibrary.does_asset_exist(path):
        continue
    task = ue.AssetImportTask()
    task.filename = str(root / "ArtSource" / "Vigil" / (name+".fbx"))
    task.destination_path = "/Game/Vigil"
    task.automated = True
    task.save = True
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    if not ue.EditorAssetLibrary.load_asset(path):
        raise RuntimeError("Missing vigil asset " + name)

level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
assert level.load_level("/Game/Maps/FirstSanctum")
existing = actors.get_all_level_actors()
if not any(a.get_actor_label() == "Drowned belfries" for a in existing):
    snapshot = root/"Saved"/"ArtBackups"/datetime.now().strftime("%Y%m%d-%H%M%S")
    snapshot.mkdir(parents=True, exist_ok=True)
    shutil.copy2(root/"Content"/"Maps"/"FirstSanctum.umap", snapshot/"FirstSanctum.umap")
    city = actors.spawn_actor_from_class(ue.StaticMeshActor, ue.Vector(0,0,-160))
    city.set_actor_label("Drowned belfries")
    city.static_mesh_component.set_static_mesh(ue.EditorAssetLibrary.load_asset("/Game/Vigil/SM_DrownedBelfries"))
    city.set_actor_enable_collision(False)
    city.static_mesh_component.set_collision_profile_name("NoCollision")
    city.static_mesh_component.set_cast_shadow(False)
    if not any(isinstance(a,ue.SkyAtmosphere) for a in existing):
        atmosphere = actors.spawn_actor_from_class(ue.SkyAtmosphere, ue.Vector(0,0,0))
        atmosphere.set_actor_label("Evening atmosphere")
    if not any(isinstance(a,ue.SkyLight) for a in existing):
        fill = actors.spawn_actor_from_class(ue.SkyLight, ue.Vector(0,0,600))
        fill.set_actor_label("Cold nave fill")
        fill.light_component.set_editor_property("mobility",ue.ComponentMobility.MOVABLE)
        fill.light_component.set_editor_property("intensity",.65)
    assert level.save_current_level()
ue.log("Vigil art ready")
