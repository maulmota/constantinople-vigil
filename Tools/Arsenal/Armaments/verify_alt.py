"""Regression checks run from the exported bundle, never the authoring poses."""
from measure_alt import *

def sample_item(clip,tracks,key,path,t):
    raw=tracks[(prop_bone(key),path)]
    return sample(*raw,np.array(t),path=='rotation')

def regression(weapon):
    directory=folder(weapon)
    source=Reader(directory/'clips.glb')
    marks=read(directory/'clips.json')['clips']
    spec=read(directory/'grips.json')
    assert set(marks)==set(source.anims)
    mandatory={'idle','idle_combat','walk_f','run_f','sprint','guard','charge','perfect_guard',
               'guard_hit','guard_break','dodge','dodge_l','dodge_r','dodge_b','execute',
               'hit_light_f','hit_heavy_f','death_back','down','rise','revive','staggered'}
    assert mandatory<=set(marks),mandatory-set(marks)
    scores=report(weapon,quiet=True)
    geometry={}
    for k,s in spec.items():
        if not isinstance(s,dict) or 'bone' not in s:continue
        assert source.parent[prop_bone(k)]==s['bone']
        mesh=Reader(directory/(k+'.glb'))
        geometry[k]=sum(len(f) for _,_,f,_ in mesh.meshes())
        assert geometry[k]>0
    for i in range(1,4):
        assert spec['arm_'+str(i)]['grade']==i
    for key,s in scores.items():
        assert s['lowest']>=0,(key,s['lowest'])
        assert s['primary_mm']<.002
        assert s.get('support_mm',0)<1.,(key,s['support_mm'])
        for (_,p),(t,v) in source.tracks(key).items():
            assert np.all(np.diff(t)>0) and np.isfinite(v).all(),key
            if p=='rotation':assert abs(norm(v)-1.).max()<1.e-5,key
            if p=='scale':assert v.min()>0.,key
    summary=dict(parts=len(geometry),triangles=sum(geometry.values()),clips=len(marks),
                 measured_primary_mm=max(a['primary_mm'] for a in scores.values()),
                 measured_support_mm=max(a.get('support_mm',0.) for a in scores.values()),
                 minimum_anchor_y=min(v['lowest'] for v in scores.values()),
                 bytes=(directory/'clips.glb').stat().st_size,sha256=digest(directory/'clips.glb'))
    for key,mark in details(weapon):
        for field in ('contact','activeEnd','duration'):
            assert abs(marks[key][field]-mark[field])<1e-7,(key,field)
        w=mark['contact']
        a=mark['activeEnd']
        r=mark['duration']-a
        tracks=source.tracks(key)
        data=scores[key]
        p=data['contact']
        if key in ('mattock_1','mattock_2','mattock_3'):
            i=int(key[-1])-1
            lo=[-63.,72.5,-78.][i]
            distance=[1.75,1.78,1.84][i]
            yaw_error=abs(np.linspace(lo,-lo,len(data['yaw']))-data['yaw']).max()
            error=abs(np.array(data['extents_m'])-distance).max()
            assert yaw_error<.20 and error<.011,(key,yaw_error,error)
            summary[key]=dict(yaw_error_degrees=round(float(yaw_error),5),reach_error_mm=round(float(error*1000),3))
        if key=='mattock_heavy':
            assert np.allclose(p['weaponTip'],[0,0,1.65],atol=.003)
            assert np.allclose(data['active'][1],p['weaponTip'],atol=.0002)
            summary['ground_tip']=p['weaponTip']
        if key.startswith(('bolt_','pinning_roll','quarrel')):
            assert np.allclose(p['muzzle'],[-.083,1.37,.90],atol=.001)
            assert max(data['stringL_mm'],data['stringR_mm'])<.65
            local=sample_item(key,tracks,'serving','translation',[0,w,a,a+r*.5,a+r])
            assert np.allclose(local[:,2],[bow.NOCK_IN,bow.NOCK_OUT,bow.NOCK_OUT,bow.NOCK_IN,bow.NOCK_IN],atol=.00005)
            q=sample_item(key,tracks,'lever','rotation',[0,w,a+r*.5,a+r])
            angle=np.degrees(Rotation.from_quat(q).magnitude())
            assert np.allclose(angle,[0,0,bow.LEVER_ANGLE,0],atol=.012)
            scale=sample_item(key,tracks,'bolt','scale',[0,w,a+.5*r,a+.68*r,a+r])
            assert np.allclose(scale[:,0],[1.,.00001,.00001,1.,1.],atol=.0002)
            summary['muzzle']=p['muzzle']
        if key.startswith(('glyph_','palimpsest')):
            assert np.allclose(p['muzzle'],[-.085,1.30,.62],atol=.001)
            assert data['nearest_ink_mm']<2.,(key,data['nearest_ink_mm'])
            summary['fingertip']=p['muzzle']
        if weapon=='codex':
            for side in ('R','L'):
                alpha=[np.degrees(Rotation.from_quat(tracks[(prop_bone(k+side),'rotation')][1]).magnitude())
                       for k in ('cover','glass','folio')]
                for candidate in [alpha[1],alpha[2]-alpha[1]]:
                    assert candidate.min()>=2.998,(key,side,candidate.min())
    if weapon=='codex':
        for key,part,limit in [('charge','folioR',22.),('folio_check','coverR',60.)]:
            vals=source.tracks(key)[(prop_bone(part),'rotation')][1]
            assert np.degrees(Rotation.from_quat(vals).magnitude()).max()>limit
    return summary

if __name__=='__main__':
    result={}
    for weapon in HELD:
        print(weapon,flush=True)
        result[weapon]=regression(weapon)
        print(result[weapon],flush=True)
    write(CHECK/'quality.json',result)
