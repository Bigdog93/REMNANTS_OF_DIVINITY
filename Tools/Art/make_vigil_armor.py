"""Author the articulated sanctum armour kit and distant ruined belfries. Units are metres."""
from math import cos, sin, tau
from pathlib import Path
import bpy
from mathutils import Vector

out = Path(__file__).resolve().parents[2] / "ArtSource" / "Vigil"
out.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)

def finish(name, rgb, metal, rough):
    mat = bpy.data.materials.new("Vigil_" + name)
    mat.diffuse_color = (*rgb, 1)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*rgb, 1)
    bsdf.inputs["Metallic"].default_value = metal
    bsdf.inputs["Roughness"].default_value = rough
    return mat

gun = finish("Gunmetal", (.105,.14,.17), .75,.49)
edge = finish("EtchedSilver", (.42,.45,.43), .78,.35)
bronze = finish("TarnishedBrass", (.44,.25,.084), .72,.43)
mail = finish("Mail", (.045,.044,.046), .5,.58)
indigo = finish("Midnight", (.027,.065,.088), .03,.9)
ember = finish("Oxblood", (.21,.037,.024), .02,.89)
stone = finish("FarSlate", (.066,.080,.103), .02,.84)
roof = finish("Verdigris", (.058,.103,.105), .45,.62)

def geom(name, verts, faces, mat):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    mesh.materials.append(mat)
    return obj

def shell(name, rings, mat, count=12):
    verts = [(x+rx*cos(tau*i/count), y+ry*sin(tau*i/count), z)
             for z,x,y,rx,ry in rings for i in range(count)]
    faces = [tuple(reversed(range(count)))]
    for ring in range(len(rings)-1):
        for i in range(count):
            j = (i+1)%count
            a = ring*count
            faces.append((a+i,a+j,a+count+j,a+count+i))
    faces.append(tuple(range(len(verts)-count,len(verts))))
    return geom(name, verts, faces, mat)

def plate(name, z, x, y, rx, ry, height, mat):
    shell(name, [(z,x,y,rx*.76,ry*.8),(z+height*.16,x,y,rx,ry),
                 (z+height*.78,x,y,rx*.91,ry*.93),(z+height,x,y,rx*.55,ry*.66)],mat)

def seam(a,b,r,mat):
    delta=Vector(b)-Vector(a)
    bpy.ops.mesh.primitive_cylinder_add(vertices=6,radius=r,depth=delta.length,location=(Vector(a)+Vector(b))/2)
    obj=bpy.context.object
    obj.rotation_euler=delta.to_track_quat('Z','Y').to_euler()
    obj.data.materials.append(mat)

def export(name):
    bpy.ops.object.select_all(action="SELECT")
    bpy.context.view_layer.objects.active=bpy.context.selected_objects[0]
    bpy.ops.object.join()
    obj=bpy.context.object
    obj.name=name
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(island_margin=.012)
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.export_scene.fbx(filepath=str(out/(name+".fbx")),use_selection=True,
                             object_types={"MESH"},bake_anim=False,axis_forward="-Y",axis_up="Z")
    bpy.data.objects.remove(obj,do_unlink=True)

for enemy in (False,True):
    textile = ember if enemy else indigo
    plate("Gambeson",.81,0,0,.172,.216,.62,mail)
    for i in range(4):
        plate("Lame",.88+i*.072,0,0,.178+i*.007,.218+i*.008,.105,gun)
        plate("Hem",.892+i*.072,0,0,.184+i*.007,.225+i*.008,.018,bronze)
    shell("Cuirass",[(1.14,.01,0,.17,.215),(1.27,.022,0,.214,.276),(1.405,0,0,.185,.293),(1.52,-.012,0,.13,.178)],gun)
    for side in (-1,1):
        seam((.15,.235*side,1.38),(.22,0,1.24),.012,bronze)
        seam((-.14,.23*side,1.40),(-.198,0,1.22),.012,edge)
    plate("Gorget",1.46,0,0,.163,.198,.095,edge)
    shell("VisoredSallet",[(1.51,.024,0,.108,.105),(1.60,.021,0,.17,.126),
        (1.69,0,0,.177,.143),(1.765,-.01,0,.152,.131),(1.83,-.015,0,.09,.088),
        (1.86,-.015,0,.025,.025)],edge)
    for side in (-1,1):
        seam((.173,0,1.675),(.118,.111*side,1.693),.014,mail)
        seam((.17,0,1.697),(.108,.117*side,1.709),.009,bronze)
    # Narrow ridged crest, two back folds and the broken hem read from the gameplay camera.
    shell("Crest",[(1.76,-.034,0,.112,.024),(1.86,-.04,0,.107,.018),
          (1.91,-.074,0,.085,.008)],bronze,8)
    verts=[]
    for z,x,width in [(1.455,-.126,.187),(1.26,-.225,.235),(.94,-.222,.244),(.63,-.28,.26)]:
        for j in range(9):
            t=(j-4)/4
            verts.append((x+.065*t*t-.022*cos(j*2.6),t*width,z+.035*cos(j*2) if z<.7 else z))
    geom("SplitMantle",verts,[(i,i+1,i+10,i+9) for i in range(27) if i%9!=8],textile)
    for y in (-.042,.042):
        seam((-.239,y,1.23),(-.251,y,.94),.009,bronze)
    if enemy:
        for s in (-1,1):
            shell("CrownProng",[(1.70,-.038,.115*s,.059,.043),(1.82,-.079,.15*s,.034,.026),
                  (1.98,-.142,.164*s,.006,.006)],bronze,7)
    export("SM_WardenHarness" if enemy else "SM_PilgrimHarness")

# Local shoulder joint. Hand centre is 16 cm forward and 46 cm below it.
plate("Sleeve",-.32,.025,0,.086,.089,.32,mail)
plate("Vambrace",-.43,.091,0,.081,.077,.19,gun)
seam((.20,0,-.455),(.045,0,-.27),.065,gun)
plate("Gauntlet",-.503,.16,0,.079,.072,.103,edge)
for i in range(3):
    plate("Pauldron",-.138+.058*i,-.013,0,.126+.014*i,.125+.012*i,.085,gun if i!=2 else edge)
    plate("RolledRim",-.129+.058*i,-.013,0,.129+.014*i,.13+.012*i,.018,bronze)
export("SM_VigilArm")

shell("Cuisses",[(-.48,.04,0,.081,.084),(-.22,.025,0,.109,.106),(0,0,0,.104,.101)],mail)
plate("ThighPlate",-.395,.049,0,.11,.103,.32,gun)
plate("Poleyn",-.485,.076,0,.096,.103,.132,edge)
shell("Greave",[(-.80,-.014,0,.069,.07),(-.65,0,0,.083,.092),(-.465,.041,0,.088,.084)],gun)
seam((.064,0,-.764),(.127,0,-.489),.010,bronze)
shell("Sabatons",[(-.90,.059,0,.145,.087),(-.865,.071,0,.155,.091),(-.806,.041,0,.122,.078),(-.77,-.015,0,.065,.068)],edge)
export("SM_VigilLeg")

# Distant, non-colliding belfries grouped into one mesh in the level.
for x,y,base,h in [(38,-23,3.2,20),(44,-13,2.2,15),(47,-5,3.4,24),(53,7,2.5,17),
                    (40,16,3.1,21),(37,31,2,14),(5,46,3,16),(-25,39,3.5,21),
                    (-40,9,3,17),(-33,-24,2.9,22),(2,-37,2.4,16)]:
    shell("Tower",[(0,x,y,base,base),(.8*h,x,y,base*.83,base*.83),(.82*h,x,y,base,base)],stone,8)
    for dx,dy in [(-1,-1),(-1,1),(1,-1),(1,1)]:
        xx,yy=x+dx*base*.55,y+dy*base*.55
        shell("BellPier",[(.81*h,xx,yy,.34,.34),(.96*h,xx,yy,.29,.29)],stone,6)
    shell("Steeple",[(.95*h,x,y,base,base),(.99*h,x,y,base*1.04,base*1.04),
                     (1.20*h,x,y,.11,.11)],roof,8)
    seam((x,y,1.2*h),(x,y,1.23*h),.06,bronze)
export("SM_DrownedBelfries")
