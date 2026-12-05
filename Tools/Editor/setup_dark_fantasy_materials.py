"""Make PBR materials from the imported generated maps, without replacing materials.

FBX import creates a legacy Phong material, so connect the source base color,
normal, roughness and metallic maps to separate Unreal PBR inputs instead.
The generated normal maps use glTF's +Y convention; Unreal expects -Y.
"""
import unreal as ue

base = '/Game/Characters/DarkFantasyWarrior'
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary

for folder, prefix, mesh_name, material_name, skeletal in [
    ('Character', 'Material_0', 'SK_DarkFantasyWarrior', 'M_DarkFantasyWarrior', True),
    ('Weapon', 'texture_0', 'SM_DarkSteelGreatsword', 'M_DarkSteelGreatsword', False),
]:
    dest = base + '/' + folder
    matpath = dest + '/' + material_name
    if assets.does_asset_exist(matpath):
        raise RuntimeError('Refusing to overwrite existing material: ' + matpath)
    mesh = assets.load_asset(dest + '/' + mesh_name)
    suffixes = ['_baseColor', '_normal', '_roughness', '_metallic'] if skeletal else ['', '_normal', '_roughness', '_metallic']
    maps = [assets.load_asset(dest + '/' + prefix + suffix) for suffix in suffixes]
    if not mesh or any(not texture for texture in maps):
        raise RuntimeError('Missing mesh or source texture in ' + dest)
    maps[1].set_editor_property('flip_green_channel', True)
    for texture in maps[2:]:
        texture.set_editor_property('srgb', False)
        texture.set_editor_property('compression_settings', ue.TextureCompressionSettings.TC_MASKS)
    for texture in maps[1:]:
        if not assets.save_loaded_asset(texture, only_if_is_dirty=False):
            raise RuntimeError('Could not save texture ' + texture.get_path_name())
    material = tools.create_asset(material_name, dest, ue.Material, ue.MaterialFactoryNew())
    if not material:
        raise RuntimeError('Could not create ' + matpath)
    material.set_editor_property('two_sided', True)
    inputs = [ue.MaterialProperty.MP_BASE_COLOR, ue.MaterialProperty.MP_NORMAL,
              ue.MaterialProperty.MP_ROUGHNESS, ue.MaterialProperty.MP_METALLIC]
    samplers = [ue.MaterialSamplerType.SAMPLERTYPE_COLOR, ue.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR]
    for index, (texture, prop, sampler) in enumerate(zip(maps, inputs, samplers)):
        node = edit.create_material_expression(material, ue.MaterialExpressionTextureSample, -550, index * 220)
        node.set_editor_property('texture', texture)
        node.set_editor_property('sampler_type', sampler)
        if not edit.connect_material_property(node, 'RGB' if index < 2 else 'R', prop):
            raise RuntimeError('Could not connect ' + str(prop))
    edit.recompile_material(material)
    if not assets.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError('Could not save material ' + matpath)
    slot_property = 'materials' if skeletal else 'static_materials'
    slots = mesh.get_editor_property(slot_property)
    if len(slots) != 1:
        raise RuntimeError('Unexpected material slots on ' + mesh.get_path_name())
    slot = slots[0]
    slot.set_editor_property('material_interface', material)
    slots[0] = slot
    mesh.set_editor_property(slot_property, slots)
    if mesh.get_editor_property(slot_property)[0].get_editor_property('material_interface') != material:
        raise RuntimeError('Material assignment failed: ' + mesh.get_path_name())
    if not assets.save_loaded_asset(mesh, only_if_is_dirty=False):
        raise RuntimeError('Could not save mesh ' + mesh.get_path_name())
    ue.log_warning('PBR_READY ' + mesh.get_path_name() + ' ' + material.get_path_name())
