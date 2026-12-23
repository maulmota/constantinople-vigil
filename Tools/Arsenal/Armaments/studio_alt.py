"""Only run through the existing Threejs/tools/blender.mjs queue."""
from pathlib import Path
import sys,math
import bpy
from mathutils import Matrix,Vector
sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
ROOT=next(p for p in HERE.parents if (p/'Tools'/'Arsenal'/'studio.py').exists())
sys.path.insert(0,str(ROOT/'Tools'/'Arsenal'))
import studio as base
sys.path.pop(0)
QA=HERE/'checks'
args=sys.argv[sys.argv.index('--')+1:]
def icon(name):
    sc=base.scene(res=512,samples=12)
    obs=base.load(QA/(name+'.glb'))
    if name.startswith('mattock'):
        up=Vector((1.,0.,1.)).normalized()
        diag=Vector((-1.,0.,1.)).normalized()
        face=diag*.86+Vector((0.,-.51,0.))
        up=Matrix.Rotation(math.radians(-19.),3,face.normalized())@up
        m=Matrix((up.cross(face),-face,up)).transposed().to_4x4()
    else:
        pitch,angle=(70,43) if name.startswith('crossbow') else (72,-9)
        m=(Matrix.Rotation(math.radians(180+angle),4,'Y') @ Matrix.Rotation(math.radians(pitch),4,'X'))
    base.orient(obs,m)
    a,b=base.bounds(obs)
    sc.camera.data.ortho_scale=1.087*max(b.x-a.x,b.z-a.z)
    base.orient(obs,Matrix.Translation(-(a+b)*.5))
    base.light_gallery()
    sc.render.filepath=str(QA/(name+'.png'))
    bpy.ops.render.render(write_still=True)

for name in args:
    if name.startswith('icon:'):icon(name[5:])
    elif name.startswith('roster:'):base.roster(QA/(name[7:]+'.glb'))
    else:base.inspect(QA/(name+'.glb'))
