"""Inspect the actual assembled codex in its neutral bind and full accessory tier."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

import bpy
from mathutils import Matrix,Quaternion,Vector


HERE=Path(__file__).resolve().parent
PROJECT=next(p for p in HERE.parents if (p/'Tools/Foundry/Mask/probe.py').exists())
STAGE=PROJECT/'Saved/Next/Armaments'
sys.path.insert(0,str(PROJECT/'Tools/Foundry/Mask'))
from probe import LIGHTS,HDR,world,lamp,orient


def character(src):
    cfg=json.loads((src/'grips.json').read_text(encoding='utf8'))
    frames={}
    axes=Matrix(((1,0,0,0),(0,0,-1,0),(0,1,0,0),(0,0,0,1)))
    for key,part in cfg.items():
        if not isinstance(part,dict) or 'bone' not in part:
            continue
        if key=='primary':
            bind=Matrix.Identity(4)
        else:
            x,y,z,w=part['rotation']
            rotation=Quaternion((w,x,y,z)).normalized()
            local=Matrix.LocRotScale(Vector(part['offset']),rotation,Vector(part['scale']))
            bind=frames[part['bone'].removeprefix('V_P_')]@local
        frames[key]=bind
        before=set(bpy.context.scene.objects)
        bpy.ops.import_scene.gltf(filepath=str(src/(key+'.glb')),merge_vertices=False,import_pack_images=True)
        created=set(bpy.context.scene.objects)-before
        for obj in created:
            if obj.parent is None:
                obj.matrix_world=axes@bind@axes.transposed()@obj.matrix_world
    bpy.context.view_layer.update()


def render(cfg):
    source_root=cfg.root/'kandelaptes_codex'
    def files():
        selected=[p for p in source_root.glob('*.glb') if p.name!='clips.glb']
        selected.append(source_root/'grips.json')
        return {x.name:sha256(x.read_bytes()).hexdigest() for x in sorted(selected)}
    inputs=files()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    character(source_root)
    camera=bpy.data.objects.new('Camera',bpy.data.cameras.new('Camera'))
    sc.collection.objects.link(camera)
    sc.camera=camera
    camera.data.type='ORTHO'
    camera.data.ortho_scale=.50
    sc.render.engine='CYCLES'
    sc.cycles.device='CPU'
    sc.cycles.samples=10
    sc.cycles.max_bounces=4
    sc.cycles.use_denoising=True
    sc.render.resolution_percentage=100
    sc.render.resolution_x=1312
    sc.render.resolution_y=1112
    sc.render.image_settings.file_format='PNG'
    sc.render.image_settings.color_mode='RGB'
    sc.render.use_persistent_data=True
    sc.view_settings.view_transform='AgX'
    sc.view_settings.look='AgX - Medium High Contrast'
    sc.view_settings.exposure=-.52
    source,sky=world(sc,False)
    power,k,b,f,r=LIGHTS[cfg.state]
    source.image=bpy.data.images.load(str(HDR/(cfg.state+'.hdr')))
    sky.inputs['Strength'].default_value=power
    key,bounce,fill,rim=[lamp(sc,k) for k in ('Window','Bounce','Fill','Rim')]
    dest=STAGE/'Illumination/Checks'
    dest.mkdir(parents=True,exist_ok=True)
    results={}
    for s,name in [(1,'open'),(-1,'back')]:
        orient(key,(-40,-17,-30*s),k,4.)
        orient(bounce,(-.46,-.19,-1*s),b,50.)
        orient(fill,(-.86,.78,-.45*s),f,24.)
        orient(rim,(.5,-.47,-.36*s),r,15.)
        at=Vector((0.,-.009,.098))
        back=Vector((.076,-.164,s)).normalized()
        right=Vector((0.,-1.,0.)).cross(back).normalized()
        up=back.cross(right)
        camera.location=at+back
        camera.rotation_euler=Matrix((right,up,back)).transposed().to_euler()
        path=dest/('codex-'+name+'.png')
        sc.render.filepath=str(path)
        bpy.ops.render.render(write_still=True)
        results[path.name]=sha256(path.read_bytes()).hexdigest()
        print('LIGHT_OK',path,flush=True)
    assert files()==inputs,'Book geometry changed during inspection'
    record=dict(state=cfg.state,inputs=inputs,captures=results)
    (dest/'codex.json').write_text(json.dumps(record,indent=2)+'\n',encoding='utf8')


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    default=HERE.parent/'Arsenal/out' if HERE==STAGE/'Illumination' else PROJECT/'Tools/Arsenal/out'
    ap.add_argument('--root',type=Path,default=default)
    ap.add_argument('--state',choices=tuple(LIGHTS),default='gilded')
    render(ap.parse_args(sys.argv[sys.argv.index('--')+1:]))
