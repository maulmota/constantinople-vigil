"""Look at the actual saved face under the three lighting states or a studio key."""
import argparse
from math import cos, sin, radians
from pathlib import Path
import sys

import bpy
from mathutils import Vector

sys.path.insert(0,str(Path(__file__).resolve().parent))
from paths import PROJECT,REVIEW
sys.path.insert(0,str(PROJECT/"Tools/Foundry/Mask"))
from probe import HDR, LIGHTS, world, orient, lamp


def look(config):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.render.fps=60
    path=REVIEW/"Scratch/pilot/model.glb"
    bpy.ops.import_scene.gltf(filepath=str(path),merge_vertices=False,import_pack_images=True)
    camera=bpy.data.objects.new("Camera",bpy.data.cameras.new("Camera"))
    scene.collection.objects.link(camera)
    scene.camera=camera
    camera.data.type="ORTHO"
    camera.data.ortho_scale=.84
    scene.render.engine="CYCLES"
    scene.cycles.device="CPU"
    scene.cycles.samples=config.samples
    scene.cycles.max_bounces=3
    scene.cycles.use_denoising=True
    scene.render.resolution_percentage=100
    scene.render.resolution_x=config.size
    scene.render.resolution_y=round(config.size*1.17)
    scene.render.image_settings.file_format="PNG"
    scene.render.image_settings.color_mode="RGB"
    scene.render.use_persistent_data=True
    scene.view_settings.view_transform="AgX"
    scene.view_settings.look="AgX - Medium High Contrast"
    scene.view_settings.exposure=-.6
    source, sky=world(scene,False)
    sun,bounce,fill,rim=[lamp(scene,k) for k in ("Window","Bounce","Fill","Rim")]
    dest=REVIEW/"Checks"/config.label
    dest.mkdir(parents=True,exist_ok=True)
    target=Vector((0.,.425,2.557))
    for state in config.states:
        blue = state=="drowned"
        power,s,b,f,r=LIGHTS[state]
        source.image=bpy.data.images.load(str(HDR/(state+".hdr")))
        sky.inputs["Strength"].default_value=power
        orient(sun,(-40,-17,-30),s,4.)
        orient(bounce,(-.46,-.19,-1),b,50.)
        for angle in config.angles:
            yaw=radians(angle)
            def ray(elev,az):
                a=yaw+radians(az)
                e=radians(elev)
                return sin(a)*cos(e),cos(a)*cos(e),sin(e)
            orient(fill,ray(-23,19) if blue else ray(-31,24),f,24.)
            orient(rim,ray(-15,140) if blue else ray(-22,151),r,15.)
            camera.location=target+Vector((-sin(yaw),-cos(yaw),sin(radians(config.pitch))))*4.
            camera.rotation_euler=(target-camera.location).to_track_quat("-Z","Y").to_euler()
            path=dest/(state+"-"+str(angle)+".png")
            scene.render.filepath=str(path)
            bpy.ops.render.render(write_still=True)
            print("PILOT_OK",path,flush=True)


ap=argparse.ArgumentParser()
ap.add_argument("--label",default="Head")
ap.add_argument("--angles",nargs="+",type=int,default=[0,45,90,-45,-90])
ap.add_argument("--states",nargs="+",choices=tuple(LIGHTS),default=["gilded"])
ap.add_argument("--size",type=int,default=580)
ap.add_argument("--pitch",type=int,default=0)
ap.add_argument("--samples",type=int,default=6)
args=ap.parse_args(sys.argv[sys.argv.index("--")+1:])
if Path(args.label).name!=args.label or args.label in ("",".",".."):
    ap.error("Choose one review subdirectory")
look(args)
