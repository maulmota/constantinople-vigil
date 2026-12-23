"""Martim's existing hand closes around the same shield handle throughout.
The shield rides forward over the lifted knee in a three-clip overlay.
"""
from verify_spear import *
from posing import angle
from proof import PORTRAITS
FIT=ROOT/'Fit'
ROD=original_props(ID)['secondary']
YOKE=qmat(ROD['rotation'])
GRIP=np.asarray(ROD['offset'])
JOINT='hand_l'
CHARGE=(16.,12.,.245,.365,.782,.950)
MOVES_TO_FIT={'thrust_1':(9.5,6.5,.036,.128,.34,.481),'heavy':CHARGE,'heavy_close':CHARGE}
LOCK='85b9c43692f956f15d728aaaeac4e652ab2e77cc98b4749a80dc379179c7feb4'

def channels(key):
    pitch,yaw,begin,rise,settle,end=MOVES_TO_FIT[key]
    # Keep the original keys, including nonuniform sampling through a lunge.
    t,q=MOVES.tracks(key)[JOINT,'rotation']
    t=t.astype(float)
    times=np.linspace(begin,end,1+int(np.ceil((end-begin)*240.)))
    times=times[np.min(abs(times[:,None]-t),axis=1)>.00008]
    s=np.unique(np.r_[times,t]).astype('f4').astype(float)
    amount=ramp(s,begin,rise)*(1.-ramp(s,settle,end))
    arc=rx(-amount*pitch)@ry(amount*yaw)
    wrist=qmat(sample(t,q,s,True))
    result=wrist@YOKE@arc@YOKE.T
    values=qtrack(result).astype('f4').astype(float)
    assert len(values)==len(s)
    return [dict(joint=JOINT,path='rotation',times=s.tolist(),values=values.tolist())]

def apply(d,overlay):
    for ch in overlay:
        assert ch['joint']==JOINT and ch['path']=='rotation'
        d.loc[JOINT]=qmat(sample(np.array(ch['times']),np.array(ch['values']),d.t,True))
    d.fk()
    return d

def measure(c,axes,points):
    # Include all wood, hide, wrapped lacing and space for a 5 mm stand-off.
    # The lower half of the shield has no central handle or grip cavity.
    q=(points-c[:,None])@axes
    radius=norm(q[:,:,:2])
    return np.minimum(.430-radius,q[:,:,2]+.009)

def shell_tests():
    for name,a,f,m in Reader(model_path(ID,'shield')).meshes():
        p=a['POSITION']
        r=norm(p[:,:2])
        assert r.max()<.426
        if np.any(r>.155):assert p[r>.155,2].min()>-.004

def skin_sources():
    face=PORTRAITS/ID/'face.glb'
    hidden=set(read(face.with_suffix('.json'))['hide']) if face.exists() else set()
    for source in [HERO,Reader(OUT/ID/'dress.glb')]+([Reader(face)] if face.exists() else []):
        for name,a,f,_ in source.meshes():
            if source is HERO and name in hidden:continue
            if name in ('Hands','Nails','Cornea') or name.endswith('Hands') or name.endswith('Nails'):continue
            yield name,a,f

def rigid_sources():
    for name,b in source_gear().items():
        if not isinstance(b,dict) or b.get('slot') not in (1,2,3,4,5):continue
        m=Reader(OUT/ID/b.get('file',name+'.glb'))
        for _,a,f,_ in m.meshes():
            p=(a['POSITION']*b.get('scale',[1]*3))@qmat(b['rotation']).T+b['offset']
            yield name,b['bone'],p

def verify(key,patch,step=120.):
    grid=timing(key)[1]
    m=CLIPS[key]
    t=np.unique(np.r_[np.linspace(0.,m['duration'],1+int(np.ceil(step*m['duration']))),grid])
    src=Doll(ID,t).read(MOVES,key)
    d=apply(Doll(ID,t).read(MOVES,key),patch)
    a=d.world[JOINT]@YOKE
    c=d.socket(JOINT,GRIP)
    ac=src.world[JOINT]@YOKE
    cc=src.socket(JOINT,GRIP)
    movement=norm(c-cc)
    angle_error=np.degrees(Rotation.from_matrix(a@tr(ac)).magnitude())
    # A wrist turn carries the bar and all five fingers together. Their
    # relative transforms and the complete weapon arm must be invariant.
    for joint in src.pos:
        if joint.endswith('_l') and joint.split('_')[0] in ('index','middle','ring','pinky','thumb'):
            assert norm((src.pos[joint]-cc)[:,None]@ac-(d.pos[joint]-c)[:,None]@a).max()<1.e-6
        else:
            assert np.array_equal(d.pos[joint],src.pos[joint]),joint
            if joint!=JOINT:assert np.array_equal(d.world[joint],src.world[joint]),joint
    palm=d.b['middle_01_l']-d.b['hand_l']
    bend=angle(mv(d.world[JOINT],palm),d.pos[JOINT]-d.pos['lowerarm_l'])
    before=angle(mv(src.world[JOINT],palm),src.pos[JOINT]-src.pos['lowerarm_l'])
    assert max(bend)<=max(before)+.1 and max(bend-before)<5.,(key,max(bend),max(before))
    delta={}
    minimum=[]
    count=0
    bad={}
    for name,attrs,faces in skin_sources():
        tests=[]
        for i in range(0,len(t),15):
            idx=np.arange(i,min(i+15,len(t)))
            P=body_skin(d,attrs,idx)
            old=measure(cc[idx],ac[idx],P)
            new=measure(c[idx],a[idx],P)
            count+=new.size
            tests.append((old.max(1),new.max(1)))
        initial=np.concatenate([s[0] for s in tests]);now=np.concatenate([s[1] for s in tests])
        affected=t[initial>0.]
        minimum.append((-now.max(),name))
        if len(affected) or now.max()>-.07:
            delta[name]={'priorDepthMm':round(float(initial.max()*1000.),3),
                         'currentGapMm':round(float(-now.max()*1000.),3),
                         'priorFrames':len(affected)}
        if now.max()>0.:bad[name]=round(float(now.max()*1000.),3)
    for name,joint,p in rigid_sources():
        pts=d.pos[joint][:,None]+p[None]@tr(d.world[joint])
        old=measure(cc,ac,pts)
        new=measure(c,a,pts)
        count+=new.size
        minimum.append((-new.max(),name))
        if old.max()>-.045 or new.max()>-.045:
            delta[name]={'priorDepthMm':round(float(old.max()*1000.),3),
                         'currentGapMm':round(float(-new.max()*1000.),3)}
        if new.max()>0.:bad[name]=round(float(new.max()*1000.),3)
    print(key,len(t),'frames, closest',min(minimum),'shift mm',round(float(movement.max()*1000.),2),'errors',bad,flush=True)
    return dict(samples=len(t),verticesChecked=int(count),maxTravelMm=round(float(movement.max()*1000.),5),
                maxDegrees=round(float(angle_error.max()),5),maxBendChange=round(float(max(bend-before)),5),
                priorMaxBendDegrees=round(float(max(before)),4),maxBendDegrees=round(float(max(bend)),4),
                maxRelativeFingerErrorMm=0.,surfaceDelta=delta,issues=bad)

def main():
    assert digest(TARGET/'moves.glb')==LOCK
    shell_tests()
    changes={k:channels(k) for k in MOVES_TO_FIT}
    tests={k:verify(k,v) for k,v in changes.items()}
    write(FIT/'review.json',tests)
    if any(x['issues'] for x in tests.values()):raise RuntimeError('Check overlaps')
    write(FIT/'martim.json',dict(clips=changes))
    print(digest(FIT/'martim.json'))
if __name__=='__main__':main()
