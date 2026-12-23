"""Measure projected aperture area in the three game-facing cameras.

Run using the shared Blender queue. Each ray is cast into the full animated
pilot, boat and rigging, including the lens and rolled cloth.
"""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import sys

import bpy

sys.path.insert(0,str(Path(__file__).resolve().parent))
from paths import PROJECT,REVIEW,asset
sys.path.insert(0,str(PROJECT/"Tools/Foundry/Mask"))
import apertures
from probe import game_camera


def samples(cfg, dense):
    for clip, metadata in cfg["clips"].items():
        if clip in ("death", "executed"):
            continue
        end=round(metadata["duration"]*60)
        ticks=set(round(end*i/4) for i in range(5))
        if "contact" in metadata:
            hit=round(metadata["contact"]*60)
            finish=round(metadata["activeEnd"]*60)
            ticks.update(range(18,hit+1,1 if dense else 6))
            ticks.update([hit,hit-6,(hit+finish)//2,finish])
        yield clip,sorted(ticks)


def ports(body):
    indices = {i for i,m in enumerate(body.data.materials) if m.name.split('.')[0]=='amber'}
    assert indices
    head=body.vertex_groups['head'].index
    eyes = {"right":[],"left":[]}
    for f in body.data.polygons:
        if f.material_index not in indices:
            continue
        vertices=tuple(f.vertices)
        assert len(vertices)==3
        v=body.data.vertices[vertices[0]]
        assert any(g.group==head and g.weight>.999 for g in v.groups)
        side="right" if (body.matrix_world@v.co).x<0 else "left"
        eyes[side].append(vertices)
    assert min(map(len,eyes.values()))>50
    return eyes


def measure(cfg):
    src=asset(cfg.study)
    meta=json.loads(src.with_suffix('.json').read_text(encoding='utf8'))
    digest=sha256(src.read_bytes()).hexdigest()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.render.fps=60
    bpy.ops.import_scene.gltf(filepath=str(src),merge_vertices=False,import_pack_images=False)
    assert digest==sha256(src.read_bytes()).hexdigest()
    rig=next(o for o in scene.objects if o.type=='ARMATURE')
    body=next(o for o in scene.objects if o.type=='MESH' and
              any(m.name.split('.')[0]=='amber' for m in o.data.materials))
    eyes=ports(body)
    rig.animation_data_create()
    rig.animation_data.use_nla=False
    angles=[-25,0,25]
    readings={}
    apertures.game_camera=lambda yaw:game_camera(yaw,cfg.distance)
    for name,ticks in samples(meta,cfg.dense):
        rig.animation_data.action=None
        for bone in rig.pose.bones:
            bone.matrix_basis.identity()
        action=next((a for a in bpy.data.actions if a.name==name),None)
        if action is None:
            action=next(a for a in bpy.data.actions if a.name.startswith(name+'_'))
        rig.animation_data.action=action
        if action.slots:
            rig.animation_data.action_slot=action.slots[0]
        for tick in ticks:
            scene.frame_set(tick)
            readings[f'{name}-{tick}']=apertures.inspect(body,eyes,angles)
        print('PORTS_OK',name,len(ticks),flush=True)
    summary={}
    for angle in angles:
        records=[(data['visible_px2'],label,side)
                 for label,views in readings.items() for side,data in views[angle].items()]
        minimum=min(records)
        pair={k:sum(a['visible_px2'] for a in v[angle].values()) for k,v in readings.items()}
        gate=[r for r in records if r[1].startswith(('sounder_port','sounder_starboard'))
              and 18<=int(r[1].split('-')[-1])<=75]
        result=dict(minimum_eye_area=minimum,minimum_gate_eye_area=min(gate),
                    minimum_pair_area=min(pair.values()),
                    both_ports_hidden=[label for label,area in pair.items() if area<1.])
        summary[angle]=result
        print('PORTS_OK',angle,result,flush=True)
    assert sha256(src.read_bytes()).hexdigest()==digest,"Model changed during inspection"
    return dict(model_sha256=digest,range_m=cfg.distance,resolution=[1920,1080],dense=cfg.dense,
                poses=len(readings),cameras=len(angles)*len(readings),angles=angles,
                triangles={k:len(v) for k,v in eyes.items()},summary=summary,readings=readings)


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--study',action='store_true')
    ap.add_argument('--distance',type=int,choices=(4,8,12),default=4)
    ap.add_argument('--dense',action='store_true')
    args=ap.parse_args(sys.argv[sys.argv.index('--')+1:])
    result=measure(args)
    prefix='study-' if args.study else ''
    REVIEW.mkdir(parents=True,exist_ok=True)
    path=REVIEW/f'{prefix}eyes-{args.distance}m.json'
    path.write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
    print('PORTS_OK',result['poses'],result['cameras'],flush=True)
