"""Runs inside a scratch Unreal project. Samples Epic's template captures.

The clips ship with the engine under the Unreal licence, for use in Unreal
projects. Export plain bone transforms at 60 Hz, never the source assets.
"""
import json
import os
import unreal

OUT=os.environ['VIGIL_MANNY_OUT']
BONES=['root','pelvis','spine_01','spine_02','spine_03','spine_04','spine_05','neck_01','neck_02','head',
       'clavicle_l','upperarm_l','lowerarm_l','hand_l','middle_01_l','clavicle_r','upperarm_r','lowerarm_r','hand_r','middle_01_r',
       'thigh_l','calf_l','foot_l','ball_l','thigh_r','calf_r','foot_r','ball_r']
reg=unreal.AssetRegistryHelpers.get_asset_registry()
reg.scan_paths_synchronous(['/Game'],True)
P=unreal.AnimPoseExtensions
S=unreal.AnimPoseSpaces.WORLD
made=0
for data in reg.get_assets_by_path('/Game/Characters',recursive=True):
    if str(data.asset_class_path.asset_name)!='AnimSequence':continue
    seq=data.get_asset()
    name=str(data.asset_name)
    seconds=seq.get_play_length()
    n=int(round(seconds*60))+1
    opt=unreal.AnimPoseEvaluationOptions()
    names=None
    rows=[]
    for i in range(n):
        pose=P.get_anim_pose_at_time(seq,min(seconds,i/60.),opt)
        if names is None:
            have=[str(b) for b in P.get_bone_names(pose)]
            names=[b for b in BONES if b in have]
            ref=[P.get_ref_bone_pose(pose,b,S) for b in names]
        row=[]
        for b in names:
            x=P.get_bone_pose(pose,b,S)
            t,q=x.translation,x.rotation
            row+=[round(v,5) for v in (t.x,t.y,t.z,q.x,q.y,q.z,q.w)]
        rows.append(row)
    bind=[]
    for x in ref:
        t,q=x.translation,x.rotation
        bind+=[round(v,5) for v in (t.x,t.y,t.z,q.x,q.y,q.z,q.w)]
    with open(os.path.join(OUT,name+'.json'),'w') as f:
        json.dump(dict(name=name,seconds=seconds,bones=names,bind=bind,frames=rows),f,separators=(',',':'))
    made+=1
    unreal.log('VIGIL MANNY %s %.2f %d'%(name,seconds,n))
unreal.log('VIGIL MANNY DONE %d'%made)
