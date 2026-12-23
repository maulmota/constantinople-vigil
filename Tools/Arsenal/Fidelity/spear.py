"""Martim's long spear. Retain the original upper-body and shield keys
around an axial slide and an articulated right arm on the sweep.
All lengths and offsets are in glTF metres. +Z is forward. +Y is up.
"""
import os,sys,tempfile
from pathlib import Path
sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parent
PROJECT=next(d for d in ROOT.parents if (d/'Tools/Arsenal/rigio.py').is_file())
ARS=PROJECT/'Tools/Arsenal'
if ROOT not in (PROJECT/'Saved/Next/Fidelity/Arsenal',ARS/'Fidelity'):
    raise RuntimeError('Unknown spear study location')
def private_io(event,args):
    if event=='open' and args[2]&(os.O_WRONLY|os.O_RDWR|os.O_APPEND|os.O_CREAT|os.O_TRUNC):
        destinations=(args[0],)
    elif event in ('os.rename','os.remove','os.mkdir','os.rmdir'):
        destinations=args[:2] if event=='os.rename' else args[:1]
    else:return
    for p in destinations:
        if not isinstance(p,int) and not Path(os.fsdecode(p)).resolve().is_relative_to(ROOT):
            raise RuntimeError('Outside spear output location '+str(p))
if __name__=='__main__':
    sys.addaudithook(private_io)
    tempfile.tempdir=str(ROOT)
sys.path.insert(0,str(ARS))
from rigio import *
from posing import Doll, mix, mix_rot, ramp, project, smooth_keys, sample
from proof import Inspection, get_clip
from weapons import original_props
import numpy as np
from scipy.spatial.transform import Rotation

TARGET=ROOT/'out/martim'
QA=ROOT/'checks'
ID='martim'
HERO=rig(ID)
BASE=manifest(ID)
SOCKETS=BASE['sockets']
HAND=np.array(SOCKETS['handR']['offset'])
AXIS=unit(np.asarray(SOCKETS['weaponTip']['offset'])-SOCKETS['weaponBase']['offset'])
HEEL=-.860
TIP=1.740
EXTEND=TIP-1.34
LENGTH=TIP-HEEL
SWING=2.112
REST_SLIDE=.334
PROP='V_P_primary'
# Number of active ticks and desired horizontal radius.
MARK={'thrust_1':(5,2.7),'thrust_2':(5,2.8),'guard_thrust':(5,2.7),
      'heavy':(7,3.2),'execute':(7,3.2),'sweep_3':(7,2.7)}
SHORT=('thrust_1_close','thrust_2_close','execute_close')
TIGHT=('guard_thrust_close','heavy_close')
RIGHT=('clavicle_r','upperarm_r','lowerarm_r','hand_r')

def source_gear():
    # The old weapon and the grip collars use the same orientation.
    spec=outfit(ID)
    primary=original_props(ID)['primary']
    primary['file']='spear.glb'
    spec['primary']=primary
    spec['sockets']=dict(weaponTip=socket('hand_r',HAND+AXIS*TIP),
                         weaponBase=socket('hand_r',HAND+AXIS*HEEL))
    return spec

def wood():
    """Extend only the straight grain. Preserve the forged sockets and scale."""
    for i in range(4):
        old=model_path(ID,'spear') if not i else OUT/ID/f'arm_{i}.glb'
        m=Reader(old)
        stage=Inspection()
        for name,a,f,mat in m.meshes():
            color=a.get('COLOR_0',np.ones_like(a['POSITION']))
            p=a['POSITION'].astype(float)
            n=a['NORMAL'].astype(float)
            # The old wood extends from -.86 to +1.101. The decorated
            # ferrule begins at +.975 and the end binding stops at -.822.
            if name=='Watch shaft':
                core=(p[:,1]>-.69901)&(p[:,1]<.97501)
                stretch=1.+EXTEND/(.975+.699)
                n[core,1]/=stretch
                p[:,1]+=EXTEND*np.clip((p[:,1]+.699)/1.674,0.,1.)
            else:
                p[p[:,1]>.0,1]+=EXTEND
            material=stage.transfer(m,mat)
            stage.writer.mesh(name,material,p,unit(n),a['TEXCOORD_0'],color,f)
        stage.writer.save(TARGET/old.name)
    write(TARGET/'grips.json',source_gear())

def swivel(y,z):
    """Shortest rigid rotation. Never change the length of a bone."""
    a=unit(y);b=unit(z)
    c=np.cross(a,b)
    cosine=np.clip(np.sum(a*b,-1),-1.,1.)
    assert np.min(cosine)>-.998
    return Rotation.from_rotvec(unit(c)*np.arccos(cosine)[:,None]).as_matrix()

def aim(wrist,hand,target):
    # The opening in the fist lies offset from the wrist axis. Compute the
    # exact length from that opening, then aim the wrist-to-steel vector.
    line=target-wrist
    lateral=HAND-AXIS*(AXIS@HAND)
    length=np.sqrt(norm(line)**2-lateral@lateral)-AXIS@HAND
    beam=HAND+AXIS*length[:,None]
    turn=swivel(mv(hand,beam),line)
    new=turn@hand
    assert norm(mv(new,beam)-line).max()<1.e-6
    return new,length

def sweep(d,T,u):
    # The wrist runs around a circle centred on the impact. Its other
    # constraint is the shoulder-to-wrist chord, controlled by elbow flex.
    S=d.pos['upperarm_r']
    E=d.pos['lowerarm_r']
    W=d.pos['hand_r']
    local=T-S
    A=smooth_keys(u,list(enumerate([.410,.480,.492,.450,.427,.472,.530])))
    # Centrifugal pull lets the heel feed a final 88 mm through the palm.
    # The wrist can then finish the sweep with the elbow still flexed.
    extension=SWING+.088*(np.maximum(0,u-3.5)/2.5)**2
    R=norm(HAND+AXIS*extension[:,None])
    y=W[:,1]-S[:,1]
    radial=np.sqrt(A**2-y**2)
    rho=norm(local[:,[0,2]])
    cosine=(norm(local)**2+A**2-R*R-2.*y*local[:,1])/(2.*rho*radial)
    assert np.max(abs(cosine))<1.,np.max(abs(cosine))
    theta=np.arctan2(local[:,0],local[:,2])-np.arccos(cosine)
    goal=vec(radial*np.sin(theta),y,radial*np.cos(theta))+S
    basis=swivel(W-S,goal-S)
    # Bend the elbow in the transported plane of the source motion.
    old_upper=mv(basis,E-S)
    old_lower=mv(basis,W-E)
    a=norm(E-S);b=norm(W-E)
    forward=unit(goal-S)
    length=(A*A+a*a-b*b)/(2.*A)
    height=np.sqrt(a*a-length*length)
    new_upper=forward*length[:,None]+unit(project(old_upper,forward))*height[:,None]
    new_lower=goal-S-new_upper
    rotate_top=swivel(old_upper,new_upper)@basis
    rotate_low=swivel(old_lower,new_lower)@basis
    hand=d.world['hand_r'].copy()
    top=d.world['upperarm_r'].copy()
    low=d.world['lowerarm_r'].copy()
    d.bone('upperarm_r',world=rotate_top@top)
    d.bone('lowerarm_r',world=rotate_low@low)
    d.bone('hand_r',world=rotate_low@hand)
    assert norm(d.pos['hand_r']-goal).max()<1.e-6

def timing(key):
    record=BASE['clips'][key.removesuffix('_close')].copy()
    count,_=MARK[key.removesuffix('_close')]
    start=record['contact']
    end=record['activeEnd']
    step=(end-start)/count
    # Include all of the actual rule ticks, including the last active one.
    grid=np.arange(count)*step+start
    return record,grid

def timeline(key,mark,grid):
    # Retain an exact key at every active sample. Unchanged channels
    # use the original source arrays directly in write_clip below.
    t_end=mark['duration']
    times=np.linspace(0.,t_end,int(np.ceil(t_end*180.))+1)
    # The elbow turns fastest in the final sweep interval. Use enough
    # intermediate rotations to stay below 0.1 mm even off the tick grid.
    substeps=36 if key=='sweep_3' else 16
    dense=np.linspace(grid[0],grid[-1],(len(grid)-1)*substeps+1)
    anchors=np.r_[grid,mark['activeEnd'],0.,t_end].astype('f4')
    original=key.removesuffix('_close') if key in TIGHT else key
    donor=get_clip(ID,original)
    keys=np.unique(np.concatenate([s for s,_ in donor.tracks(original).values()]))
    points=np.r_[times,dense,keys[keys<t_end]].astype('f4')
    points=points[np.min(abs(points[:,None]-anchors),1)>.00002]
    return np.unique(np.r_[points,anchors]).astype(float)

def clip(key,t):
    src=get_clip(ID,key)
    return Doll(ID,t).read(src,key)

def changes(key):
    if key in SHORT:return ()
    if key=='idle' or key==TIGHT[0]:return RIGHT
    if key==TIGHT[1]:return ('spine_01','spine_02','spine_03','neck_01','head','clavicle_l','upperarm_l','lowerarm_l','hand_l',*RIGHT)
    return RIGHT[1:] if key=='sweep_3' else ('hand_r',)

def hold_shield(d,original):
    # Transport the source elbow around the changing left shoulder without
    # moving a single target on the shield, including the grab at its rim.
    d.bone('clavicle_l',world=original.world['clavicle_l'])
    u,v,h='upperarm_l','lowerarm_l','hand_l'
    S,E,W=[original.pos[n] for n in (u,v,h)]
    start=d.origin(u)
    D=W-start
    A=norm(D)
    a,b=norm(E-S),norm(W-E)
    assert np.all(A<=a+b+.000001)
    axis=unit(D)
    elbow=mv(swivel(W-S,D),E-S)
    middle=(A**2+a**2-b**2)/(2.*A)
    upper=axis*middle[:,None]+unit(project(elbow,axis))*np.sqrt(np.maximum(0.,a**2-middle**2))[:,None]
    d.bone(u,world=swivel(E-S,upper)@original.world[u])
    d.bone(v,world=swivel(W-E,D-upper)@original.world[v])
    d.bone(h,world=original.world[h])
    d.fk()
    assert norm(d.pos[h]-W).max()<.00001

def tight(key,mark,t):
    # The guarded thrust keeps the shield, lead step and entire trunk. On
    # a short charge, bank away over the planted feet so the arm can fold
    # behind the shield. A long rear counterweight clears the right hip.
    source=key.removesuffix('_close')
    W=mark['contact']
    A=mark['activeEnd']
    heavy=key=='heavy_close'
    onset=.214 if heavy else .033
    recovery=.34 if heavy else .195
    u=ramp(t,onset,W-.035)*(1.-ramp(t,A+.015,A+recovery))
    body=ramp(t,.282,W-.018)*(1.-ramp(t,A+.015,A+recovery))
    d=clip(source,t)
    old={k:d.loc[k].copy() for k in changes(key)}
    center=clip(source,np.clip(t,W,A))
    # Aim the eyes over the shield while squaring the leading shoulder.
    if heavy:
        for i,name in enumerate(('spine_01','spine_02','spine_03')):
            desired=ry([-4.,-12.,-23.][i])@rx([4.,7.,12.][i])
            center.bone(name,world=desired)
        center.bone('neck_01',world=ry(-7.)@rx(9.))
        center.bone('head',world=ry(-1.)@rx(6.))
        center.fk()
    center.bone('clavicle_r',world=ry(-32.)@rx(12.)@rz(-5.))
    wrist=center.v([-.428 if heavy else -.423,1.093 if heavy else 1.181,-.036])
    point=center.v([.131,1.15,1.52])
    hand,L=aim(wrist,center.world['hand_r'],point)
    elbow=center.v([-.275,.901 if heavy else .971,-.189])
    center.arm('r',wrist,hand,elbow=elbow)
    assert np.max(norm(center.pos['hand_r']-wrist))<.00001
    for name in changes(key):
        q=center.loc[name]
        d.loc[name]=mix_rot(old[name],q,u if name in RIGHT else body)
    d.fk()
    if heavy:hold_shield(d,clip(source,t))
    return d,u*(L-TIP)

def rest():
    # Keep the original sentry's breathing, gaze and shield. Lowering the
    # leading hand keeps the ferrule below the eyes in the Mirror.
    from posing import aim as turn
    mark=read(OUT/ID/'clips.json')['clips']['idle'].copy()
    donor=get_clip(ID,'idle')
    t=np.unique(np.concatenate([s for s,_ in donor.tracks('idle').values()])).astype(float)
    d=clip('idle',t)
    d.loop=True
    phase=TAU*t/mark['duration']
    sine,breath,look=np.sin(phase),np.cos(phase),np.sin(phase+.7)
    # The heel clears the tunic as he breathes. Leave the counterweight
    # behind the right hip while exposing the flat of the head to the lens.
    right=vec(-.374+.01*sine,.897+.008*breath,.438+.011*look)
    F=turn(-9.58+.41*look,8.56+.41*breath,-12.+2.3*sine)@qmat(original_props(ID)['primary']['rotation']).T
    d.prepare_shoulder('r',right)
    d.arm('r',right-mv(F,HAND),F)
    d.fk()
    return d,t,mark

def action(key,mark,t,grid):
    if key in TIGHT:return tight(key,mark,t)
    d=clip(key,t)
    source=get_clip(ID,key)
    first=grid[0];last=grid[-1] if key=='sweep_3' else mark['activeEnd']
    if key in SHORT:
        shift=sample(*source.tracks(key)['handRSocket','translation'],t)
        slide=(shift-HAND)@AXIS
    else:
        station=np.clip(t,first,last)
        # Evaluate the contact correction on the active arc, then transport
        # the first and last correction into the warning pose and recovery.
        contact=clip(key,station)
        old={k:q.copy() for k,q in contact.loc.items()}
        count,radius=MARK[key]
        is_sweep=key=='sweep_3'
        if is_sweep:
            u=(count-1)*(station-first)/(last-first)
            az=np.deg2rad(-85.+170.*u/(count-1))
            T=vec(radius*np.sin(az),1.05,radius*np.cos(az))
            sweep(contact,T,u)
            begin=.059
            release=.34
        else:
            T=contact.v([0.,1.15,radius])
            begin=.06 if key in ('heavy','execute') else .018
            release=.225 if key=='execute' else min(.22,mark['duration']-last-.012)
        pose,L=aim(contact.pos['hand_r'],contact.world['hand_r'],T)
        contact.bone('hand_r',world=pose)
        grip=ramp(t,begin,first)*(1.-ramp(t,last,last+release))
        for b in (('upperarm_r','lowerarm_r','hand_r') if is_sweep else ('hand_r',)):
            rotated=contact.loc[b]@tr(old[b])@d.loc[b]
            d.loc[b]=mix_rot(d.loc[b],rotated,grip)
        d.fk()
        slide=grip*(L-TIP)
    return d,slide

def write_clip(writer,key,t,d,slide):
    # Preserve original sampling exactly on the unmodified skin. A source
    # frame inserted half-way between two 120 Hz keys still matters for the
    # shield during a fast knock or dip.
    change=changes(key)
    writer.add_clip(key,t,{bone:v for bone,v in d.loc.items() if bone in change},
                    {PROP:HAND+slide[:,None]*AXIS})
    a=writer.doc['animations'][-1]
    source=key.removesuffix('_close') if key in TIGHT else key
    for (bone,path),(times,values) in get_clip(ID,source).tracks(source).items():
        if bone not in HERO.joints or (bone in change and path=='rotation'):continue
        a['channels'].append(dict(sampler=len(a['samplers']),target=dict(node=writer.joints.index(bone),path=path)))
        a['samplers'].append(dict(input=writer.acc(times,cache=True),output=writer.acc(values,cache=True)))

def publish():
    wood()
    writer=Writer(HERO,animation=True)
    writer.joints=list(writer.joints)
    index=writer.add('nodes',dict(name=PROP,translation=HAND.tolist(),rotation=source_gear()['primary']['rotation']))
    assert index==len(writer.joints)
    writer.joints.append(PROP)
    writer.doc['nodes'][writer.joints.index('hand_r')].setdefault('children',[]).append(index)
    marks={}
    for key in (*MARK,*SHORT,*TIGHT):
        mark,grid=timing(key)
        t=timeline(key,mark,grid)
        d,slip=action(key,mark,t,grid)
        write_clip(writer,key,t,d,slip)
        marks[key]=mark
        print(key,'slide',np.round([slip.min(),slip.max()],3))
    d,t,marks['idle']=rest()
    write_clip(writer,'idle',t,d,np.full(len(t),REST_SLIDE))
    writer.save(TARGET/'moves.glb')
    write(TARGET/'moves.json',dict(clips=marks,source='Martim, recalibrated long spear'))
    print('Clip SHA',digest(TARGET/'moves.glb'))

if __name__=='__main__':publish()
