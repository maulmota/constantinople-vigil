"""Project the real skinned Sounder signals at the game's open-ground lock-on.

Read-only. The checked object is the GLB, so the test does not use the motion
generator's key lists. A 60 Hz sweep covers both approaches to the paired gate.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

import numpy as np

from paths import PROJECT,REVIEW,asset
sys.path.insert(0,str(PROJECT/"Tools/Portraits"))
from portrait_gltf import Model
from verify import sample_pose


def project(p, bearing, distance):
    """Open ground, 56 degrees vertically. Axes are glTF X right, Y up, Z front."""
    sa, ca = np.sin(np.radians(bearing)), np.cos(np.radians(bearing))
    def pos(x,y,z):
        return np.array([x*ca-z*sa,y,x*sa+z*ca])
    eye = pos(.50,1.64+5.2*np.sin(.06),distance+5.2*np.cos(.06))
    aim = pos(.45,2.12-6.*np.sin(.06),distance-6.*np.cos(.06))
    front = aim-eye
    front /= np.linalg.norm(front)
    right = np.cross(front,[0.,1.,0.])
    right /= np.linalg.norm(right)
    up = np.cross(right,front)
    q = (p-eye)@np.array([right,up,front]).T
    assert q[...,2].min()>0.
    return q[...,:2]/q[...,2:]*(540./np.tan(np.radians(28.)))


def sample(base,sockets,action,frames,duration):
    turns = sample_pose(base,base,action,frames/(60.*duration))
    q = -base.bind.reshape(-1,4,4)[:,3,:3]
    def track(key,bone_origin=False):
        sock = sockets[key]
        joint = base.joints.index(sock['bone'])
        point = q[joint].copy()
        if not bone_origin:
            point += sock['offset']
        return turns[:,joint,:3,:3]@point+turns[:,joint,:3,3]
    data = {}
    for side in ('L','R'):
        data[side] = {
            'blade': track('blade'+side),
            'centre': np.mean([track(k+side) for k in ('blade','heel','top','ridge')],axis=0),
            'flag': track('vane'+side),
            'axle': track('vane'+side,True),
        }
    return data


def measurements(study):
    path = asset(study)
    model = Model(path)
    digest = sha256(path.read_bytes()).hexdigest()
    cfg = json.loads(path.with_suffix('.json').read_text(encoding='utf8'))
    clips = cfg['clips']
    readings = {}
    for action in model.g["animations"]:
        clip = action['name']
        if not clip.startswith(('sounder_port','sounder_starboard')):
            continue
        frames = np.arange(18,round(60*clips[clip]['contact'])+1)
        tracks = sample(model,cfg['sockets'],action,frames,clips[clip]['duration'])
        safe,low = ('L','R') if clip.startswith('sounder_port') else ('R','L')
        side = 1 if safe=='L' else -1
        ranges = {}
        for dist in (4,8,12):
            for yaw in (-25,0,25):
                def geometry(which,key):
                    return project(tracks[which][key],yaw,dist)
                def margin(key):
                    return (geometry(safe,key)-geometry(low,key))[:,1]
                def stats(v):
                    return dict(low=round(float(v.min()),2),low_tick=int(frames[v.argmin()]),
                                at_tell=round(float(v[0]),2),at_strike=round(float(v[-1]),2),
                                reversed=[int(k) for k in frames[v<=0.]])
                open_spar=side*(geometry(safe,'flag')-geometry(safe,'axle'))[:,0]
                by_hinge=geometry(safe,'flag')[:,1]-geometry(safe,'axle')[:,1]
                ranges[f'{dist}m_{yaw}deg'] = {
                    'safe_blade_tip_above_other_px': stats(margin('blade')),
                    'safe_blade_centre_above_other_px': stats(margin('centre')),
                    'safe_signal_above_other_px': stats(margin('flag')),
                    'safe_signal_outboard_px': stats(open_spar),
                    'safe_signal_above_axle_px': stats(by_hinge),
                }
        readings[clip]=ranges
        print(clip, len(frames), 'poses',flush=True)
        for stat in ranges['4m_0deg']:
            worst = min((values[stat]["low"],k,values[stat]["low_tick"]) for k,values in ranges.items())
            print(' ',stat,'front',ranges['4m_0deg'][stat]['at_tell'],ranges['4m_0deg'][stat]['at_strike'],'worst',worst)
    assert len(readings)==4
    assert digest == sha256(path.read_bytes()).hexdigest()
    return dict(model_sha256=digest,resolution=[1920,1080],fov_y=56,
                first_tick=18,coverage='Each 60 Hz tick from 300 ms to contact',clips=readings)


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--study',action='store_true')
    args=ap.parse_args()
    result=measurements(args.study)
    REVIEW.mkdir(parents=True,exist_ok=True)
    output=REVIEW/('study-signals.json' if args.study else 'signals.json')
    output.write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
