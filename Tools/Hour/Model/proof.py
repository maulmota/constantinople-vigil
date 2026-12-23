"""Blender proof of the exported Horologist and actions. Run via the shared Blender queue."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Vector

ROOT=Path(__file__).resolve().parent
PROJECT=next(f for f in ROOT.parents if (f/'Tools/Monsters/studio.py').is_file())
DEPLOYED=ROOT==PROJECT/'Tools/Hour/Model'
OUT=(PROJECT/'Saved/Next/Hour/Model' if DEPLOYED else ROOT)/'Proof'
sys.dont_write_bytecode=True
sys.path.insert(0,str(ROOT))
from views import STUDIES
sys.path.pop(0)
ap=argparse.ArgumentParser()
ap.add_argument('shots',nargs='+')
ap.add_argument('--revision',default='current')
ap.add_argument('--size',default=840,type=int)
ap.add_argument('--draft',action='store_true')
ap.add_argument('--samples',type=int,default=9)
ap.add_argument('--threads',type=int,default=3,choices=range(1,5))
ap.add_argument('--lighting',choices=['day','nave','edge'],default='day')
opts=ap.parse_args(sys.argv[sys.argv.index('--')+1:])
def valid_name(name):
    if not name or not all(c.isalnum() or c in '_-' for c in name):raise ValueError(name)
    return name

folder=OUT/valid_name(opts.revision)
folder.mkdir(parents=True,exist_ok=True)
bank=OUT.parent/'Study' if opts.draft else (ROOT.parent if DEPLOYED else ROOT)/'Models'
source=bank/'horologist'/'model.glb'
signature=hashlib.sha256(source.read_bytes()).hexdigest()
manifest=json.loads(source.with_suffix('.json').read_text('utf-8'))
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.fps=60
bpy.ops.import_scene.gltf(filepath=str(source),merge_vertices=False,import_pack_images=True)
arm=next(o for o in scene.objects if o.type=='ARMATURE')
if arm.animation_data:
    arm.animation_data.action=None
    arm.animation_data.use_nla=False
scene.render.engine='CYCLES'
scene.cycles.device='CPU'
scene.cycles.use_denoising=True
scene.cycles.samples=opts.samples
scene.cycles.max_bounces=3
scene.cycles.diffuse_bounces=1
scene.cycles.glossy_bounces=2
scene.render.threads_mode='FIXED'
scene.render.threads=opts.threads
scene.render.dither_intensity=.16
scene.render.resolution_x=scene.render.resolution_y=opts.size
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
try:scene.view_settings.look='AgX - Medium High Contrast'
except TypeError:pass
scene.world=bpy.data.worlds.new('Ash')
scene.world.use_nodes=True
bg=scene.world.node_tree.nodes.get('Background')
bg.inputs['Color'].default_value=(.18,.214,.254,1)
bg.inputs['Strength'].default_value=.58 if opts.lighting=='day' else .16

def aim(obj,target):
    obj.rotation_euler=(Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()
def light(name,at,color,power,radius):
    l=bpy.data.lights.new(name,'AREA')
    l.shape='DISK';l.size=radius;l.energy=power;l.color=color
    obj=bpy.data.objects.new(name,l)
    scene.collection.objects.link(obj)
    obj.location=at
    aim(obj,(0,0,1.9))
if opts.lighting=='day':
    light('Door',(-4.3,-5.8,7.2),(1.,.865,.731),890.,4.4)
    light('Bounce',(4.7,-2.8,3.3),(.64,.76,1.),480.,5.1)
    light('Back edge',(1.7,3.2,5.5),(1.,.697,.372),1020.,3.1)
    light('Dome',(-1.9,1.4,9.9),(.91,.95,1.),735.,3.4)
elif opts.lighting=='nave':
    light('Window',(-3.,2.6,5.7),(.44,.68,1.),1380.,2.5)
    light('Dome',(4.7,-3.6,6.1),(1.,.877,.619),520.,2.6)
    light('Lamps',(-4.3,-1.8,1.5),(1.,.445,.188),170.,1.9)
else:
    light('Slope',(-4.3,2.8,7.2),(.6,.86,1.),1810.,3.2)
    light('Return',(4.7,.8,5.3),(1.,.72,.385),540.,2.9)
    light('Lamp',(0,-3.,1.2),(1.,.445,.188),200.,2.1)
bpy.ops.mesh.primitive_plane_add(size=700)
floor=bpy.context.object
mat=bpy.data.materials.new('Slate')
mat.use_nodes=True
shader=mat.node_tree.nodes.get('Principled BSDF')
shader.inputs['Base Color'].default_value=(.068,.079,.099,1)
shader.inputs['Roughness'].default_value=.56
floor.data.materials.append(mat)
bpy.ops.object.camera_add()
cam=bpy.context.object
scene.camera=cam
cam.data.type='ORTHO'
scene.render.image_settings.file_format='PNG'
# label:yaw:pitch:framing:clip:game tick. Locations are glTF metres.
from mathutils import Matrix
FRAMES={
  'body':((0,2.21,0),5.06),'sky':((0,3.15,0),2.86),
  'mask':((0,2.51,.5),.79),'sun':((.604,3.55,.227),.54),
  'crank':((-.724,1.99,.924),.767),'pawl':((.682,1.973,.912),.761),
  'hands':((0,1.936,.817),2.317),'enlarged':((0,1.04,3.347),.533),
  'chest':((0,1.91,.5),1.879),'dial':((0,1.697,.728),.996),
  'sweep':((-.963,2.175,.33),5.673),'return':((.963,2.175,.33),5.673),
  'sight':((0,2.206,1.127),5.698),'blade':((0,1.04,2.25),3.053),
  'legs':((0,.764,0),2.27),'stow':((.34,.717,-.944),1.553),
  'down':((0,1.948,.28),4.663),'fall':((0,1.614,-.81),5.055),
  'fight':((0,2.04,.94),7.27),'plan':((0,1.055,0),7.68)
}
shots=[]
for request in opts.shots:
    if request in STUDIES:
        shots.extend(':'.join(map(str,row)) for row in STUDIES[request])
    else:shots.append(request)
for shot in shots:
    values=shot.split(':')
    name,yaw,pitch,frame,action,t=values+['','0','4','body','none','0'][len(values):]
    # The complete form is used by the review recipes in README.md.
    yaw,pitch,t=float(yaw),float(pitch),float(t)
    arena=frame.startswith('arena')
    floor.hide_render=pitch<=0. and not arena
    valid_name(name)
    if arm.animation_data:arm.animation_data.action=None
    for bone in arm.pose.bones:bone.matrix_basis=Matrix.Identity(4)
    if action not in ('none','bind'):
        assert action in manifest['clips'],action
        act=bpy.data.actions.get(action) or next(a for a in bpy.data.actions if a.name.startswith(action+'_') and not any(a.name.startswith(other+'_') for other in manifest['clips'] if other.startswith(action+'_')))
        if not arm.animation_data:arm.animation_data_create()
        arm.animation_data.action=act
        if act.slots:arm.animation_data.action_slot=act.slots[0]
    total=t
    scene.frame_set(math.floor(total),subframe=total%1.)
    bpy.context.view_layer.update()
    a,b=math.radians(yaw),math.radians(pitch)
    scene.render.resolution_x=round(opts.size*16/9) if arena else opts.size
    camera_data={}
    cam.data.sensor_fit='HORIZONTAL'
    if arena:
        # VigilCamera.cpp. Settled lock, high boss in front, no sprint,
        # recoil, crowd, orbit, obstruction or local player mesh.
        d=float(frame[5:])
        u=np.clip((d-2.7)/(8.-2.7),0.,1.)
        h=1-u*u*(3-2*u)
        dist=5.2+.83*h
        fov=56.+3.5*h
        def around(side,up,z):
            return (side*math.cos(a)+z*math.sin(a),up,z*math.cos(a)-side*math.sin(a))
        eye=around(.5,1.64+dist*math.sin(.06),d+dist*math.cos(.06))
        focus=around(.45,2.12-6*math.sin(.06)+.18*h,d-6*math.cos(.06))
        cam.location=(eye[0],-eye[2],eye[1])
        span=28*math.tan(math.radians(fov/2))*scene.render.resolution_x/opts.size
        camera_data=dict(range_m=d,vertical_fov=fov,eye=eye,aspect=scene.render.resolution_x/opts.size)
    else:
        focus,span=FRAMES[frame]
        direction=Vector((math.sin(a)*math.cos(b),-math.cos(a)*math.cos(b),math.sin(b)))
        cam.location=Vector((focus[0],-focus[2],focus[1]))+direction*14
    target=Vector((focus[0],-focus[2],focus[1]))
    aim(cam,target)
    cam.data.type='PERSP' if arena or frame=='fight' else 'ORTHO'
    cam.data.ortho_scale=span
    cam.data.lens=14*cam.data.sensor_width/span
    bpy.context.view_layer.update()
    scene.render.filepath=str(folder/(name+'.png'))
    # Record evaluated bind origins in the same axes as the GLB. This
    # checks the actual DCC pose, independent of the Python exporter.
    graph=bpy.context.evaluated_depsgraph_get()
    bones=arm.evaluated_get(graph).pose.bones
    measured={}
    for joint in bones.keys():
        pos=arm.matrix_world@bones[joint].matrix.translation
        measured[joint]=[round(x,6) for x in (pos.x,pos.z,-pos.y)]
    bottoms=[]
    margins=[]
    for obj in bpy.context.scene.objects:
        if obj.type!='MESH' or not any(m.type=='ARMATURE' for m in obj.modifiers):continue
        evaluated=obj.evaluated_get(graph)
        coords=np.empty(3*len(evaluated.data.vertices),dtype='f4')
        evaluated.data.vertices.foreach_get('co',coords)
        low=evaluated.matrix_world[2]
        bottoms.append(float(np.min(coords.reshape(-1,3)@np.array(low[:3])+low[3])))
        camera_inverse=np.array(cam.matrix_world.inverted()@evaluated.matrix_world)
        plane=coords.reshape(-1,3)@camera_inverse[:2,:3].T+camera_inverse[:2,3]
        if cam.data.type=='PERSP':
            depth=-(coords.reshape(-1,3)@camera_inverse[2,:3]+camera_inverse[2,3])
            plane*=14/depth[:,None]
        plane[:,1]*=scene.render.resolution_x/opts.size
        margins.append(float(.5-np.max(abs(plane))/span))
    bpy.ops.render.render(write_still=True)
    case=dict(shot=name,pose=action,tick=t,seconds=t/60,camera=dict(azimuth=yaw,elevation=pitch,span=span,
                  target=focus,orthographic=cam.data.type=='ORTHO',**camera_data),light=opts.lighting,
                  size=[scene.render.resolution_x,opts.size],
                  samples=opts.samples,measured=measured,ground=min(bottoms),full_body_margin=min(margins),
                  model_sha256=signature)
    (folder/(name+'.json')).write_text(json.dumps(case,indent=2)+'\n',encoding='utf-8')
