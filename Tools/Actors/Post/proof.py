"""Render the actual exported pell in Blender. Run through the shared Blender queue."""
import sys,math
from pathlib import Path
import bpy
from mathutils import Vector,Matrix

here=Path(__file__).resolve().parent
out=here/'Proof'
out.mkdir(exist_ok=True)
views=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['stance','target','rear','recoil']
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.render.fps=60
bpy.ops.import_scene.gltf(filepath=str(here/'Models/practice_post/model.glb'),import_pack_images=True,merge_vertices=False)
arm=next(o for o in sc.objects if o.type=='ARMATURE')
arm.animation_data.use_nla=False
def motion(name,phase=0):
    action=next(a for a in bpy.data.actions if a.name==name or a.name.startswith(name+'_'))
    # Blender retains values for channels not keyed by the next action.
    # Reset to the node's authored default before each independent proof.
    arm.animation_data.action=None
    for bone in arm.pose.bones:bone.matrix_basis=Matrix.Identity(4)
    arm.pose.bones['drill_mount'].scale=(.00001,)*3
    arm.animation_data.action=action
    if action.slots:arm.animation_data.action_slot=action.slots[0]
    sc.frame_set(phase)
motion('idle')
sc.render.engine='BLENDER_EEVEE'
sc.render.threads_mode='FIXED';sc.render.threads=3
if hasattr(sc,'eevee') and hasattr(sc.eevee,'taa_render_samples'):sc.eevee.taa_render_samples=14
sc.render.resolution_percentage=100
sc.render.image_settings.file_format='PNG'
sc.view_settings.view_transform='AgX'
try:sc.view_settings.look='AgX - Medium High Contrast'
except TypeError:pass
sc.world=bpy.data.worlds.new('Dawn')
sc.world.use_nodes=True
bg=sc.world.node_tree.nodes.get('Background')
bg.inputs['Color'].default_value=(.21,.246,.31,1.)
bg.inputs['Strength'].default_value=.47
def aim(obj,p):
    obj.rotation_euler=(Vector(p)-obj.location).to_track_quat('-Z','Y').to_euler()
def light(name,p,rgb,energy,r):
    data=bpy.data.lights.new(name,'AREA')
    data.shape='DISK';data.size=r;data.energy=energy;data.color=rgb
    item=bpy.data.objects.new(name,data)
    sc.collection.objects.link(item)
    item.location=p
    aim(item,(0,0,1))
light('sidelight',(-1.72,-2.36,2.94),(1,.86,.66),175,1.86)
light('sky',(1.86,-1.77,1.83),(.64,.79,1),96,1.9)
light('rim',(.82,1.4,2.66),(1,.69,.38),254,.86)
light('fill',(-1.6,1.3,2.76),(.77,.86,1),137,1.5)
bpy.ops.mesh.primitive_plane_add(size=300)
ground=bpy.context.object
mat=bpy.data.materials.new('Slate')
mat.use_nodes=True
shader=mat.node_tree.nodes.get('Principled BSDF')
shader.inputs['Base Color'].default_value=(.058,.067,.084,1)
shader.inputs['Roughness'].default_value=.73
ground.data.materials.append(mat)
bpy.ops.object.camera_add()
cam=bpy.context.object
sc.camera=cam
cam.data.type='ORTHO'
# Studio sweep for the wider starting camera. Keep it out of the turntable.
def backdrop():
    if 'Cyclorama' in sc.objects:return sc.objects['Cyclorama']
    arc=[(3+3*math.sin(a/20),3-3*math.cos(a/20)) for a in range(32)]+[(6,15)]
    mesh=bpy.data.meshes.new('Cyclorama')
    mesh.from_pydata([(x,y,z) for y,z in arc for x in (-20,20)],[],
                     [(i,i+1,i+3,i+2) for i in range(0,len(arc)*2-2,2)])
    obj=bpy.data.objects.new('Cyclorama',mesh)
    sc.collection.objects.link(obj)
    mesh.materials.append(mat)
    for face in mesh.polygons:face.use_smooth=True
    return obj
drill={
 # action, tick, camera azimuth, elevation slope, view width, look-at XYZ, pixels
 'drill-rest':('idle',0,.32,.17,2.052,(0,0,.9),660,990),
 'drill-park':('post_ready',0,-.51,.20,2.24,(-.24,0,.91),900,950),
 'drill-hinge':('post_sweep',76,1.19,.21,1.24,(0,-.38,1.02),980,810),
 'drill-rail':('post_overhead',48,-1.30,.18,1.64,(-.21,-.29,1.22),920,820),
 'drill-ivory':('post_sweep',48,.39,.26,3.6,(-1.02,-.46,.91),1120,720),
 'drill-guard':('post_sweep',76,1.19,.25,3.44,(0,-1.10,.95),1120,720),
 'drill-red':('post_overhead',48,1.03,.18,3.83,(0,-.51,1.66),870,1080),
 'drill-drop':('post_overhead',84,1.19,.25,3.44,(0,-1.10,.95),1120,720),
 'drill-fold':('post_sweep',106,-.39,.21,2.94,(.43,-.19,.91),920,740),
 'drill-arc-in':('post_sweep',72,0,5.45,5.,(0,-1.02,.91),1000,685),
 'drill-arc-mid':('post_sweep',76,0,5.45,5.,(0,-1.02,.91),1000,685),
 'drill-arc-out':('post_sweep',80,0,5.45,5.,(0,-1.02,.91),1000,685),
 'drill-camera-park':('post_ready',0),
 'drill-camera-ivory':('post_sweep',48),
 'drill-camera-guard':('post_sweep',75),
 'drill-camera-red':('post_overhead',48),
 'drill-camera-drop':('post_overhead',84)}
def drillview(name):
    action,tick,*view=drill[name]
    sc.render.dither_intensity=1. if name=='drill-rest' else .1
    sc.render.image_settings.compression=60
    motion(action,tick)
    print('DRILL_POSE',name,action,tick,'mount',tuple(arm.pose.bones['drill_mount'].scale),
          'elbow',tuple(arm.matrix_world@arm.pose.bones['drill_pad'].head))
    if view:
        if 'Cyclorama' in sc.objects:sc.objects['Cyclorama'].hide_render=True
        a,pitch,span,centre,w,h=view
        cam.data.type='ORTHO';cam.data.ortho_scale=span
        cam.location=Vector(centre)+Vector((4*math.sin(a),-4*math.cos(a),4*pitch))
        aim(cam,centre)
    else:
        # VigilCamera.cpp start, local student at Z = 1.70, facing -Z.
        backdrop().hide_render=False
        w,h=1280,720
        cp,sp=math.cos(.16),math.sin(.16)
        cam.data.type='PERSP';cam.data.sensor_fit='HORIZONTAL'
        cam.data.angle=2*math.atan(math.tan(math.radians(28))*w/h)
        cam.location=(.50,-1.70-3.7*cp,1.64+3.7*sp)
        aim(cam,(.45,-1.70+6*cp,1.62-6*sp))
    sc.render.resolution_x=w;sc.render.resolution_y=h
    sc.render.filepath=str(out/(name+'.png'))
    bpy.ops.render.render(write_still=True)
    print('PRACTICE_POST_RENDER',name)
settings={
 'stance':(.32,.17,2.052,.9,660,990),
 'front':(0,.034,2.03,.91,660,990),
 'target':(-.18,.176,.963,1.371,1080,1000),
 'rear':(2.60,.18,2.056,.9,680,982),
 'recoil':(1.12,.105,2.08,.9,800,970),
 'foot':(.65,.437,1.105,.329,900,850)}
for name in views:
    if name in drill:
        drillview(name)
        continue
    if 'Cyclorama' in sc.objects:sc.objects['Cyclorama'].hide_render=True
    cam.data.type='ORTHO'
    sc.render.dither_intensity=1.
    a,pitch,span,z,w,h=settings[name]
    motion('hit_heavy_f',4) if name=='recoil' else motion('idle')
    sc.render.resolution_x=w;sc.render.resolution_y=h
    cam.data.ortho_scale=span
    cam.location=(4*math.sin(a),-4*math.cos(a),z+4*pitch)
    aim(cam,(0,0,z))
    sc.render.filepath=str(out/(name+'.png'))
    bpy.ops.render.render(write_still=True)
    print('PRACTICE_POST_RENDER',name)
