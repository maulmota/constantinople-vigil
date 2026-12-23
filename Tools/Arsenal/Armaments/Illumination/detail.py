"""Render both physical sides of each exported illuminated cheek plate."""
import argparse
from hashlib import sha256
from pathlib import Path
import sys
import bpy
from mathutils import Vector

HERE=Path(__file__).resolve().parent
PROJECT=next(p for p in HERE.parents if (p/'Tools/Foundry/Mask/probe.py').exists())
STAGE=PROJECT/'Saved/Next/Armaments'
sys.path.insert(0,str(PROJECT/'Tools/Foundry/Mask'))
from probe import LIGHTS,HDR,world,lamp,orient


def check(cfg,name,centre,width):
    src=cfg.root/name/'primary.glb'
    digest=sha256(src.read_bytes()).hexdigest()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc=bpy.context.scene
    bpy.ops.import_scene.gltf(filepath=str(src),merge_vertices=False,import_pack_images=True)
    camera=bpy.data.objects.new('Camera',bpy.data.cameras.new('Camera'))
    sc.collection.objects.link(camera)
    sc.camera=camera
    camera.data.type='ORTHO'
    camera.data.ortho_scale=width
    sc.render.engine='CYCLES'
    sc.cycles.device='CPU'
    sc.cycles.samples=9
    sc.cycles.max_bounces=3
    sc.cycles.use_denoising=True
    sc.render.resolution_percentage=100
    sc.render.resolution_x=1024
    sc.render.resolution_y=434
    sc.render.image_settings.file_format='PNG'
    sc.render.image_settings.color_mode='RGB'
    sc.render.use_persistent_data=True
    sc.view_settings.view_transform='AgX'
    sc.view_settings.look='AgX - Medium High Contrast'
    sc.view_settings.exposure=-.5
    source,sky=world(sc,False)
    power,k,b,f,r=LIGHTS[cfg.state]
    source.image=bpy.data.images.load(str(HDR/(cfg.state+'.hdr')))
    sky.inputs['Strength'].default_value=power
    key,bounce,fill,rim=[lamp(sc,k) for k in ('Window','Bounce','Fill','Rim')]
    dest=STAGE/'Illumination/Checks'
    dest.mkdir(parents=True,exist_ok=True)
    for s,side in [(-1,'left'),(1,'right')]:
        orient(key,(-40*s,-17*s,-30),k,4.)
        orient(bounce,(-.46*s,-.19*s,-1),b,50.)
        orient(fill,(-.86*s,.78*s,-.45),f,24.)
        orient(rim,(.5*s,-.47*s,-.36),r,15.)
        at=Vector(centre)
        camera.location=at+Vector((s,-.12,.078))
        camera.rotation_euler=(at-camera.location).to_track_quat('-Z','Y').to_euler()
        path=dest/(name+'-'+side+'.png')
        sc.render.filepath=str(path)
        bpy.ops.render.render(write_still=True)
        print('LIGHT_OK',path,digest[:12],flush=True)
    assert sha256(src.read_bytes()).hexdigest()==digest,'Geometry changed during rendering'


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    default=HERE.parent/'Arsenal/out' if HERE==STAGE/'Illumination' else PROJECT/'Tools/Arsenal/out'
    ap.add_argument('--root',type=Path,default=default)
    ap.add_argument('--state',choices=tuple(LIGHTS),default='gilded')
    cfg=ap.parse_args(sys.argv[sys.argv.index('--')+1:])
    check(cfg,'martim_mattock',(0.,-.012,1.214),.276)
    check(cfg,'toxotes_crossbow',(0.,-.209,.082),.335)
