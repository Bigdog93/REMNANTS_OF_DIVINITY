"""Run in Blender background mode. Exports the replaceable First Sanctum kit in metres."""
from math import pi, radians
from pathlib import Path

import bpy
from mathutils import Vector

OUT = Path(__file__).resolve().parents[2] / "ArtSource" / "Prototype"
OUT.mkdir(parents=True, exist_ok=True)


def material(name, rgb, metal, rough):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*rgb, 1)
    shader.inputs["Metallic"].default_value = metal
    shader.inputs["Roughness"].default_value = rough
    return mat


bpy.ops.wm.read_factory_settings(use_empty=True)
iron = material("Sanctum_Iron", (.085, .12, .16), .70, .40)
steel = material("Sanctum_Silver", (.45, .53, .58), .76, .31)
gold = material("Sanctum_Brass", (.68, .38, .11), .64, .37)
cloth = material("Sanctum_Indigo", (.073, .13, .24), .05, .79)
rust = material("Sanctum_Ember", (.59, .10, .045), .36, .58)
stone = material("Sanctum_Basalt", (.18, .21, .25), .06, .81)


def shape(kind, point, size, mat, tilt=0):
    if kind == "orb":
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, location=point)
    elif kind == "tip":
        bpy.ops.mesh.primitive_cone_add(vertices=5, radius1=1, depth=2, location=point)
    elif kind == "block":
        bpy.ops.mesh.primitive_cube_add(size=2, location=point)
    else:
        bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=1, depth=2, location=point)
    ob = bpy.context.object
    ob.scale = size
    ob.rotation_euler.y = radians(tilt)
    ob.data.materials.append(mat)
    return ob


def bar(a, b, width, mat):
    delta = Vector(b) - Vector(a)
    ob = shape("block", (Vector(a) + Vector(b)) * .5, (width, width, delta.length / 2), mat)
    ob.rotation_euler = delta.to_track_quat('Z', 'Y').to_euler()


def export(name):
    bpy.ops.object.select_all(action="SELECT")
    bpy.context.view_layer.objects.active = bpy.context.selected_objects[0]
    bpy.ops.object.join()
    ob = bpy.context.object
    ob.name = name
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    # Repack the joined primitives into a single non-overlapping UV channel.
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(island_margin=.015)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.export_scene.fbx(filepath=str(OUT / (name + ".fbx")), use_selection=True,
                            object_types={"MESH"}, add_leaf_bones=False, bake_anim=False,
                            axis_forward="-Y", axis_up="Z")
    print("EXPORTED", name, list(ob.dimensions))
    bpy.data.objects.remove(ob, do_unlink=True)


for warden in (False, True):
    accent = rust if warden else cloth
    for side in (-1, 1):
        y = .137 * side
        shape("orb", (.05, y, .13), (.18, .11, .13), iron)
        shape("post", (0, y, .45), (.095, .105, .29), steel)
        shape("orb", (.04, y, .66), (.13, .13, .13), gold if warden else iron)
        shape("post", (0, y, .82), (.13, .14, .20), accent)
        shape("orb", (0, side*.34, 1.40), (.20, .18, .15), steel)
        bar((0, side*.35, 1.34), (.09, side*.36, 1.00), .076, iron)
        shape("orb", (.09, side*.36, .99), (.09, .085, .10), steel)
        if warden:
            shape("tip", (-.02, side*.33, 1.57), (.10,.09,.16), gold, -16)
    shape("post", (0,0,.90), (.235,.30,.17), accent)
    shape("orb", (0,0,1.24), (.22,.32,.28), iron)
    shape("post", (0,0,1.06), (.22,.285,.045), gold)
    shape("tip", (.155,0,1.30), (.095,.20,.20), gold, 17)
    shape("orb", (0,0,1.64), (.15,.155,.19), steel)
    shape("block", (.137,0,1.665), (.022,.127,.024), rust if warden else iron)
    shape("tip", (-.07,0,1.79), (.10,.045,.12), rust if warden else cloth, -23)
    export("SM_AshWarden" if warden else "SM_Inheritor")

bar((-.10,0,-.08),(.10,0,.08),.028,iron)
bar((.10,-.14,.08),(.10,.14,.08),.025,gold)
bar((.10,0,.08),(.73,0,.60),.041,steel)
shape("tip", (.775,0,.64), (.055,.028,.11), steel, 50)
export("SM_VigilBlade")

# Pointed processional arch. The origin lies midway between the feet.
for sign in (-1, 1):
    y = 2.15 * sign
    shape("block",(0,y,.18),(.62,.56,.18),stone)
    shape("post",(0,y,2.20),(.42,.40,1.85),stone)
    shape("block",(0,y,4.04),(.49,.48,.15),gold)
    for x in (-.27,.27):
        bar((x,y,.38),(x,y,4.0),.095,stone)
    bar((0,y,4.1),(0,1.5*sign,5.15),.27,stone)
    bar((0,1.5*sign,5.15),(0,0,6.23),.24,stone)
    shape("tip",(0,y,4.68),(.33,.33,.70),stone)
shape("tip",(0,0,6.38),(.31,.26,.49),gold)
export("SM_VotiveArch")
