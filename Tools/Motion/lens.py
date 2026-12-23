"""Blender side of film.py. Loads one plate, then replays baked vertex films.

Every request in the job shares the plate, so the textures only load once.
"""
import json
import math
import sys
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector

job=json.loads(Path(sys.argv[sys.argv.index('--')+1]).read_text(encoding='utf-8'))
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
bpy.ops.import_scene.gltf(filepath=job['plate'],import_shading='NORMALS')
films=np.load(job['film'],mmap_mode='r')
objects={o.name.split('.')[0]:o for o in bpy.data.objects if o.type=='MESH'}
order=[objects[n] for n in job['names']]
for o in order:
    if 'custom_normal' in o.data.attributes:o.data.attributes.remove(o.data.attributes['custom_normal'])
    o.data.polygons.foreach_set('use_smooth',[True]*len(o.data.polygons))
    # The importer places the Y-up conversion on vertices, not on objects.
    o.matrix_world.identity()
engines=[i.identifier for i in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
try:sc.render.engine='BLENDER_EEVEE'
except TypeError:sc.render.engine='BLENDER_EEVEE_NEXT'
sc.eevee.taa_render_samples=job.get('samples',12)
sc.render.image_settings.file_format='JPEG'
sc.render.image_settings.quality=92
sc.render.resolution_x,sc.render.resolution_y=job['size']
sc.view_settings.view_transform='AgX'
sc.view_settings.exposure=.35
world=bpy.data.worlds.new('Sky')
world.use_nodes=True
sc.world=world
back=world.node_tree.nodes.get('Background')
back.inputs[0].default_value=(.34,.37,.43,1)
back.inputs[1].default_value=.9

def light(pos,energy,color):
    d=bpy.data.lights.new('L','SUN')
    d.energy=energy
    d.color=color
    ob=bpy.data.objects.new('L',d)
    sc.collection.objects.link(ob)
    ob.rotation_euler=(-Vector(pos)).to_track_quat('-Z','Y').to_euler()
    return ob
key=light((-3,-4,6),3.1,(1.,.95,.87))
rim=light((4,3,4),1.7,(.73,.82,1.))

# Half-metre floor tiles let the eye read a sliding or floating foot.
floor=bpy.data.meshes.new('Floor')
n=12
w=2*n+1
floor.from_pydata([(x*.5,y*.5,0.) for y in range(-n,n+1) for x in range(-n,n+1)],[],
    [(j*w+i,j*w+i+1,j*w+w+i+1,j*w+w+i) for j in range(2*n) for i in range(2*n)])
for k,c in enumerate([(.13,.14,.16,1),(.17,.18,.205,1)]):
    m=bpy.data.materials.new('F%d'%k)
    m.use_nodes=True
    b=m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value=c
    b.inputs['Roughness'].default_value=.95
    floor.materials.append(m)
for j,p in enumerate(floor.polygons):
    p.material_index=(j//(2*n)+j%(2*n))%2
sc.collection.objects.link(bpy.data.objects.new('Floor',floor))
cam=bpy.data.cameras.new('C')
co=bpy.data.objects.new('C',cam)
sc.collection.objects.link(co)
sc.camera=co
index=np.cumsum([0]+[len(o.data.vertices) for o in order])
assert index[-1]==films.shape[1],(index[-1],films.shape)
last=None
for shot in job['shots']:
    if shot['frame']!=last:
        pts=films[shot['frame']]
        q=np.stack([pts[:,0],-pts[:,2],pts[:,1]],-1).astype(np.float32)
        for o,a,b in zip(order,index,index[1:]):
            o.data.vertices.foreach_set('co',q[a:b].ravel())
            o.data.update()
        last=shot['frame']
    yaw=math.radians(shot['yaw'])
    pitch=math.radians(shot.get('pitch',7.))
    target=Vector((shot['at'][0],-shot['at'][2],shot['at'][1]))
    # yaw 0 looks at the face, 90 at the fighter's left side, 180 from behind.
    co.location=target+shot.get('distance',6.)*Vector((math.sin(yaw)*math.cos(pitch),-math.cos(yaw)*math.cos(pitch),math.sin(pitch)))
    co.rotation_euler=(target-co.location).to_track_quat('-Z','Y').to_euler()
    cam.angle=math.radians(shot.get('fov',26.))
    key.rotation_euler=(-Vector((math.sin(yaw-.75)*3,-math.cos(yaw-.75)*3,4.))).to_track_quat('-Z','Y').to_euler()
    sc.render.filepath=shot['out']
    bpy.ops.render.render(write_still=True)
print('LENS',len(job['shots']),flush=True)
