"""Author the initial map and import the Blender kit in a fresh project. Never overwrite a map."""
from pathlib import Path
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
level_path = "/Game/Maps/FirstSanctum"
assets = ue.EditorAssetLibrary
if assets.does_asset_exist(level_path):
    raise RuntimeError(f"{level_path} exists. Edit the authored map in the level editor.")

tools = ue.AssetToolsHelpers.get_asset_tools()
for source in sorted((root / "ArtSource" / "Prototype").glob("*.fbx")):
    dest = "/Game/Prototype/" + source.stem
    if assets.does_asset_exist(dest):
        continue
    job = ue.AssetImportTask()
    job.filename = str(source)
    job.destination_path = "/Game/Prototype"
    job.automated = True
    job.save = True
    tools.import_asset_tasks([job])
    if not assets.does_asset_exist(dest):
        raise RuntimeError(f"Import failed for {source}")

levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
if not levels.new_level(level_path):
    raise RuntimeError("Could not create FirstSanctum")

def place(cls, label, xyz, rot=None):
    actor = actors.spawn_actor_from_class(cls, ue.Vector(*xyz), rot or ue.Rotator())
    if not actor:
        raise RuntimeError(label)
    actor.set_actor_label(label)
    return actor

def mesh(asset, label, xyz, scale, collision=True, yaw=0):
    obj = place(ue.StaticMeshActor, label, xyz, ue.Rotator(yaw=yaw))
    comp = obj.static_mesh_component
    comp.set_static_mesh(assets.load_asset(asset))
    if not comp.static_mesh:
        raise RuntimeError(asset)
    if not collision:
        comp.set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
    obj.set_actor_scale3d(ue.Vector(*scale))
    return obj

stone = "/Engine/BasicShapes/Cube"
floor = mesh(stone, "Cloister floor", (0,0,-40), (34,25,.8))
mesh("/Game/Prototype/SM_CloisterPavement", "Cloister paving", (0,0,1.6), (1,1,1), False)
stone_material = assets.load_asset("/Game/Prototype/Sanctum_Basalt")
if stone_material:
    floor.static_mesh_component.set_material(0, stone_material)
for pos, scale in [((0,1250,65),(34,.50,1.30)), ((0,-1250,65),(34,.50,1.30)),
                   ((1700,0,65),(.50,25,1.30)), ((-1700,0,65),(.50,25,1.30))]:
    wall = mesh(stone, "Cloister parapet", pos, scale)
    if stone_material:
        wall.static_mesh_component.set_material(0, stone_material)
for x in (-1150,-380,390,1160):
    for side in (-1,1):
        mesh("/Game/Prototype/SM_VotiveArch", "Processional arch", (x,side*1195,0), (1,1,1), False, 90)
mesh("/Game/Prototype/SM_VotiveArch", "Eastern gate", (1655,0,0), (1.4,1.4,1.4), False)
place(ue.PlayerStart, "Inheritor arrival", (-850,0,94))
warden_class = ue.load_class(None, "/Script/Remnants.AshWarden")
for x,y in ((-120,-60),(650,290),(1060,-380)):
    place(warden_class, "Ash warden", (x,y,94), ue.Rotator(yaw=180))
sun = place(ue.DirectionalLight, "Dusk through the nave", (-800,-650,940), ue.Rotator(pitch=-39, yaw=32))
sun.light_component.set_editor_property("intensity", 3.4)
sun.light_component.set_light_color(ue.LinearColor(1,.77,.53))
for xyz, color, intensity, radius in [((-500,350,440),(.36,.58,1),52,2100),
                                      ((1200,0,400),(1,.44,.17),80,1500)]:
    light = place(ue.PointLight, "Shrine light", xyz)
    light.point_light_component.set_editor_property("mobility", ue.ComponentMobility.MOVABLE)
    light.point_light_component.set_editor_property("attenuation_radius", radius)
    light.light_component.set_editor_property("intensity", intensity)
    light.light_component.set_light_color(ue.LinearColor(*color))
fog = place(ue.ExponentialHeightFog, "Cloister haze", (0,0,-100))
fog.component.set_editor_property("fog_density", .018)
if not levels.save_current_level():
    raise RuntimeError("Map save failed")
ue.log("FirstSanctum authoring complete")
