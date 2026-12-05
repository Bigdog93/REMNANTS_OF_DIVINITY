"""Create missing Phase 2 class definitions. Existing designer edits are preserved."""
import unreal as ue

def create(name, discipline, summary, controls, speed, arm, fov, blade_scale):
    directory = "/Game/Classes"
    asset_name = "DA_" + name
    if ue.EditorAssetLibrary.does_asset_exist(directory + "/" + asset_name):
        return
    definition_class = ue.load_class(None, "/Script/Remnants.VocationDefinition")
    factory = ue.DataAssetFactory()
    factory.set_editor_property("data_asset_class", definition_class)
    asset = ue.AssetToolsHelpers.get_asset_tools().create_asset(asset_name, directory, definition_class, factory)
    assert asset
    for key, value in dict(title=name, summary=summary, controls=controls,
                           discipline=ue.load_class(None, "/Script/Remnants." + discipline),
                           walk_speed=speed, camera_distance=arm, field_of_view=fov, weapon_scale=blade_scale).items():
        asset.set_editor_property(key, value)
    assert ue.EditorAssetLibrary.save_loaded_asset(asset)

create("Warrior", "WarriorCombat", "Time a guard to break posture. Hold a cut for more weight.",
       "Cut / hold   LMB / RB      Guard   RMB / LB      Resolve   F / Y      Roll   Space / A",
       460, 365, 82, 1.2)
create("Rogue", "RogueCombat", "Rush between targets. Launch a warden and follow it into the air.",
       "Flurry   LMB / RB      Rush   RMB / LB      Launcher   F / Y      Evade   Space / A",
       600, 410, 91, .68)
ue.log("Sanctum vocation assets ready")
