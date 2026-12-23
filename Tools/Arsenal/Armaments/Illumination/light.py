"""Material proof in Blender. The bound pages and sample mounts are test fixtures."""
from pathlib import Path
from math import pi,sin,exp
import argparse
import json
import sys
import bpy
from mathutils import Vector

HERE=Path(__file__).resolve().parent
PROJECT=next(p for p in HERE.parents if (p/'Tools/Foundry/Mask/probe.py').exists())
sys.path.insert(0,str(PROJECT/'Tools/Foundry/Mask'))
from probe import world,lamp,orient,LIGHTS,HDR


def simple(name,base,rough=.65):
    material=bpy.data.materials.new(name)
    if material.node_tree is None:
        material.use_nodes=True
    pbr=material.node_tree.nodes.get('Principled BSDF')
    pbr.inputs['Base Color'].default_value=(*base,1.)
    pbr.inputs['Roughness'].default_value=rough
    return material


def illumination(receipt):
    mat=simple('Scriptorium',(1.,1.,1.))
    graph=mat.node_tree
    node,link=graph.nodes.new,graph.links.new
    pbr=graph.nodes.get('Principled BSDF')
    def channel(key):
        src=node('ShaderNodeTexImage')
        image=bpy.data.images.load(str(HERE/(key+'.png')),check_existing=True)
        image.colorspace_settings.name='sRGB' if key in ('albedo','emissive') else 'Non-Color'
        src.image=image
        src.interpolation='Linear'
        return src.outputs[0]
    split=node('ShaderNodeSeparateColor')
    link(channel('orm'),split.inputs[0])
    mix=node('ShaderNodeMixRGB')
    mix.blend_type='MULTIPLY'
    mix.inputs[0].default_value=.6
    link(channel('albedo'),mix.inputs[1])
    link(split.outputs[0],mix.inputs[2])
    link(mix.outputs[0],pbr.inputs['Base Color'])
    link(split.outputs[1],pbr.inputs['Roughness'])
    link(split.outputs[2],pbr.inputs['Metallic'])
    normal=node('ShaderNodeNormalMap')
    normal.inputs['Strength'].default_value=receipt['factors']['normalScale']
    link(channel('normal'),normal.inputs['Color'])
    link(normal.outputs['Normal'],pbr.inputs['Normal'])
    link(channel('emissive'),pbr.inputs['Emission Color'])
    pbr.inputs['Emission Strength'].default_value=receipt['factors']['emissiveFactor'][0]
    return mat


def mount(name,p,d,mat,r=.001):
    bpy.ops.mesh.primitive_cube_add(size=1.,location=p)
    block=bpy.context.object
    block.name=name
    block.dimensions=d
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    bevel=block.modifiers.new('Rolled edge','BEVEL')
    bevel.width=r
    bevel.segments=4
    bevel.harden_normals=True
    block.data.materials.append(mat)


def surface(info,mat,key,center,w,h,relief=lambda u,v:0.):
    x,y,z=center
    nx,ny=46,12
    verts,faces,uv=[],[],[]
    u0,v0,u1,v1=info['regions'][key]['uv']
    for j in range(ny+1):
        v=j/ny
        for i in range(nx+1):
            u=i/nx
            verts.append((x+(u-.5)*w,y+(v-.5)*h,z+relief(u,v)))
            uv.append((u0+(u1-u0)*u,1.-v1+(v1-v0)*v))
            if j<ny and i<nx:
                k=j*(nx+1)+i
                faces.append((k,k+1,k+nx+2,k+nx+1))
    mesh=bpy.data.meshes.new(key)
    mesh.from_pydata(verts,[],faces)
    obj=bpy.data.objects.new(key,mesh)
    bpy.context.collection.objects.link(obj)
    mesh.materials.append(mat)
    tex=mesh.uv_layers.new()
    for face in mesh.polygons:
        face.use_smooth=True
    for idx,loop in enumerate(mesh.loops):
        tex.data[idx].uv=uv[loop.vertex_index]
    mesh.update()
    return obj


def samples(info):
    paint=illumination(info)
    board=simple('Oxblood',(.076,.013,.015),.48)
    vellum=simple('Fold',(.64,.49,.28),.76)
    lining=simple('Lining',(.016,.019,.026),.74)
    mount('Table',(0.,0.,-.012),(1.45,1.,.024),lining,.004)
    x,y=-.117,.044
    mount('Open boards',(x,y,.005),(.414,.285,.01),board,.003)
    for i,key in enumerate(['folio_left','folio_right']):
        c=x+(i-.5)*.197
        mount('Letters',(c,y,.0185),(.196,.27,.017),vellum,.0011)
        for n in range(1,5):
            mount('Section',(c,y,.01+n*.003),(.197,.271,.0014),vellum,.0004)
        def curve(u,v):
            t=1.-u if i==0 else u
            return .012*(1.-exp(-t*12.))*(1.-t)**1.9+.00054*sin(v*6.+t*7.)
        page=surface(info,paint,key,(c,y,.02764),.196,.27,curve)
        page.data.materials.append(vellum)
        thick=page.modifiers.new('Page edge','SOLIDIFY')
        thick.thickness=.002
        thick.material_offset=1
        thick.material_offset_rim=1
    x=.213
    mount('Rear board',(x,y,.005),(.206,.282,.01),board,.002)
    mount('Book block',(x,y,.02),(.196,.266,.025),vellum,.0012)
    mount('Upper board',(x,y,.037),(.206,.282,.01),board,.002)
    mount('Spine',(x-.1,y,.02),(.013,.28,.04),board,.004)
    surface(info,paint,'cover',(x,y,.0421),.196,.270)
    for j,key in enumerate(('stock_inlay','mattock_inlay','hammered_steel','olive_wood')):
        x=(j-1.5)*.166
        mount('Trial mount',(x,-.137,.005),(.158,.046,.01),board,.002)
        surface(info,paint,key,(x,-.137,.0101),.15,.038,lambda u,v:.0021*sin(v*pi))


def render(cfg):
    scene=bpy.context.scene
    receipt=json.loads((HERE/'atlas.json').read_text(encoding='utf8'))
    samples(receipt)
    camera=bpy.data.objects.new('Camera',bpy.data.cameras.new('Camera'))
    scene.collection.objects.link(camera)
    scene.camera=camera
    camera.data.type='ORTHO'
    camera.data.ortho_scale=.705
    target=Vector((-.003,.014,.021))
    camera.location=target+Vector((.008,-.267,1.))
    camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.engine='CYCLES'
    scene.cycles.device='CPU'
    scene.cycles.samples=cfg.samples
    scene.cycles.max_bounces=3
    scene.cycles.use_denoising=True
    scene.render.resolution_percentage=100
    scene.render.resolution_x=cfg.width
    scene.render.resolution_y=round(.547*cfg.width)
    scene.render.image_settings.file_format='PNG'
    scene.render.image_settings.color_mode='RGB'
    scene.render.use_persistent_data=True
    scene.view_settings.view_transform='AgX'
    scene.view_settings.look='AgX - Medium High Contrast'
    scene.view_settings.exposure=-.57
    source,sky=world(scene,False)
    key,bounce,fill,rim=[lamp(scene,k) for k in ('Window','Bounce','Fill','Rim')]
    dest=PROJECT/'Saved/Next/Armaments/Illumination/Checks'
    dest.mkdir(exist_ok=True)
    for name in cfg.states:
        power,k,b,f,r=LIGHTS[name]
        source.image=bpy.data.images.load(str(HDR/(name+'.hdr')))
        sky.inputs['Strength'].default_value=power
        orient(key,(-40,-17,-30),k,4.)
        orient(bounce,(-.46,-.19,-1),b,50.)
        orient(fill,(.6,.94,-.5),f,24.)
        orient(rim,(-.4,-.47,-.36),r,15.)
        path=dest/('materials-'+name+'.png')
        scene.render.filepath=str(path)
        bpy.ops.render.render(write_still=True)
        print('LIGHT_OK',path,flush=True)


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--states',nargs='+',choices=tuple(LIGHTS),default=['gilded'])
    ap.add_argument('--samples',type=int,default=8)
    ap.add_argument('--width',type=int,default=1600)
    cfg=ap.parse_args(sys.argv[sys.argv.index('--')+1:])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    render(cfg)
