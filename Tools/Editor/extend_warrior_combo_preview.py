"""Add the second preview node while retaining the existing first node and its tuning."""
import unreal as ue

base = '/Game/Characters/DarkFantasyWarrior/Combat'
graph = ue.load_asset(base + '/DA_WarriorComboPreview')
clip = ue.load_asset(base + '/Animation/A_WarriorReversal')
if not graph or not clip:
    raise RuntimeError('Missing preview graph or verified second-attack candidate')
nodes = dict(graph.get_editor_property('nodes').items())
entries = {str(key).lower(): key for key in nodes}
if set(entries) != {'attack_01'}:
    raise RuntimeError('Expected exactly one existing node; refusing to overwrite edits')
first_key = entries['attack_01']
first = nodes[first_key]
if first.get_editor_property('animation').get_skeleton() != clip.get_skeleton():
    raise RuntimeError('Cannot chain clips using different skeletons')


def window(start, stop):
    result = ue.WarriorComboWindow()
    result.set_editor_property('open', start)
    result.set_editor_property('close', stop)
    return result

second_key = ue.Name('Attack_02')
edge = ue.WarriorComboTransition()
edge.set_editor_property('input', ue.WarriorComboInput.BASIC)
edge.set_editor_property('target', second_key)
first.set_editor_property('combo_input_window', window(.49, .80))
first.set_editor_property('allowed_transitions', [*first.get_editor_property('allowed_transitions'), edge])
nodes[first_key] = first
cancel = ue.WarriorComboTransition()
cancel.set_editor_property('input', ue.WarriorComboInput.EVADE)
second = ue.WarriorComboNode()
# Preview values: the reversal crosses forward between the low draw and high recovery.
for prop, value in dict(animation=clip, damage_multiplier=1., stagger_power=22., attack_speed=1.,
        hit_window=window(.31,.50), cancel_window=window(.50,1.), recovery_duration=.50,
        allowed_transitions=[cancel], required_weapon_pose='Ready', exit_weapon_pose='Ready',
        movement_policy=ue.WarriorComboMovement.LIMITED).items():
    second.set_editor_property(prop,value)
nodes[second_key] = second
graph.set_editor_property('nodes',nodes)
if not ue.EditorAssetLibrary.save_loaded_asset(graph, only_if_is_dirty=False):
    raise RuntimeError('Cannot save preview graph')
ue.log('WARRIOR_PREVIEW_TWO_NODES_SAVED ' + graph.get_path_name())
