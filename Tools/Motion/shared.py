"""Motions every fighter needs, driven by capture and held in their own way.

A carry describes how the props travel with the chest while the legs work:

    R, L        grip relative to the chest joint, in the root frame
    Rw, Lw      prop angles, as in act.py
    swingR/L    share of the captured arm swing (x,y,z in chest space)
    follow      how much the hands turn with the chest (0..1)
    steady      how much a prop turns with the chest (0..1), with lag frames
    span        second grip on a two-handed haft
    chest       mean (yaw,pitch,bank) of the trunk, or None to keep the capture
"""
from gait import *
from act import *

def hands(who,d,body,spec,loop,*,sway=True):
    """Place both arms from a carry spec on a doll with a finished trunk."""
    n=d.n
    C=d.world['spine_03'];c=d.pos['spine_03']
    q=qtrack(C)
    mean=qmat(unit(q[:-1].mean(0) if loop and n>2 else q.mean(0))[None])[0]
    D=C@mean.T
    def share(f,lag=0):
        v=rotvec(D)*f
        if lag:
            v=np.r_[np.roll(v[:-1],lag,0),np.roll(v[:-1],lag,0)[:1]] if loop else np.stack([np.interp(np.arange(n)-lag,np.arange(n),v[:,i]) for i in range(3)],-1)
        return unrotvec(v)
    follow=share(spec.get('follow',.7))
    steady=share(spec.get('steady',.3),spec.get('lag',2))
    def grip(side,off,gain):
        p=c+mv(follow,np.broadcast_to(np.asarray(off,float),(n,3)))
        if sway and gain is not None and side in body.wrist:
            w=mv(tr(C),body.wrist[side])
            w=(w-(w[:-1] if loop else w).mean(0))*np.asarray(gain,float)
            p=p+mv(C,w)
        return p
    def orient(side,ang,extra=None):
        v=np.broadcast_to(np.asarray(ang,float),(n,3))
        if extra is not None:v=v+extra
        return steady@who.frame(side,v)
    bias=lambda k:spec.get(k)
    out={}
    if 'R' in spec:
        g=grip('r',spec['R'],spec.get('swingR'))
        F=orient('r',spec['Rw'],spec.get('Rx'))
        out['r']=(g,F)
        solve_arm(d,'r',g,F,who.hold['r'],rolls=who.rolls['r'],bias=bias('Re'),trunk=who.trunk)
        if who.two and spec.get('span'):
            g2=g+F[:,:,1]*np.asarray(spec['span'])[...,None] if np.ndim(spec['span']) else g+F[:,:,1]*spec['span']
            solve_arm(d,'l',g2,F,who.hold['l'],rolls=who.rolls['l'] if who.rolls['l'] is not None else np.arange(-150,151,15.),bias=bias('Le'),trunk=who.trunk)
    if 'L' in spec and not (who.two and spec.get('span')):
        g=grip('l',spec['L'],spec.get('swingL'))
        F=orient('l',spec['Lw'],spec.get('Lx'))
        out['l']=(g,F)
        solve_arm(d,'l',g,F,who.hold['l'],rolls=who.rolls['l'],bias=bias('Le'),trunk=who.trunk)
    for s in 'lr':
        busy=(s=='r' and 'R' in spec) or (s=='l' and ('L' in spec or (who.two and spec.get('span'))))
        if not busy:free_arm(d,body,s)
    for j,q in who.fingers.items():d.loc[j]=d.m(qmat(q))
    d.fk()
    d.props=out
    return d

def set_trunk(body,yaw=None,pitch=None,bank=None,*,neck=.62,head=.25,look=None,steady_head=.6):
    """Move the mean of the trunk without flattening its captured rhythm."""
    e=euler(body.R['spine_03'])
    m=np.median(e,0)
    add=dict(yaw=0. if yaw is None else yaw-m[0],pitch=0. if pitch is None else pitch-m[1],bank=0. if bank is None else bank-m[2])
    # Yaw acts about the vertical, pitch and bank about the new facing.
    f=dict(spine_01=.3,spine_02=.66,spine_03=1.)
    for k,a in f.items():
        E=euler(body.R[k])
        body.R[k]=turn(E[:,0]+add['yaw']*a,E[:,1]+add['pitch']*a,E[:,2]+add['bank']*a)
    h=euler(body.R['head'])
    lk=(0.,3.) if look is None else look
    mh=np.median(h,0)
    k=1.-steady_head
    body.R['head']=turn(lk[0]+(h[:,0]-mh[0])*k,lk[1]+(h[:,1]-mh[1])*k,(h[:,2]-mh[2])*k)
    body.R['neck_01']=mix_rot(body.R['spine_03'],body.R['head'],.5)
    return body

def set_hips(body,gain):
    """Turn hips and toes part of the way back towards the front."""
    y=np.median(euler(body.R['pelvis'])[:,0])
    m=ry(np.full(body.n,-(1.-gain)*y))
    body.R['pelvis']=m@body.R['pelvis']
    for k,a in (('spine_01',.7),('spine_02',.35)):
        body.R[k]=ry(np.full(body.n,-(1.-gain)*y*a))@body.R[k]
    for s in 'lr':
        body.footR[s]=m@body.footR[s];body.toe[s]=m@body.toe[s];body.knee[s]=mv(m,body.knee[s])
    return body

DIAG=np.sqrt(.5)
#        clip     capture suffix  travel          speed  seconds  hip share
GAITS={
 'walk_f':('Walk_Fwd',(0,1),2.2,.90,1.),'walk_b':('Walk_Bwd',(0,-1),1.848,.90,1.),
 'walk_l':('Walk_Left',(1,0),1.65,.8667,.42),'walk_r':('Walk_Right',(-1,0),1.65,.8667,.42),
 'walk_fl':('Walk_Fwd_Left',(DIAG,DIAG),1.8111,.8667,.5),'walk_fr':('Walk_Fwd_Right',(-DIAG,DIAG),1.8111,.8667,.5),
 'walk_bl':('Walk_Bwd_Left',(DIAG,-DIAG),1.5622,.8667,.5),'walk_br':('Walk_Bwd_Right',(-DIAG,-DIAG),1.5622,.8667,.5),
 'run_f':('Jog_Fwd',(0,1),5.4,.60,1.),'run_b':('Jog_Bwd',(0,-1),4.536,.60,1.),
 'run_l':('Jog_Left',(1,0),4.05,.6333,.45),'run_r':('Jog_Right',(-1,0),4.05,.6333,.45),
 'run_fl':('Jog_Fwd_Left',(DIAG,DIAG),4.4454,.60,.5),'run_fr':('Jog_Fwd_Right',(-DIAG,DIAG),4.4454,.60,.5),
 'run_bl':('Jog_Bwd_Left',(DIAG,-DIAG),3.8345,.60,.5),'run_br':('Jog_Bwd_Right',(-DIAG,-DIAG),3.8345,.60,.5),
 'sprint':('Jog_Fwd',(0,1),6.318,.55,1.)}

def gait_body(who,name,style='Unarmed',width=1.):
    cap,dirn,speed,sec,hips=GAITS[name]
    body=stride(takes.manny(f'MF_{style}_{cap}'),who.kind,dirn,speed=speed*who.pace,seconds=sec,width=width)
    if hips<1.:set_hips(body,hips)
    return body

def gait(who,name,carry,*,style='Unarmed',width=1.,trunk=None):
    """One locomotion loop. carry may hold per-clip overrides under 'by'."""
    spec=dict(carry)
    group='sprint' if name=='sprint' else 'run' if name.startswith('run') else 'walk'
    for k in (group,name):spec.update(carry.get('by',{}).get(k,{}))
    spec.pop('by',None)
    body=gait_body(who,name,spec.get('style',style),spec.get('width',width))
    ch=spec.get('chest')
    if ch is not None:set_trunk(body,*ch,look=spec.get('look'))
    d=body.doll(True)
    hands(who,d,body,spec,True)
    d.marks=body.marks
    d.body=body
    return d

def alive(who,act,capture='MM_Idle',*,gain=1.,sway=1.,seconds=None,drift=None):
    """Turn a held stance into a breathing loop with captured weight shifts.

    act is an Act holding one stance. Its trunk, hips and hands receive the
    small movements of a person standing still, around their own mean.
    """
    take=takes.manny(capture)
    b=adopt(take,who.kind)
    sec=seconds or take.t[-1]
    m=int(round(sec*60))
    q=b.at(np.linspace(0,take.t[-1],m+1))
    q.t=np.arange(m+1)/60.
    # Close the loop, then read changes from the mean.
    w=(np.linspace(0,1,m+1)-.5)
    dR={}
    for k in TORSO:
        v=rotvec(q.R[k]@q.R[k][0].T)
        v=v+(v[0]-v[-1])*w[:,None]
        dR[k]=unrotvec((v-v.mean(0))*gain)
    h=q.hip+(q.hip[0]-q.hip[-1])*w[:,None]
    return q.t,dR,(h-h.mean(0))*sway

def idle(who,stance,*,capture='MM_Idle',gain=1.,sway=1.,seconds=None,carry=None,breath=1.,name='idle'):
    t,dR,dh=alive(who,None,capture,gain=gain,sway=sway,seconds=seconds)
    a=Act(who,name,stance,seconds=float(t[-1]),loop=True)
    a.times=lambda:t
    base=Act(who,name,stance,seconds=.05);base.solve()
    body=Body(who.kind,t)
    for k in TORSO:body.R[k]=dR[k]@np.broadcast_to(base.body.R[k][0],(len(t),3,3))
    # Two slow breaths lift the ribs and the collarbones with them.
    n=max(1,round(t[-1]/3.6))
    br=np.sin(TAU*n*t/t[-1])*breath
    body.R['spine_03']=body.R['spine_03']@rx(-1.1*br);body.R['spine_02']=body.R['spine_02']@rx(-.5*br)
    body.hip=base.body.hip[0]+dh+Y*(.0022*br)[:,None]
    for s in 'lr':
        for f in ('foot','footR','toe','knee'):
            v=getattr(base.body,f)[s][0]
            getattr(body,f)[s]=np.broadcast_to(v,(len(t),*v.shape)).copy()
    d=body.doll(True)
    C0=base.d.pos['spine_03'][0]
    spec=dict(follow=.85,steady=.55,lag=3)
    for f in ('R','L'):
        if f in stance:spec[f]=np.asarray(stance[f],float)-C0
    for f in ('Rw','Lw','Re','Le','span'):
        if f in stance:spec[f]=stance[f]
    if carry:spec.update(carry)
    if not who.two:spec.pop('span',None)
    elif np.ndim(spec.get('span',0.)):spec['span']=float(np.asarray(spec['span']).ravel()[0])
    body.wrist={}
    d=hands(who,d,body,spec,True,sway=False)
    d.marks=dict(duration=round(float(t[-1]),6),loop=True)
    d.body=body
    return d

def from_clip(kind,source,key):
    """Read the lower body and trunk of a released clip as a Body."""
    tracks=source.tracks(key)
    end=max(float(a[0][-1]) for a in tracks.values())
    m=int(round(end*60))
    t=np.linspace(0,end,m+1)
    d=Doll(kind,t).read(source,key)
    b=Body(kind,t)
    b.hip=d.pos['pelvis'].copy()
    for k in TORSO:b.R[k]=d.world[k].copy()
    for s in 'lr':
        b.foot[s]=d.pos['foot_'+s].copy();b.footR[s]=d.world['foot_'+s].copy();b.toe[s]=d.world['ball_'+s].copy()
        b.knee[s]=steady_knee(d.pos['thigh_'+s],d.pos['calf_'+s],d.pos['foot_'+s],d.world['foot_'+s][:,:,2])
        b.wrist[s]=d.pos['hand_'+s]-d.pos['upperarm_'+s]
        b.elbow[s]=unit(project(d.pos['lowerarm_'+s]-d.pos['upperarm_'+s],unit(b.wrist[s])))
        b.clav[s]=tr(d.world['spine_03'])@d.world['clavicle_'+s]
        b.fist[s]=tr(d.world['lowerarm_'+s])@d.world['hand_'+s]
    return b
