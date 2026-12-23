"""Blender background proof renderer. Run via Threejs/tools/blender.mjs."""
import sys
import math
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

HERE=Path(__file__).resolve().parent
OUT=HERE/"out"
QA=HERE/"checks"
DECODED=HERE.parent/"Actors"/"Decoded"
args=sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else []
roles=["martim","toxotes","kandelaptes","varangian","spatharios","melodos","alchemist"]
original={"martim":"spear","toxotes":"bow","kandelaptes":"staff"}

def scene(transparent=True,res=512,samples=10):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    sc.render.engine="CYCLES"
    sc.cycles.device="CPU"
    sc.cycles.samples=samples
    sc.cycles.use_denoising=True
    sc.cycles.max_bounces=3
    sc.cycles.diffuse_bounces=1
    sc.cycles.glossy_bounces=2
    sc.render.resolution_x=res
    sc.render.resolution_y=res
    sc.render.resolution_percentage=100
    sc.render.image_settings.file_format="PNG"
    sc.render.image_settings.color_mode="RGBA"
    sc.render.film_transparent=transparent
    sc.view_settings.view_transform="AgX"
    sc.view_settings.look="AgX - Medium High Contrast"
    sc.view_settings.exposure=.3
    world=bpy.data.worlds.new("Bounce")
    world.use_nodes=True
    sc.world=world
    world.node_tree.nodes.get("Background").inputs[0].default_value=(.24,.25,.30,1)
    cam=bpy.data.cameras.new("Plate")
    cam.type="ORTHO"
    cam.clip_start=.01
    ob=bpy.data.objects.new("Plate",cam)
    sc.collection.objects.link(ob)
    ob.location=(0,-4,0)
    ob.rotation_euler=(math.pi/2,0,0)
    sc.camera=ob
    return sc

def aim(obj, target):
    obj.rotation_euler=(Vector(target)-obj.location).to_track_quat("-Z","Y").to_euler()

def light(name,pos,watts,col,w,h,goal=(0,0,0)):
    data=bpy.data.lights.new(name,"AREA")
    data.shape="RECTANGLE"
    data.energy=watts
    data.color=col
    data.size=w
    data.size_y=h
    ob=bpy.data.objects.new(name,data)
    bpy.context.scene.collection.objects.link(ob)
    ob.location=pos
    aim(ob,goal)

def light_gallery():
    light("Window",(-1.85,-2.1,2.9),270,(1.,.89,.75),2.6,3.2)
    light("Reflection",(2.4,-1.9,-.25),125,(.6,.78,1.),.65,3.0)
    light("Warm shoulder",(1.3,1.1,1.8),380,(1.,.72,.43),.38,2.3)
    light("Cove",(-2.1,.7,-1.7),180,(.81,.8,1.),1.4,1.2)

def load(path):
    prior=set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(path),import_shading="NORMALS")
    objs=[ob for ob in bpy.data.objects if ob not in prior]
    if not any(ob.type=="MESH" for ob in objs):
        raise RuntimeError(f"No meshes in {path}")
    return objs

def orient(objects,m):
    for ob in objects:
        if ob.parent is None:
            ob.matrix_world=m @ ob.matrix_world
    bpy.context.view_layer.update()

def bounds(objects):
    p=[ob.matrix_world @ v.co for ob in objects if ob.type=="MESH" for v in ob.data.vertices]
    return (Vector([min(v[j] for v in p) for j in range(3)]),
            Vector([max(v[j] for v in p) for j in range(3)]))

def icon(kind,key="primary"):
    sc=scene()
    path=DECODED/kind/(original[kind]+".glb") if kind in original and key=="primary" else OUT/kind/(key+".glb")
    objects=load(path)
    yaw=dict(martim=95,toxotes=10,kandelaptes=13,varangian=18,spatharios=14,melodos=20,alchemist=31).get(kind,15)
    if key=="secondary" and kind=="spatharios": yaw=64
    # glTF Y-up maps into Blender +Z. Looking down +Y, with Z up.
    up=Vector((1.,0.,1.)).normalized()
    face=Vector((-1.,0.,1.)).normalized()*math.cos(math.radians(yaw))+Vector((0.,-1.,0.))*math.sin(math.radians(yaw))
    side=up.cross(face)
    M=Matrix((side,-face,up)).transposed().to_4x4()
    orient(objects,M)
    lb,ub=bounds(objects)
    center=(lb+ub)*.5
    width=max(ub.x-lb.x,ub.z-lb.z)
    sc.camera.data.ortho_scale=1.12*width
    orient(objects,Matrix.Translation(-center))
    light_gallery()
    outfile=OUT/kind/("icon.png" if key=="primary" else key+"-icon.png")
    sc.render.filepath=str(outfile)
    bpy.ops.render.render(write_still=True)
    print("ICON",outfile,width,flush=True)

def inspect(path):
    sc=scene(False,res=920,samples=6)
    objects=load(path)
    lb,ub=bounds(objects)
    center=(lb+ub)*.5
    width=max(ub.x-lb.x,ub.z-lb.z)
    sc.camera.data.ortho_scale=1.07*width
    sc.camera.location=(center.x,-4.5,center.z)
    light_gallery()
    sc.render.filepath=str(path.with_suffix(".png"))
    bpy.ops.render.render(write_still=True)

def roster(path):
    # Orthographic, uniform-scale review. Keep idle and equipped versions on
    # the same neutral cove so a change in value is visible across the line.
    sc=scene(False,res=1024,samples=8)
    objects=load(path)
    pts=[ob.matrix_world @ Vector(pt) for ob in objects if ob.type=='MESH' for pt in ob.bound_box]
    x0=min(p.x for p in pts)
    x1=max(p.x for p in pts)
    height=max(p.z for p in pts)+.27
    width=x1-x0+.52
    center=(x0+x1)*.5
    sc.render.resolution_x=int(round(1024*width/height/2))*2
    sc.camera.data.ortho_scale=width
    sc.camera.location=(center,-9.,height*.5+.53)
    aim(sc.camera,(center,0,height*.5-.118))
    # The backdrop is a physical swept cyclorama. Angle the key to bring
    # out the cloth folds and let a narrow bronze rim define dark hair.
    profile=[(-7.,-.005),(.9,-.005)]
    for i in range(1,14):
        a=.5*math.pi*i/13
        profile.append((.9+1.4*math.sin(a),1.395-1.4*math.cos(a)))
    profile.append((2.3,7.))
    mesh=bpy.data.meshes.new('Cyclorama')
    points=[(x,y,z) for y,z in profile for x in [x0-6,x1+6]]
    faces=[(i,i+1,i+3,i+2) for i in range(0,len(points)-2,2)]
    mesh.from_pydata(points,[],faces)
    mesh.update()
    for poly in mesh.polygons:poly.use_smooth=True
    obj=bpy.data.objects.new('Cyclorama',mesh)
    sc.collection.objects.link(obj)
    m=bpy.data.materials.new('Slate')
    m.use_nodes=True
    base=m.node_tree.nodes.get('Principled BSDF')
    base.inputs['Base Color'].default_value=(.024,.031,.047,1.)
    base.inputs['Roughness'].default_value=.89
    base.inputs['Specular IOR Level'].default_value=.11
    mesh.materials.append(m)
    sc.world.node_tree.nodes.get('Background').inputs[0].default_value=(.14,.155,.190,1.)
    sc.view_settings.exposure=-.1
    for i in range(3):
        x=x0+width*(i+.5)/3.
        light('Warm key',(x-1.24,-2.35,3.35),213,(1.,.85,.69),2.35,2.8,(x,0.,1.))
        light('Cool fill',(x+1.38,-2.45,1.6),74,(.65,.82,1.),1.15,2.,(x,0.,1.))
        light('Rim',(x+.5,1.1,2.86),243,(1.,.75,.45),2.67,.48,(x,0.,1.29))
    sc.render.filepath=str(path.with_suffix('.png'))
    bpy.ops.render.render(write_still=True)

if __name__=="__main__":
    if args and args[0] in ("inspect","roster"):
        for file in args[1:]:
            (roster if args[0]=='roster' else inspect)(QA/file)
    else:
        for id in args or roles:
            fields=id.split(":")
            icon(*fields)
