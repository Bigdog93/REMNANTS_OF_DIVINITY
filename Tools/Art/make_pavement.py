"""Build one low-cost mesh for the visible stone courses. The level floor owns collision."""
from pathlib import Path
from random import Random
import bpy

bpy.ops.wm.read_factory_settings(use_empty=True)
rng = Random(37)
verts, faces, slots = [], [], []
palette = [(0.075,.082,.092), (.10,.116,.126), (.125,.132,.138), (.105,.097,.095), (.155,.149,.135)]
for row in range(26):
    y = -12.5 + row * 25 / 26
    start = -17.0
    while start < 16.99:
        width = min(rng.uniform(1.25, 2.7), 17-start)
        if 0 < 17-start-width < .45:
            width = 17-start
        x1, x2 = start + .009, start + width - .009
        y1, y2 = y + .009, y + 25/26 - .009
        z = rng.uniform(.008,.015)
        cut = rng.uniform(.026,.060)
        index = len(verts)
        for bevel, height in ((0, -.014), (.014, z)):
            a,b,c,d = x1+bevel,x2-bevel,y1+bevel,y2-bevel
            verts.extend((xv,yv,height) for xv,yv in [
                (a+cut,c),(b-cut,c),(b,c+cut),(b,d-cut),(b-cut,d),(a+cut,d),(a,d-cut),(a,c+cut)])
        slots_for_stone = rng.randrange(len(palette))
        for k in range(8):
            j = (k+1)%8
            faces.append((index+k,index+j,index+8+j,index+8+k))
            slots.append(slots_for_stone)
        faces.append(tuple(range(index+8,index+16)))
        slots.append(slots_for_stone)
        start += width

mesh = bpy.data.meshes.new("CloisterPavement")
mesh.from_pydata(verts, [], faces)
mesh.update()
obj = bpy.data.objects.new("SM_CloisterPavement", mesh)
bpy.context.collection.objects.link(obj)
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
for idx, rgb in enumerate(palette):
    mat = bpy.data.materials.new(f"Sanctum_Slate_{idx}")
    mat.diffuse_color = (*rgb, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*rgb,1)
    shader.inputs["Roughness"].default_value = .88
    mesh.materials.append(mat)
for polygon, slot in zip(mesh.polygons, slots):
    polygon.material_index = slot
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.smart_project(island_margin=.002)
bpy.ops.object.mode_set(mode="OBJECT")
dest = Path(__file__).resolve().parents[2] / "ArtSource" / "Prototype" / "SM_CloisterPavement.fbx"
dest.parent.mkdir(parents=True, exist_ok=True)
bpy.ops.export_scene.fbx(filepath=str(dest), use_selection=True, object_types={"MESH"},
                        bake_anim=False, axis_forward="-Y", axis_up="Z")
