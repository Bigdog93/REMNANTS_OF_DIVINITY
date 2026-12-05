"""Create the opt-in one-node warrior combo graph without replacing existing assets."""
import unreal as ue

folder = '/Game/Characters/DarkFantasyWarrior/Combat'
name = 'DA_WarriorComboPreview'
path = folder + '/' + name
assets = ue.EditorAssetLibrary
if assets.does_asset_exist(path):
    raise RuntimeError('Refusing to overwrite ' + path)
clip = ue.load_asset(folder + '/Animation/A_Warrior_Attack_01_GripTest')
if not clip or clip.get_play_length() < .80:
    raise RuntimeError('Expected the verified 0.80-second sweep copy')

factory = ue.DataAssetFactory()
factory.set_editor_property('data_asset_class', ue.WarriorComboGraph)
graph = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, ue.WarriorComboGraph, factory)
if not graph:
    raise RuntimeError('Could not create ' + path)

def window(first, last):
    result = ue.WarriorComboWindow()
    result.set_editor_property('open', first)
    result.set_editor_property('close', last)
    return result

edge = ue.WarriorComboTransition()
edge.set_editor_property('input', ue.WarriorComboInput.EVADE)
node = ue.WarriorComboNode()
for prop, value in dict(animation=clip, damage_multiplier=1.0, stagger_power=22.0, attack_speed=1.0,
        hit_window=window(.24, .49), cancel_window=window(.49, .80), recovery_duration=.31,
        allowed_transitions=[edge], required_weapon_pose='Ready', exit_weapon_pose='Ready',
        movement_policy=ue.WarriorComboMovement.LIMITED).items():
    node.set_editor_property(prop, value)
graph.set_editor_property('entry_node', 'Attack_01')
graph.set_editor_property('nodes', {ue.Name('Attack_01'): node})
if not assets.save_loaded_asset(graph, only_if_is_dirty=False):
    raise RuntimeError('Could not save ' + path)
ue.log('WARRIOR_COMBO_PREVIEW_CREATED ' + graph.get_path_name())
