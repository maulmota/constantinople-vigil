"""Blender proof of the exported galley and actions. Run via the shared Blender queue."""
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
OUT=next(p for p in ROOT.parents if (p/'Tools'/'Monsters'/'studio.py').exists())/'Saved'/'Next'/'Sounder'/'Proof'
sys.dont_write_bytecode=True
sys.path.insert(0,str(ROOT))
from views import STUDIES
sys.path.pop(0)
ap=argparse.ArgumentParser()
ap.add_argument('shots',nargs='+')
ap.add_argument('--revision',default='current')
ap.add_argument('--size',default=840,type=int)
ap.add_argument('--draft',action='store_true')
ap.add_argument('--lighting',choices=['day','nave','edge'],default='day')
opts=ap.parse_args(sys.argv[sys.argv.index('--')+1:])
def valid_name(name):
    if not name or not all(c.isalnum() or c in '_-' for c in name):raise ValueError(name)
    return name

folder=OUT/valid_name(opts.revision)
folder.mkdir(parents=True,exist_ok=True)
source=(OUT/'Study' if opts.draft else ROOT.parents[1]/'Models')/'sounder'/'model.glb'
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
scene.render.engine='BLENDER_EEVEE'
if hasattr(scene,'eevee'):
    if hasattr(scene.eevee,'taa_render_samples'):scene.eevee.taa_render_samples=14
    if hasattr(scene.eevee,'use_gtao'):scene.eevee.use_gtao=True
    if hasattr(scene.eevee,'use_raytracing'):scene.eevee.use_raytracing=False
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
# A shot definition is label:yaw:pitch:framing:clip:seconds. Omitted arguments
# default to the neutral pose. Locations are metres in glTF world coordinates.
FRAMES={
    'body':((0,1.535,.0),6.74),'deck':((0,.74,-.02),3.64),
    'mask':((0,2.55,-.427),1.247),'eye':((.08,.54,.953),1.43),
    'grip':((-.333,1.15,.0),.861),'chest':((0,1.815,-.262),2.74),
    'thole':((-.825,1.04,.18),.817),'blade':((-2.445,.783,.86),1.66),
    'vane':((1.292,2.887,-1.053),1.976),'plan':((0,.96,.22),6.89),
    'prow':((0,.661,.44),2.47),'broad':((0,1.644,.0),7.05),
    'narrow':((0,1.526,.04),4.11),'oars':((0,1.34,.16),5.28)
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
    floor.hide_render=pitch<=0.
    valid_name(name)
    if arm.animation_data:arm.animation_data.action=None
    for bone in arm.pose.bones:bone.matrix_basis.identity()
    if action not in ('none','bind'):
        assert action in manifest['clips'],action
        act=bpy.data.actions.get(action) or next(a for a in bpy.data.actions if a.name.startswith(action+'_') and not a.name.startswith(action+'_end'))
        if not arm.animation_data:arm.animation_data_create()
        arm.animation_data.action=act
        if act.slots:arm.animation_data.action_slot=act.slots[0]
    total=t*scene.render.fps
    scene.frame_set(math.floor(total),subframe=total%1.)
    bpy.context.view_layer.update()
    focus,span=FRAMES[frame]
    target=Vector((focus[0],-focus[2],focus[1]))
    a,b=math.radians(yaw),math.radians(pitch)
    cam.location=target+Vector((math.sin(a)*math.cos(b),-math.cos(a)*math.cos(b),math.sin(b)))*14
    aim(cam,target)
    cam.data.ortho_scale=span
    bpy.context.view_layer.update()
    scene.render.filepath=str(folder/(name+'.png'))
    # Record evaluated bind origins in the same axes as the GLB. This
    # checks the actual DCC pose, independent of the Python exporter.
    graph=bpy.context.evaluated_depsgraph_get()
    bones=arm.evaluated_get(graph).pose.bones
    measured={}
    for joint in ['keel','handR','handL','head','oarR','oarL','vaneR','vaneL']:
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
        margins.append(float(.5-np.max(abs(plane))/span))
    bpy.ops.render.render(write_still=True)
    case=dict(shot=name,pose=action,seconds=t,camera=dict(azimuth=yaw,elevation=pitch,span=span,
                  target=focus,orthographic=True),light=opts.lighting,size=[opts.size,opts.size],
                  measured=measured,ground=min(bottoms),full_body_margin=min(margins),
                  model_sha256=signature)
    (folder/(name+'.json')).write_text(json.dumps(case,indent=2)+'\n',encoding='utf-8')
