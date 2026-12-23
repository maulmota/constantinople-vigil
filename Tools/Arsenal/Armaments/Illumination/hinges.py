"""Sample the book's independent cover, clear pane and illuminated leaf from the GLB."""
from hashlib import sha256
from pathlib import Path
import argparse
import json
import numpy as np
from scipy.spatial.transform import Rotation,Slerp
from folios import Model,HERE,PROJECT,STAGE


def samplers(source,clip):
    clock=0.
    tracks={}
    for channel in clip['channels']:
        sampler=clip['samplers'][channel['sampler']]
        times=source.read(sampler['input']).reshape(-1).astype(float)
        clock=max(clock,times[-1])
        key=source.g['nodes'][channel['target']['node']]['name']
        if not key.startswith(('V_P_folio','V_P_cover','V_P_glass')):
            continue
        assert sampler.get('interpolation','LINEAR')=='LINEAR'
        tracks[(key[4:],channel['target']['path'])]=(times,source.read(sampler['output']).astype(float))
    ticks=np.arange(round(clock*60)+1)
    return ticks/60.,tracks


def sample(times,key,tracks,default):
    if key not in tracks:
        return np.broadcast_to(default,(len(times),len(default)))
    t,q=tracks[key]
    if len(t)<2:
        return np.broadcast_to(q[0],(len(times),q.shape[1]))
    if key[1]=='rotation':
        return Slerp(t,Rotation.from_quat(q))(np.clip(times,t[0],t[-1])).as_quat()
    return np.column_stack([np.interp(times,t,q[:,i]) for i in range(q.shape[1])])


def motion(config,tracks,times):
    local={}
    for name in ('coverL','coverR','glassL','glassR','folioL','folioR'):
        prop=config[name]
        at=sample(times,(name,'translation'),tracks,prop['offset'])
        rot=sample(times,(name,'rotation'),tracks,prop['rotation'])
        size=sample(times,(name,'scale'),tracks,prop['scale'])
        mat=np.broadcast_to(np.eye(4),(len(times),4,4)).copy()
        mat[:,:3,:3]=Rotation.from_quat(rot).as_matrix()*size[:,None,:]
        mat[:,:3,3]=at
        assert np.isfinite(mat).all() and np.min(np.linalg.det(mat[:,:3,:3]))>.001
        local[name]=mat
    return local


def transform(q,p):
    return p@np.swapaxes(q[:,:3,:3],1,2)+q[:,None,:3,3]


def collect(root):
    parts={}
    for key in ('coverL','coverR','glassL','glassR','folioL','folioR'):
        model=Model(root/(key+'.glb'))
        parts[key]=np.concatenate([model.surface(name)[0]['POSITION'] for name in model.meshes])
    return parts


def measure(local,parts):
    records={}
    for side,s in [('L',1),('R',-1)]:
        case=local['cover'+side]
        glass=local['glass'+side]
        leaf=local['folio'+side]
        pane=parts['glass'+side]
        plate=parts['folio'+side]
        sheet=parts['cover'+side]
        # All three hinge axes run parallel to glTF +Z. Express the pane in
        # the two opposing local frames. A conservative flat support plane on
        # the interior of each board excludes only hinges and perimeter studs.
        interior=sheet[(sheet[:,0]*s>.03)&(sheet[:,0]*s<.199)&(abs(sheet[:,2])<.135)]
        support=plate[(plate[:,0]*s>.015)&(plate[:,0]*s<.204)]
        upper=transform(np.linalg.inv(leaf)@glass,pane)
        lower=transform(glass,pane)
        angle=lambda frame: np.degrees(np.arctan2(s*frame[:,1,0],frame[:,0,0]))
        record={
            'glass_to_cover_mm':(np.min(lower[:,:,1],axis=1)-np.max(interior[:,1]))*1000.,
            'glass_to_illumination_mm':(np.min(support[:,1])-np.max(upper[:,:,1],axis=1))*1000.,
            'cover_to_glass_deg':angle(glass),
            'glass_to_folio_deg':angle(leaf)-angle(glass),
            'spine_to_folio_mm':np.min(s*transform(case@leaf,plate)[:,:,0],axis=1)*1000.,
            'spine_to_glass_mm':np.min(s*transform(case@glass,pane)[:,:,0],axis=1)*1000.,
        }
        records[side]={k:{'min':round(float(v.min()),4),'max':round(float(v.max()),4),
                          'worst_tick':int(v.argmin())} for k,v in record.items()}
    return records


def inspect(src,bind):
    frames=json.loads((src/'grips.json').read_text(encoding='utf8'))
    parts=collect(src)
    if bind:
        clips=[('bind',np.array([0.]),{})]
        digest=None
    else:
        f=src/'clips.glb'
        source=Model(f)
        digest=sha256(f.read_bytes()).hexdigest()
        clips=[(clip['name'],*samplers(source,clip)) for clip in source.g['animations']]
    results={}
    fail=[]
    for name,t,channels in clips:
        data=measure(motion(frames,channels,t),parts)
        for side,readings in data.items():
            for value,item in readings.items():
                if item['min']<-.001:
                    fail.append((name,side,value,item))
        results[name]={'ticks':len(t),'active_hinge_channels':len(channels),'readings':data}
    worst={}
    for name,info in results.items():
        for side,readings in info['readings'].items():
            for key,item in readings.items():
                if key not in worst or worst[key]['min']>item['min']:
                    worst[key]={'min':item['min'],'clip':name,'side':side,'tick':item['worst_tick']}
    total=sum(x['ticks'] for x in results.values())
    print('Clips',len(results),'samples',total)
    print('Minimum clearances',worst)
    if fail:
        print('Possible contact',fail[:8])
    if not bind:
        assert digest==sha256(f.read_bytes()).hexdigest()
    return dict(clip_sha256=digest,poses=total,clips=results,worst=worst,attention=fail)


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    default=HERE.parent/'Arsenal/out' if HERE==STAGE/'Illumination' else PROJECT/'Tools/Arsenal/out'
    ap.add_argument('--root',type=Path,default=default)
    ap.add_argument('--bind',action='store_true')
    ap.add_argument('--review',action='store_true')
    args=ap.parse_args()
    result=inspect(args.root/'kandelaptes_codex',args.bind)
    if not args.review:
        assert not result['attention']
        if not args.bind:
            assert all(k in result['clips'] for k in ('folio_check','palimpsest'))
            assert any(r['active_hinge_channels'] for r in result['clips'].values())
            out=STAGE/'Illumination/Checks'
            out.mkdir(parents=True,exist_ok=True)
            (out/'hinges.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
