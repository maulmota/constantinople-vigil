"""Render private spear studies in the shared Blender queue."""
import sys,math
from pathlib import Path
sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parent
PROJECT=next(p for p in ROOT.parents if (p/'Tools/Arsenal/studio.py').is_file())
sys.path.insert(0,str(PROJECT/'Tools/Arsenal'))
import studio

studio.OUT=studio.DECODED=ROOT/'out'
studio.QA=ROOT/'checks'
for arg in studio.args:
    if arg=='icon':
        studio.icon('martim')
        continue
    assert arg.isidentifier()
    path=studio.QA/f'{arg}.glb'
    if arg=='sentry':
        # Perspective, actual hero scale. Front camera at the initial Mirror yaw.
        sc=studio.scene(False,res=1080,samples=8)
        objects=studio.load(path)
        sc.render.resolution_x=1920
        cam=sc.camera
        cam.data.type='PERSP'
        cam.data.sensor_fit='HORIZONTAL'
        cam.data.lens=cam.data.sensor_width*.5/(math.tan(math.radians(19.))*16./9.)
        cam.location=(0.,-3.54,1.22)
        studio.aim(cam,(0.,0.,.99))
        studio.light('Key',(-1.45,-2.35,3.35),212,(1.,.85,.69),2.35,2.8,(0.,0.,1.))
        studio.light('Fill',(1.38,-2.45,1.6),115,(.65,.82,1.),1.15,2.,(0.,0.,1.))
        studio.light('Rim',(.5,1.1,2.86),243,(1.,.75,.45),2.67,.48,(0.,0.,1.29))
        sc.world.node_tree.nodes.get('Background').inputs[0].default_value=(.064,.074,.097,1.)
        sc.render.filepath=str(path.with_suffix('.png'))
        studio.bpy.ops.render.render(write_still=True)
    else:
        studio.roster(path)
