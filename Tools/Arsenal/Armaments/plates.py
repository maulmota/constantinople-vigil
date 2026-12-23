"""Rendered equipment portraits, with their real cumulative grade fittings."""
from pathlib import Path
from math import radians,sin,cos
import sys
import bpy
from mathutils import Matrix,Vector
HERE=Path(__file__).resolve().parent
PROJECT=next(d for d in HERE.parents if (d/'Tools/Arsenal/Armaments/armswork.py').is_file())
TOOLS=PROJECT/'Tools/Arsenal'
sys.dont_write_bytecode=True
sys.path.insert(0,str(TOOLS))
import studio
sys.path.pop(0)

QA=HERE/'checks'
KIT={'mattock':'martim_mattock','crossbow':'toxotes_crossbow','codex':'kandelaptes_codex'}
ROSTER=('varangian','spatharios','melodos','alchemist')
# Looking partly down the shaft of the adze exposes its transverse working
# edge. The varangian blade is seen directly across the socket.
ANGLES={'mattock':(-34.,48.,47.),'varangian':(2.,-7.,39.),
        'melodos':(48.,19.,43.),'alchemist':(24.,7.,45.),'spatharios':(7.,-12.,42.)}

def scope(yaw,loft,roll):
    a,b=radians(yaw),radians(loft)
    look=Vector((cos(a)*cos(b),-sin(a)*cos(b),sin(b)))
    side=Vector((0,0,1)).cross(look).normalized()
    up=look.cross(side)
    return Matrix.Rotation(radians(roll),4,'Y')@Matrix((side,-look,up)).to_4x4()

def frames(w,alt=None):
    if alt is not None:return scope(*alt)
    if w in ANGLES:return scope(*ANGLES[w])
    pitch,angle=(61.,43.) if w=='crossbow' else (67.,-11.)
    return Matrix.Rotation(radians(180.+angle),4,'Y')@Matrix.Rotation(radians(pitch),4,'X')

def load(w,g):
    src=TOOLS/'out'/KIT.get(w,w)
    root=src/'primary.glb' if w in ROSTER else QA/('plain_'+w+'.glb')
    parts=studio.load(root)
    for i in range(1,g+1):
        parts.extend(studio.load(src/('arm_'+str(i)+'.glb')))
    return parts

def finish(objects,g):
    # Grade 0 is oxidised, grade 1 a warm polish, grade 2 the colour of
    # the live casting, grade 3 newly burnished. The paints stay legible.
    saturation=(.32,.69,.99,1.18)[g]
    value=(.70,.82,1.,1.115)[g]
    materials={m for ob in objects if ob.type=='MESH' for m in ob.data.materials}
    for m in materials:
        if not m or not m.node_tree:continue
        nt=m.node_tree
        for shader in [node for node in nt.nodes if node.type=='BSDF_PRINCIPLED']:
            socket=shader.inputs['Base Color']
            hsv=nt.nodes.new('ShaderNodeHueSaturation')
            if socket.links:
                nt.links.new(socket.links[0].from_socket,hsv.inputs['Color'])
            else:hsv.inputs['Color'].default_value=socket.default_value
            hsv.inputs['Saturation'].default_value=saturation
            hsv.inputs['Value'].default_value=value
            nt.links.new(hsv.outputs['Color'],socket)
            rough=shader.inputs['Roughness']
            delta=(.175,.083,.0,-.064)[g]
            if rough.links:
                adjust=nt.nodes.new('ShaderNodeMath')
                adjust.operation='ADD'
                adjust.inputs[1].default_value=delta
                nt.links.new(rough.links[0].from_socket,adjust.inputs[0])
                nt.links.new(adjust.outputs[0],rough)
            else:rough.default_value=max(.12,min(.89,rough.default_value+delta))

def fit(w,g,width=1.54,x=0.,z=0.,alt=None):
    parts=load(w,g)
    finish(parts,g)
    studio.orient(parts,frames(w,alt))
    lo,hi=studio.bounds(parts)
    scale=width/max((hi-lo).x,(hi-lo).z)
    center=(hi+lo)*.5
    move=Matrix.Translation((x,0.,z))@Matrix.Scale(scale,4)@Matrix.Translation(-center)
    studio.orient(parts,move)
    return parts

def lamps(g):
    studio.light('Ivory sky',(-1.7,-2.6,2.4),218,(1.,.896,.775),2.4,2.2)
    studio.light('Etched edge',(2.4,-1.4,.33),95,(.62,.79,1.),.54,2.5)
    studio.light('Gilding',(1.76,.73,2.2),288,(1.,.75,.49),.45,2.1)
    studio.light('Soft bounce',(-1.8,.68,-1.7),124,(.84,.85,1.),1.4,1.3)
    if g>=2:
        studio.light('Glaze',(-.86,-1.7,.25),21 if g==2 else 44,(.95,.95,1.),.35,2.2)

def icon(w,g):
    assert (w in KIT or w in ROSTER) and g in range(4)
    sc=studio.scene(res=512,samples=12)
    sc.view_settings.exposure=.0
    sc.camera.data.ortho_scale=1.685
    fit(w,g)
    lamps(g)
    if HERE==TOOLS/'Armaments':
        target=TOOLS/'out'/KIT.get(w,w)/('icon_'+str(g)+'.png')
        assert target.resolve().parent.parent==(TOOLS/'out').resolve()
    else:
        target=QA/(w+'_'+str(g)+'.png')
        assert target.resolve().parent==QA.resolve()
    sc.render.filepath=str(target)
    bpy.ops.render.render(write_still=True)

def adze():
    sc=studio.scene(res=1260,samples=7,transparent=False)
    sc.render.resolution_y=840
    sc.camera.data.ortho_scale=2.85
    sc.view_settings.exposure=.03
    for i,(a,b) in enumerate([(9,44),(33,42),(61,39),(-18,35),(-35,50),(-59,43)]):
        fit('mattock',3,.827,(i%3-1)*.95,(.5-i//3)*.95,(a,b,43.))
    lamps(2)
    sc.render.filepath=str(QA/'six.png')
    bpy.ops.render.render(write_still=True)

if __name__=='__main__':
    for opt in sys.argv[sys.argv.index('--')+1:]:
        if opt=='six':adze()
        elif opt.startswith('cloth:'):
            path=(QA/(opt.split(':')[1]+'.glb')).resolve()
            assert path.parent==QA.resolve()
            sc=studio.scene(False,res=1472,samples=5)
            sc.render.resolution_y=680
            sc.camera.data.ortho_scale=1.90
            sc.camera.data.shift_x=0.
            sc.view_settings.exposure=-.25
            lamps(1)
            parts=studio.load(path)
            for x in (-.75,.75):
                camera=sc.camera
                camera.location.x=x
                sc.render.resolution_x=808
                sc.camera.data.ortho_scale=.943
                sc.render.filepath=str(path.with_name(path.stem+('_old.png' if x<0 else '_new.png')))
                bpy.ops.render.render(write_still=True)
        elif opt.startswith('roster:'):
            path=(QA/(opt.split(':')[1]+'.glb')).resolve()
            assert path.parent==QA.resolve()
            studio.roster(path)
        else:
            w,*suffix=opt.split(':')
            for n in ([int(x) for x in suffix] if suffix else range(4)):
                icon(w,n)
