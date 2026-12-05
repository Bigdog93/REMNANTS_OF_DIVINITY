"""Separate the existing Vigil armour at anatomical pivots and forge the gameplay blade."""
from math import cos, sin, tau
from pathlib import Path
import bpy
from mathutils import Vector

art = Path(__file__).resolve().parents[2] / "ArtSource"
out = art / "CombatRig"
out.mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)

def export(name, parts, pivot):
    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    if len(parts)>1:
        bpy.ops.object.join()
    piece = bpy.context.object
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for vertex in piece.data.vertices:
        vertex.co -= Vector(pivot)
    piece.name = name
    bpy.ops.export_scene.fbx(filepath=str(out / (name + ".fbx")), use_selection=True,
                             object_types={"MESH"}, bake_anim=False, axis_forward="-Y", axis_up="Z")
    bpy.data.objects.remove(piece, do_unlink=True)

def split(source, joints):
    bpy.ops.import_scene.fbx(filepath=str(art / "Vigil" / (source + ".fbx")))
    obj = next(obj for obj in bpy.context.scene.objects if obj.type == "MESH")
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    pieces = [[] for _ in joints]
    for obj in list(bpy.context.scene.objects):
        coords = [obj.matrix_world @ v.co for v in obj.data.vertices]
        height = (max(p.z for p in coords) + min(p.z for p in coords)) * .5
        index = next(i for i, (_, floor, _) in enumerate(joints) if height > floor)
        pieces[index].append(obj)
    for (name, _, pivot), group in zip(joints, pieces):
        export(name, group, pivot)

split("SM_VigilArm", [("SM_Pauldron", -.235, (0,0,0)), ("SM_Bracer", -.445, (.045,0,-.26)),
                      ("SM_Gauntlet", -2, (.16,0,-.455))])
split("SM_VigilLeg", [("SM_Cuisse", -.421, (0,0,0)), ("SM_Greave", -.79, (.05,0,-.445)),
                      ("SM_Sabaton", -2, (-.014,0,-.80))])

# A diamond section catches the light on two edges. Grip is centred on the wrist, tip along +X.
steel = bpy.data.materials["Vigil_EtchedSilver"]
bronze = bpy.data.materials["Vigil_TarnishedBrass"]
dark = bpy.data.materials["Vigil_Mail"]

def rings(name, sections, material):
    verts = [p for section in sections for p in section]
    count = len(sections[0])
    faces = [tuple(reversed(range(count)))]
    for i in range(len(sections)-1):
        for j in range(count):
            a, b = i*count+j, i*count+(j+1)%count
            faces.append((a,b,b+count,a+count))
    faces.append(tuple(range(len(verts)-count,len(verts))))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.materials.append(material)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj

def blade(x, width, ridge):
    return [(x,-width,0),(x,0,-ridge),(x,width,0),(x,0,ridge)]

def grip(x, radius):
    return [(x, radius*cos(i*tau/10), radius*sin(i*tau/10)) for i in range(10)]

parts = [rings("Leaf blade",[blade(.102,.038,.009),blade(.20,.053,.012),blade(.30,.039,.011),
    blade(.78,.030,.008),blade(.99,.0008,.0008)],steel),
    rings("Leather", [grip(-.17,.022),grip(-.13,.029),grip(.06,.024),grip(.10,.032)],dark),
    rings("Pommel",[grip(-.222,.009),grip(-.199,.041),grip(-.17,.02)],bronze)]
for i in range(7):
    x=-.143+i*.030
    parts.append(rings("Binding",[grip(x,.029),grip(x+.006,.029)],bronze))
sections = []
for y,x,z,r in [(-.17,.144,.012,.006),(-.113,.082,0,.015),(0,.080,0,.024),(.113,.082,0,.015),(.17,.144,.012,.006)]:
    sections.append([(x-r,y,z),(x,y,z+r),(x+r,y,z),(x,y,z-r)])
parts.append(rings("Swept guard",sections,bronze))
export("SM_VigilLongsword",parts,(0,0,0))

# Broad two-handed blade. Its tip and reinforced spine share the same section stations.
great = [rings("Oath blade", [blade(.13,.068,.025),blade(.25,.126,.031),
    blade(.36,.103,.026),blade(.86,.111,.019),blade(1.055,.136,.015),
    blade(1.17,.091,.012),blade(1.32,.002,.002)],steel),
    rings("Long grip",[grip(-.32,.028),grip(-.27,.037),grip(.09,.030),grip(.14,.046)],dark),
    rings("Counterweight",[grip(-.394,.011),grip(-.363,.056),grip(-.317,.04)],bronze)]
for i in range(10):
    x = -.27+.037*i
    great.append(rings("Leather binding",[grip(x,.035),grip(x+.007,.035)],bronze))
guard = []
for y,x,r in [(-.192,.20,.006),(-.127,.11,.027),(0,.11,.039),(.127,.11,.027),(.192,.20,.006)]:
    guard.append([(x-r,y,0),(x,y,r),(x+r,y,0),(x,y,-r)])
great.append(rings("Crown guard",guard,bronze))
for sign in (-1,1):
    sections = []
    for x,w,h in [(.18,.019,.029),(.30,.016,.031),(.71,.003,.024)]:
        sections.append([(x,-w,sign*h),(x,0,sign*(h+.006)),(x,w,sign*h),(x,0,sign*(h-.006))])
    great.append(rings("Brass spine",sections,bronze))
export("SM_OathGreatsword",great,(0,0,0))

# Detach the visor and mantle at the neck. The original torso plates keep their UVs.
def separate_harness(enemy):
    source = "SM_WardenHarness" if enemy else "SM_PilgrimHarness"
    prefix = "Keeper" if enemy else "Pilgrim"
    bpy.ops.import_scene.fbx(filepath=str(art/"Vigil"/(source+".fbx")))
    obj = next(o for o in bpy.context.scene.objects if o.type == "MESH")
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.separate(type="LOOSE")
    bpy.ops.object.mode_set(mode="OBJECT")
    head, mantle, torso = [], [], []
    for piece in list(bpy.context.scene.objects):
        verts = [piece.matrix_world @ v.co for v in piece.data.vertices]
        lo = min(p.z for p in verts)
        xmax = max(p.x for p in verts)
        cloth = any(piece.data.materials[poly.material_index].name.startswith(("Vigil_Midnight","Vigil_Oxblood"))
                   for poly in piece.data.polygons)
        if lo>1.50:
            head.append(piece)
        elif cloth or (xmax<-.06 and lo<1.0):
            mantle.append(piece)
        else:
            torso.append(piece)

    # Bevelled visor with an unbroken recessed eye slit, a pointed nasal and swept cheeks.
    def visor_band(name, profile, material):
        stations = [(-.137,.076,.014),(-.106,.147,.009),(0,.195,0),(.106,.147,.009),(.137,.076,.014)]
        return rings(name,[[(x+dx,y,z+lift) for dx,z in profile] for y,x,lift in stations],material)
    head.append(visor_band("Dark slit",[(0,1.677),(.004,1.651),(-.016,1.648),(-.016,1.679)],dark))
    head.append(visor_band("Overhanging brow",[(.003,1.676),(.011,1.688),(-.026,1.72),(-.022,1.681)],bronze))
    head.append(visor_band("Bevor",[(.008,1.648),(.015,1.620),(-.032,1.566),(-.029,1.644)],steel))
    export("SM_"+prefix+"Helm",head,(0,0,1.53))
    export("SM_"+prefix+"Mantle",mantle,(-.126,0,1.455))
    if enemy:
        for piece in torso:
            bpy.data.objects.remove(piece,do_unlink=True)
    else:
        export("SM_VigilCuirass",torso,(0,0,0))

separate_harness(False)
separate_harness(True)
