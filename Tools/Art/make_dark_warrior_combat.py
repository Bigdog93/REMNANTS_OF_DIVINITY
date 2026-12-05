"""Bake target-bind combat clips and a separate mesh from the checked-in v2 GLB."""
from math import acos, cos, pi, sin, sqrt
from pathlib import Path
import os
import bpy
from mathutils import Matrix, Quaternion, Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "ArtSource/Meshy/DarkFantasyWarrior"
OUTPUT = SOURCE / "Combat"
OUTPUT.mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(SOURCE / "SK_DarkFantasyWarrior-Rigged-v2.glb"))
scene = bpy.context.scene
rig = next(obj for obj in scene.objects if obj.type == "ARMATURE")
mesh = next(obj for obj in rig.children if obj.type == "MESH")
rig.name = "CombatWarrior"
mesh.name = "SK_DarkFantasyWarriorCombat"
for obj in list(scene.objects):
    if obj not in (mesh,rig):
        bpy.data.objects.remove(obj, do_unlink=True)

def active(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj

active(rig)
bpy.ops.object.mode_set(mode="EDIT")
bones = rig.data.edit_bones
if "Armature" in bones:
    bones["Armature"].name = "Root"
wrist = bones["RightHand"].head.copy()
# Marker positions establish grip position and axes after FBX coordinate conversion.
grip = wrist + Vector((-.045,-.007,-.049))
left_offset = Vector((.051,-.011,-.053))
for name, point in (
    ("GripOrigin",grip), ("GripForward",grip+Vector((0,-.10,0))), ("GripTop",grip+Vector((0,0,.10))),
):
    marker = bones.new(name)
    marker.head = point
    marker.tail = point + Vector((0,0,.05))
    marker.parent = bones["RightHand"]

left_socket = bones.new("SupportGrip_L")
left_socket.head = bones["LeftHand"].head+left_offset
left_socket.tail = left_socket.head+Vector((0,0,.05))
left_socket.parent = bones["LeftHand"]

for name, location, parent in (
    ("HairBack",(0,.075,1.66),"Head"),
    ("HairTip",(0,.205,1.36),"HairBack"),
):
    bone = bones.new(name)
    bone.head = location
    bone.tail = Vector(location)+Vector((0,.04,-.23))
    bone.parent = bones[parent]
bpy.ops.object.mode_set(mode="OBJECT")

def smooth(value, lo, hi):
    t = max(0, min(1, (value-lo)/(hi-lo)))
    return t*t*(3-2*t)

def transfer_weights():
    # Use the base colour to distinguish silver strands from adjacent black armour.
    texture = next(node.image for node in mesh.data.materials[0].node_tree.nodes
                   if node.type == "TEX_IMAGE" and node.image.colorspace_settings.name == "sRGB")
    pixels = list(texture.pixels)
    width, height = texture.size
    uv = mesh.data.uv_layers.active.data
    colour = {}
    for loop in mesh.data.loops:
        u,v = uv[loop.index].uv
        offset = 4*(int(v*height)%height*width + int(u*width)%width)
        colour[loop.vertex_index] = pixels[offset:offset+3]
    groups = {group.name:group for group in mesh.vertex_groups}
    for name in ("HairBack","HairTip"):
        groups[name] = mesh.vertex_groups.new(name=name)
    changed = 0
    cloth_vertices = 0
    for vert in mesh.data.vertices:
        x,y,z = vert.co
        weights = {mesh.vertex_groups[w.group].name:w.weight for w in vert.groups}
        rgb = colour[vert.index]
        silver = smooth(sum(rgb)/3,.16,.37)*(1-smooth(max(rgb)-min(rgb),.085,.22))
        main_hair = smooth(y,.025,.105)*smooth(z,.98,1.19)*(1-smooth(z,1.54,1.72))
        loose_hair = silver*smooth(y,-.105,.02)*smooth(z,.96,1.12)*(1-smooth(z,1.49,1.70))
        hair = max(main_hair,loose_hair)
        if hair>.025:
            changed += 1
            tip = 1-smooth(z,1.24,1.58)
            weights = {name:w*(1-hair) for name,w in weights.items()}
            weights["HairBack"] = hair*(1-tip)
            weights["HairTip"] = hair*tip
        else:
            cape = max(sum(w for name,w in weights.items() if name.startswith("Cape")),
                smooth(y,-.025,.12)*smooth(abs(x),.13,.25)*(1-smooth(z,.93,1.10)))
            if cape>.14 and z<1.15:
                cloth_vertices += 1
                side = "R" if x<0 else "L"
                root = "CapeRoot_"+side
                tip_bone = "CapeTip_"+side
                tip = 1-smooth(z,.56,1.04)
                for name in list(weights):
                    if name.startswith(("Cape","LeftUpLeg","RightUpLeg","LeftLeg","RightLeg")):
                        weights[name] *= 1-cape
                weights[root] = weights.get(root,0)+cape*(1-tip)
                weights[tip_bone] = weights.get(tip_bone,0)+cape*tip
        if hair<=.025 and not (z<1.15 and cape>.14):
            continue
        strongest = sorted(weights.items(),key=lambda item:item[1],reverse=True)[:6]
        total = sum(w for _,w in strongest)
        for assignment in list(vert.groups):
            mesh.vertex_groups[assignment.group].remove([vert.index])
        for name,w in strongest:
            if w>0:
                groups[name].add([vert.index],w/total,"REPLACE")
    print("COMBAT_WEIGHTS",changed,cloth_vertices)

transfer_weights()
scene.render.fps = 30
identity = Quaternion()
ref = {b.name:b.matrix_local.copy() for b in rig.data.bones}

def transform_bone(name, rotation=identity, head=None):
    bone = rig.pose.bones[name]
    neutral = (bone.parent.matrix @ ref[bone.parent.name].inverted() @ ref[name]) if bone.parent else ref[name]
    matrix = (rotation.to_matrix() @ neutral.to_3x3()).to_4x4()
    matrix.translation = head if head is not None else neutral.translation
    bone.matrix = matrix
    bpy.context.view_layer.update()

def bend_chain(upper, lower, extremity, goal, pole, end_orientation):
    first = rig.pose.bones[upper]
    start = first.head.copy()
    a = (ref[lower].translation-ref[upper].translation).length
    b = (ref[extremity].translation-ref[lower].translation).length
    direction = (goal-start).normalized()
    distance = min(a+b-.002,max(abs(a-b)+.002,(goal-start).length))
    along = (a*a-b*b+distance*distance)/(2*distance)
    perp = (pole-direction*direction.dot(pole)).normalized()
    hinge = start + direction*along + perp*sqrt(max(0,a*a-along*along))
    end = start + direction*distance

    def aim(joint, child, position):
        current = rig.pose.bones[joint]
        before = (rig.pose.bones[child].head-current.head).normalized()
        delta = before.rotation_difference((position-current.head).normalized())
        transform_bone(joint,delta)
    aim(upper,lower,hinge)
    aim(lower,extremity,end)
    matrix = (end_orientation.to_matrix() @ ref[extremity].to_3x3()).to_4x4()
    matrix.translation = rig.pose.bones[extremity].head
    rig.pose.bones[extremity].matrix = matrix
    bpy.context.view_layer.update()

def rot(axis, degrees):
    return Quaternion(axis,degrees*pi/180)

# Pose coordinates are (lateral, forward, height). The imported model faces Blender -Y.
# The sword pitches in a continuous arc from shoulder carry to the contact pose.
READY = (.158,.297,1.39,108, -18, 11, -.06, -.035, 0)
DRAW = (.164,.10,1.60,157, -20, 38, -.13, -.07, 0)
HIGH = (.143,.115,1.73,126, -13, 31, -.11, -.065, 0)
CONTACT = (.111,.458,1.419,2, 3, -12, -.095, .075, 0)
LOW = (.115,.396,1.24,-26, -12, -24, -.15, .105, 0)
SWEEP_DRAW = (.289,.218,1.522,48, 80, 39, -.09, -.055, 0)
SWEEP_HIT = (.098,.458,1.38,4, 2, -11, -.085, .045, 0)
SWEEP_END = (-.116,.325,1.30,-9,-71,-38,-.105,.065,0)
GUARD = (.16,.40,1.37,49,-42,-7,-.13,.012,0)
REVERSE_DRAW = (-.15,.26,1.20,-28,-80,-34,-.14,-.01,0)
REVERSE_END = (.27,.27,1.57,50,72,32,-.09,.06,0)

def at(keys,t):
    for (a,p),(b,q) in zip(keys,keys[1:]):
        if t<=b:
            alpha = smooth(t,a,b)
            return tuple(x+(y-x)*alpha for x,y in zip(p,q))
    return keys[-1][1]

def apply(pose, phase, locomotion=0, roll_angle=0, side_fall=0):
    for bone in rig.pose.bones:
        bone.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    lateral, forward, height, pitch, yaw, twist, drop, load, hair = pose
    wave = sin(phase*2*pi)
    if locomotion:
        load += .018*cos(phase*4*pi)
        drop += .018*cos(phase*4*pi)
    transform_bone("Hips",rot((0,0,1), twist*.33),ref["Hips"].translation+Vector((.016*wave*locomotion,-load,drop)))
    transform_bone("Spine01",rot((0,0,1),twist*.67) @ rot((1,0,0),-load*90))
    transform_bone("Head",rot((0,0,1),-twist*.62))
    sword_rotation = rot((0,0,1),-yaw) @ rot((1,0,0),-pitch)
    right_grip = Vector((-lateral,-forward,height)) + Vector((0,.02*wave,-.014*wave))*locomotion
    right_from_wrist = sword_rotation @ (grip-wrist)
    left_from_wrist = sword_rotation @ left_offset
    grip_gap = sword_rotation @ Vector((0,.175,0))
    # Find a common sword position both hands can reach without moving their bind pivots.
    reach_right = (ref["RightForeArm"].translation-ref["RightArm"].translation).length + (ref["RightHand"].translation-ref["RightForeArm"].translation).length
    reach_left = (ref["LeftForeArm"].translation-ref["LeftArm"].translation).length + (ref["LeftHand"].translation-ref["LeftForeArm"].translation).length
    limits = ((rig.pose.bones["RightArm"].head+right_from_wrist,reach_right-.015),
              (rig.pose.bones["LeftArm"].head+left_from_wrist-grip_gap,reach_left-.015))
    for _ in range(8):
        for center,radius in limits:
            delta = right_grip-center
            if delta.length>radius:
                right_grip = center+delta.normalized()*radius
    bend_chain("RightArm","RightForeArm","RightHand",right_grip-right_from_wrist,
               Vector((-1,.2,-.65)),sword_rotation)
    bend_chain("LeftArm","LeftForeArm","LeftHand",right_grip+grip_gap-left_from_wrist,
               Vector((1,.05,-.70)),sword_rotation)

    for sign,side in ((1,"Left"),(-1,"Right")):
        angle = (phase + (.5 if sign<0 else 0))%1
        stride = .58*locomotion
        if angle < .61:
            step = stride*(.5-angle/.61)
            lift = 0
        else:
            t = (angle-.61)/.39
            step = stride*(-.5+smooth(t,0,1))
            lift = .15*sin(pi*t)*locomotion
        foot = ref[side+"Foot"].translation + Vector((sign*.041,-.13*sign-step,lift))
        bend_chain(side+"UpLeg",side+"Leg",side+"Foot",foot,Vector((sign*.08,-1,.03)),rot((0,0,1),sign*-11))
        # Two channels per side follow the pelvis with a different phase from the boots.
        offset = wave*sign*5*locomotion
        swing = 9+locomotion*10+offset+abs(twist)*.17+abs(sin(roll_angle*pi/180))*17
        transform_bone("CapeRoot_"+("L" if sign>0 else "R"),rot((1,0,0),swing) @ rot((0,1,0),-sign*7))
        transform_bone("CapeTip_"+("L" if sign>0 else "R"),rot((1,0,0),6+offset-twist*.14))
    transform_bone("HairBack",rot((1,0,0),2+locomotion*6+hair*7) @ rot((0,0,1),-twist*.22))
    transform_bone("HairTip",rot((1,0,0),4*locomotion+hair*5) @ rot((0,0,1),-twist*.15))
    if roll_angle or side_fall:
        # Rotate the tucked pose around the pelvis. The gameplay capsule stays upright.
        pivot = rig.pose.bones["Hips"].head.copy()
        hips = rig.pose.bones["Hips"]
        rotation = rot((1,0,0),roll_angle) @ rot((0,1,0),side_fall)
        matrix = rotation.to_matrix().to_4x4() @ hips.matrix
        matrix.translation = pivot
        hips.matrix = matrix

def export(name, animated=False):
    active(rig)
    if not animated:
        mesh.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(OUTPUT / (name+".fbx")),use_selection=True,
        object_types={"ARMATURE","MESH"},axis_forward="-Y",axis_up="Z",
        add_leaf_bones=False,bake_anim=animated,bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False,bake_anim_simplify_factor=0, use_mesh_modifiers=True,
        path_mode="AUTO")

def bake(name, frames, keys, speed=0, kind=""):
    active(rig)
    action = bpy.data.actions.new(name)
    rig.animation_data_create().action = action
    scene.frame_start = 1
    scene.frame_end = frames+1
    for i in range(frames+1):
        scene.frame_set(i+1)
        t = i/frames
        roll = 360*smooth(t,.05,.92) if kind=="Roll" else 0
        fall = 91*smooth(t,.18,.84) if kind=="Fall" else 0
        apply(at(keys,t),t,speed,roll,fall)
        for bone in rig.pose.bones:
            bone.rotation_mode = "QUATERNION"
            if bone.name!="Hips":
                bone.location = (0,0,0)
            bone.keyframe_insert("rotation_quaternion",frame=i+1)
            bone.keyframe_insert("location",frame=i+1)
    export(name,True)
    rig.animation_data_clear()

export("SK_DarkFantasyWarriorCombat")
bake("A_WarriorReady",30,[(0,READY),(.5,tuple(v+(.009 if i==2 else 0) for i,v in enumerate(READY))),(1,READY)])
bake("A_WarriorWalk",24,[(0,READY),(1,READY)],1)
bake("A_WarriorHeavy",30,[(0,DRAW),(.18,HIGH),(.4,CONTACT),(.61,LOW),(.74,LOW),(1,READY)])
if os.environ.get("REMNANTS_WARRIOR_STAGE") != "preview":
    bake("A_WarriorSweep",24,[(0,READY),(.19,SWEEP_DRAW),(.4,SWEEP_HIT),(.64,SWEEP_END),(1,READY)])
    bake("A_WarriorReversal",30,[(0,READY),(.24,REVERSE_DRAW),(.4,SWEEP_HIT),(.64,REVERSE_END),(1,READY)])
    bake("A_WarriorCharge",22,[(0,READY),(.4,tuple((a+b)*.5 for a,b in zip(READY,DRAW))),(1,DRAW)])
    bake("A_WarriorGuard",18,[(0,READY),(.35,GUARD),(1,GUARD)])
    hit = (.187,.36,1.45,72,-32,-18,-.10,-.155,1)
    bake("A_WarriorHit",13,[(0,READY),(.26,hit),(1,READY)])
    crouch = (.13,.29,1.02,108,-20,10,-.48,.09,1)
    bake("A_WarriorRoll",16,[(0,READY),(.22,crouch),(.68,crouch),(1,READY)],kind="Roll")
    dead = (.19,.31,.72,68,-28,-18,-.98,-.13,1)
    bake("A_WarriorFall",26,[(0,READY),(.29,hit),(.62,dead),(1,dead)],kind="Fall")

