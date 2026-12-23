"""Render one model at actual scale via the shared Blender queue, never invoke UE."""
import sys, math, pathlib, argparse
import bpy
from mathutils import Matrix, Vector

root=pathlib.Path(__file__).resolve().parent
p=argparse.ArgumentParser()
p.add_argument('name')
p.add_argument('--view',default='front',choices=('front','quarter','profile','back','high','detail','muzzle','bridle','stone'))
p.add_argument('--clip',default=None)
p.add_argument('--time',default=.0,type=float)
p.add_argument('--size',default=820,type=int)
p.add_argument('--loss-mask',default=0,type=int,choices=range(15))
arg=p.parse_args(sys.argv[sys.argv.index('--')+1:])
if arg.loss_mask and arg.name!='quadriga':
    p.error('A loss mask applies only to the Quadriga')
single=arg.loss_mask.bit_count()==3
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.fps=30
source=root/'Models'/arg.name/'model.glb'
bpy.ops.import_scene.gltf(filepath=str(source),merge_vertices=False,import_pack_images=True)
for obj in bpy.context.scene.objects:
    if obj.type!='ARMATURE':continue
    if obj.animation_data:
        obj.animation_data.action=None
        obj.animation_data.use_nla=False
        if arg.clip:
            action=next(a for a in bpy.data.actions if a.name.split('_Armature')[0]==arg.clip or a.name==arg.clip or a.name.startswith(arg.clip+'_'))
            obj.animation_data.action=action
            if action.slots:obj.animation_data.action_slot=action.slots[0]
scene.frame_set(round(arg.time*30))
if arg.loss_mask:
    # Mirror the native attachment changes on the evaluated skeleton. Keep
    # the GLB untouched so the input for every test is the same skinned rig.
    arm=next(obj for obj in scene.objects if obj.type=='ARMATURE')
    poses=arm.pose.bones
    evaluated={b.name:b.matrix_basis.copy() for b in poses}
    arm.animation_data_clear()
    for b in poses:b.matrix_basis=evaluated[b.name]
    bpy.context.view_layer.update()
    for index in range(4):
        p=poses['head'+str(index)]
        if arg.loss_mask & (1<<index):
            p.scale=(.00001,)*3
        elif single:
            sign=1 if index%2 else -1
            rotation=Matrix.Rotation(-math.radians(30. if index<2 else 5.)*sign,4,'Z')
            pivot=p.matrix.translation.copy()
            move=Vector((-(.42 if index<2 else .16)*sign,0,0))
            p.matrix=Matrix.Translation(pivot+move)@rotation@Matrix.Translation(-pivot)@p.matrix
    if single:
        poses['chariot'].scale=(.00001,)*3
        poses['root'].scale=(.8,)*3
    bpy.context.view_layer.update()
scene.render.engine='BLENDER_EEVEE'
if hasattr(scene,'eevee'):
    if hasattr(scene.eevee,'taa_render_samples'):scene.eevee.taa_render_samples=10
    if hasattr(scene.eevee,'use_gtao'):scene.eevee.use_gtao=True
    if hasattr(scene.eevee,'use_raytracing'):scene.eevee.use_raytracing=False
scene.render.resolution_x=min(arg.size,1024)
scene.render.resolution_y=min(arg.size,1024)
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
try:scene.view_settings.look='AgX - Medium High Contrast'
except TypeError:pass
scene.world=bpy.data.worlds.new('slate')
scene.world.use_nodes=True
bg=scene.world.node_tree.nodes.get('Background')
bg.inputs['Color'].default_value=(.18,.20,.245,1)
bg.inputs['Strength'].default_value=.58
height={'lamp_moth':1.95,'porphyry_empress':3.,'quadriga':4.8,'marble_mourner':2.25}[arg.name]
size={'lamp_moth':2.8,'porphyry_empress':3.47,'quadriga':7.65,'marble_mourner':2.65}[arg.name]
def aim(obj,target):
    obj.rotation_euler=(Vector(target)-obj.location).to_track_quat('-Z','Y').to_euler()
def light(tag,point,colour,power,radius):
    l=bpy.data.lights.new(tag,'AREA')
    l.shape='DISK';l.size=radius*size;l.energy=.42*power*size**2;l.color=colour
    ob=bpy.data.objects.new(tag,l);scene.collection.objects.link(ob)
    ob.location=Vector(point)*size
    aim(ob,(0,0,height*.48))
light('window',(-.87,-1.37,1.76),(1,.87,.7),104,.95)
light('bounce',(.89,-.52,.69),(.57,.74,1),48,.93)
light('edge',(.26,.74,1.21),(1,.74,.42),157,.73)
light('top',(-.36,.17,1.98),(.85,.88,1.),95,.63)
bpy.ops.mesh.primitive_plane_add(size=180*size)
floor=bpy.context.object
mat=bpy.data.materials.new('stone')
mat.use_nodes=True
shader=mat.node_tree.nodes.get('Principled BSDF')
shader.inputs['Base Color'].default_value=(.07,.078,.096,1)
shader.inputs['Roughness'].default_value=.48
floor.data.materials.append(mat)
bpy.ops.object.camera_add()
cam=bpy.context.object;scene.camera=cam
cam.data.type='ORTHO'
a={'front':0,'quarter':.74,'profile':math.pi*.5,'back':math.pi,'high':.28,'detail':.34,
   'muzzle':1.94,'bridle':.64,'stone':.24}[arg.view]
target=Vector((0,0,height*.5))
if arg.name=='lamp_moth':target.z=1.065
if arg.name=='quadriga':target.y=.34
if arg.name=='quadriga' and arg.view=='profile':
    size=8.48
    target.y=.68 if not arg.clip else .50
if single:
    size=5.24 if arg.view=='profile' else 4.68
    target.z=1.89
    target.y=-.18 if arg.view=='profile' else -.31
if arg.view=='detail':
    target.z=height*.823
    if arg.name=='quadriga':target.y=-1.8
    if arg.name=='lamp_moth':target.z=1.40
    size*=.41
if arg.view in ('muzzle','bridle'):
    target=Vector((1.32,-2.21,3.36))
    if arg.clip=='furnace':target.z=2.86
    elif arg.clip=='scream':target.z=3.94
    elif arg.clip=='bite':target.z=2.78
    size=1.83 if arg.view=='muzzle' else 1.98
if arg.view=='stone':
    target=Vector((0,-.26,.79))
    size=1.71
cam.data.ortho_scale=size
cam.location=target+Vector((math.sin(a)*3,-math.cos(a)*3,2.64 if arg.view=='high' else .34 if arg.view=='quarter' else .165))*size
aim(cam,target)
render=root/'Proof'
render.mkdir(exist_ok=True)
filename=arg.name+'-'+arg.view+('-'+arg.clip+'-'+str(round(arg.time*100)) if arg.clip else '')
if arg.loss_mask:filename+='-loss-'+str(arg.loss_mask)
scene.render.image_settings.file_format='PNG'
scene.render.filepath=str(render/(filename+'.png'))
bpy.ops.render.render(write_still=True)
