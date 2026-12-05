"""Import the generated warrior and sword without replacing existing project assets.

Run with the project's Unreal 5.8 editor and its Python plugin enabled. The
character keeps the rig's 190 cm scale. The sword is brought to approximately
the project's existing greatsword size and oriented along local +X; its origin
is placed at the approximate middle of the grip. No level is modified.
Then run setup_dark_fantasy_materials.py to connect the PBR texture maps.
"""
from pathlib import Path
import unreal as ue

root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
source = root / 'ArtSource' / 'Meshy' / 'DarkFantasyWarrior'
base = '/Game/Characters/DarkFantasyWarrior'
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()

for filename, name, skeletal in [
    ('SK_DarkFantasyWarrior-Rigged.fbx', 'SK_DarkFantasyWarrior', True),
    ('SM_DarkSteelGreatsword.fbx', 'SM_DarkSteelGreatsword', False),
]:
    folder = base + ('/Character' if skeletal else '/Weapon')
    if assets.does_directory_exist(folder) and assets.list_assets(folder, recursive=True, include_folder=False):
        raise RuntimeError('Refusing to overwrite existing assets in ' + folder)
    source_file = source / filename
    if not source_file.is_file():
        raise RuntimeError('Missing source FBX: ' + str(source_file))
    job = ue.AssetImportTask()
    job.filename = str(source_file)
    job.destination_path = folder
    job.destination_name = name
    job.automated = True
    job.save = True
    job.replace_existing = False
    options = ue.FbxImportUI()
    options.set_editor_property('automated_import_should_detect_type', False)
    options.set_editor_property('import_mesh', True)
    options.set_editor_property('import_as_skeletal', skeletal)
    options.set_editor_property('import_materials', True)
    options.set_editor_property('import_textures', True)
    options.set_editor_property('import_animations', False)
    if skeletal:
        options.set_editor_property('create_physics_asset', False)
    else:
        data = options.get_editor_property('static_mesh_import_data')
        data.set_editor_property('import_uniform_scale', 1.7148)
        data.set_editor_property('import_rotation', ue.Rotator(pitch=90.0))
        data.set_editor_property('import_translation', ue.Vector(61.7, 0, 0))
    job.options = options
    tools.import_asset_tasks([job])
    imported = list(job.get_editor_property('imported_object_paths'))
    mesh = assets.load_asset(folder + '/' + name)
    if not mesh:
        raise RuntimeError('Import failed: ' + folder + '/' + name)
    for path in imported:
        item = assets.load_asset(path)
        if not item or not assets.save_loaded_asset(item, only_if_is_dirty=False):
            raise RuntimeError('Could not save imported object: ' + str(path))
    ue.log_warning('DARK_FANTASY_IMPORTED ' + str(imported))
    ue.log_warning('DARK_FANTASY_CLASS ' + mesh.get_class().get_name())
    ue.log_warning('DARK_FANTASY_BOUNDS ' + str(mesh.get_bounds() if skeletal else mesh.get_bounding_box()))
