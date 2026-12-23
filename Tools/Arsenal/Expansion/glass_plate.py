"""Review the paired taps under one of the three nave probes.

Run with Builds/Threejs/tools/blender.mjs only.
"""
from pathlib import Path
import bpy,sys
from mathutils import Vector,Matrix
sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
ROOT=next(p for p in HERE.parents if (p/'Tools'/'Arsenal'/'studio.py').exists())
sys.path.insert(0,str(ROOT/'Tools'/'Arsenal'))
import studio
sys.path.pop(0)
sys.path.insert(0,str(ROOT/'Tools'/'Foundry'/'Mask'))
from probe import world,lamp,orient,LIGHTS,HDR
sys.path.pop(0)
QA=HERE/'checks'
FRAMES={
    'turn':((.125,-1.,.39),(.0,0.,1.),.79,.387,0.053),
    'back':((0.,-1.,.053),(.0,0.,1.),.754,.378,.048),
    'sight':((.88,-.53,.61),(.0,1.,.0),.97,.474,.024),
    'side':((1.,-.22,.24),(.0,0.,1.),.986,.448,.046),
    'front':((-.17,1.,.23),(.0,0.,1.),.797,.407,.055),
    'long':((-.84,-.41,.29),(.0,1.,.0),1.7,1.45,0.)}

def xyz(q):return Vector((q[0],-q[2],q[1]))

def pairing(item,view,state,res=1500):
    look,up,width,height,offset=FRAMES[view]
    sc=studio.scene(False,res=res,samples=12)
    sc.render.resolution_y=round(res*height/width)
    sc.camera.data.ortho_scale=width
    sc.view_settings.exposure=-.42
    sc.render.image_settings.color_mode='RGB'
    sc.world=None
    source,sky=world(sc,False)
    power,k,b,f,r=LIGHTS[state]
    source.image=bpy.data.images.load(str(HDR/(state+'.hdr')))
    sky.inputs['Strength'].default_value=power
    key,bounce,fill,rim=[lamp(sc,k) for k in ('Window','Bounce','Fill','Rim')]
    orient(key,(-40,17,-30),k,4.)
    orient(bounce,(-.46,-.19,-1),b,50.)
    orient(fill,(-.86,.78,-.45),f,24.)
    orient(rim,(.5,-.47,-.36),r,15.)
    forward=xyz(look).normalized()
    horizontal=xyz(up).cross(forward).normalized()
    vertical=forward.cross(horizontal)
    rotation=Matrix((horizontal,-forward,vertical)).to_4x4()
    center=xyz([0.,.714 if view!='long' else .457,offset])
    for s,kind in [(-1,'fire'),(1,'brine')]:
        objects=studio.load(QA/(item+'_'+kind+'.glb'))
        frame=Matrix.Translation((s*width*.25,0.,0.))@rotation@Matrix.Translation(-center)
        studio.orient(objects,frame)
    sc.render.filepath=str(QA/(state+'-'+view+'-'+item+'.png'))
    bpy.ops.render.render(write_still=True)

if __name__=='__main__':
    for entry in sys.argv[sys.argv.index('--')+1:]:
        fields=entry.split(':')
        if len(fields)==1:
            studio.roster(QA/(entry+'.glb'))
        else:pairing(*fields)
