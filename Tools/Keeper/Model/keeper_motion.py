"""Solve limbs against the same rigid controls used for the contact sockets."""
from bow import *

CLIPS={**STANDARD,**{k:(sum(w),False) for k,w in CLOCKS.items()}}

def controls(name,n):
    p=origin()
    if name=='idle':breathe(p,n)
    elif name in ('walk','walk_f'):stride(p,n)
    elif name in ('keeper_sweep','keeper_tamp'):radial(p,n,name=='keeper_tamp')
    elif name=='keeper_oil':pour(p,n)
    elif name=='keeper_snuff':reach(p,n)
    elif name=='keeper_draw':watching(p,n)
    elif name in ('keeper_loss','keeper_open'):part(p,n,name=='keeper_loss')
    elif name in ('hit_light','hit_heavy'):react(p,n,name=='hit_heavy')
    elif name=='spawn':rise(p,n)
    elif name in ('death','executed','stagger','staggered'):descend(p,n+(40 if name=='executed' else 0),name in ('death','executed'))
    else:raise KeyError(name)
    return p

def solve(r,p,checks=None):
    b=Frame(r)
    U=ry(p.yaw)
    D=ry(p.bearing)
    b.set('axis',O,D)
    b.set('breast',U@p.chest,U@p.spine)
    b.set('waist',U@p.hip,U@p.pelvis)
    ground_turn=ry(.72*p.yaw)
    b.set('skirt',ground_turn@p.hem,ground_turn@p.skirt)
    # Only the front of the robe billows over the forward or raised foot.
    # The light well moves with it and the gameplay opening stays additive.
    advance=curb(max(q[2] for q in p.step),.082,.656)*(1-p.crush)
    lift=max(q[1] for q in p.step)*(1-p.crush)
    push=v(0,.118*advance+.773*lift,.612*advance+1.273*lift)
    b.set('lining',delta=push)
    b.set('gaze',b.p['breast']+b.m['breast']@p.throat,I)
    b.set('head',basis=U@p.look@BROW.T)
    b.set('glint',delta=BROW@p.eye)
    b.set('handR',D@p.glove,D@p.tool)
    b.set('snuffer')
    b.set('handL',mix(D@p.left,b.p['snuffer']-.48*b.m['snuffer'][:,1],p.brace),
          slerp(D@p.palm,b.m['snuffer'],p.brace))
    for j in range(4):
        for h in range(3):
            spread=(j-1.5)*6 if h==0 else .0
            b.set(f'digit{j}_{h}',turn=rot(spread*p.flex,(46,64,72)[h]*p.flex,0))
    b.set('thumbL',turn=rot(15*p.flex,33*p.flex,27*p.flex))
    for i,(k,s) in enumerate(SIDES):
        for panel,anchor in PANEL_PAIRS:
            b.set(panel+k,delta=-.12*s*p.closing*X+(push if panel=='hem' else O))
        b.set('tassel'+k,turn=rot(p.fray+s*3.7*p.crush,s*p.fray*.6,.46*p.fray),
              delta=p.crush*v(-.144*s,-.043,.021))
        a=b.p['breast']+b.m['breast']@(shoulder(s)-CENTER+p.raiseArm*v(0,-.107*s,-.077))
        c=b.p['hand'+k]+b.m['hand'+k]@wrist(s)
        pole=U@p.arms[i]
        f=ankle(s)+p.step[i]
        h=U@p.hip+p.hips@(hip(s)-HIP)
        if checks is not None:
            checks.append([distance(a-c),distance(h-f),distance(np.cross(unit(pole),unit(a-c)))])
            continue
        A,B,C=sleeve(s,a,c,pole)
        R,S=link_pose(sleeve(s),(A,B,C))
        b.set('upper'+k,a,R)
        b.set('fore'+k,B,S)
        A,B,C=leg(s,h,f)
        R,S=link_pose(leg(s),(A,B,C))
        b.set('thigh'+k,h,R)
        b.set('calf'+k,B,S)
        b.set('foot'+k,f,p.sole[i])
        b.set('knee'+k,B,I)
        ref=r.pivots['gather'+k]-BASE_HEM
        inside=b.p['skirt']+b.m['skirt']@ref
        b.set('gather'+k,mix(inside,B,p.crush),slerp(b.m['skirt'],I,p.crush))
    return b

def packed(r,label,poses,loop):
    duration=(len(poses)-1)/60
    times=np.arange(len(poses),dtype=float)/60
    mark=dict(duration=round(duration,6),loop=loop)
    if label in CLOCKS:
        w,a,_=CLOCKS[label]
        mark.update(contact=round(w/60,6),activeEnd=round((w+a)/60,6))
    if label in ('walk','walk_f'):mark.update(speed=WALK,travel=[0.,round(WALK*duration,6)])
    W={None:np.broadcast_to(I,(len(poses),3,3))}
    T={None:np.broadcast_to(O,(len(poses),3))}
    tracks=[]
    for k in r.bones:
        parent=r.parents[k]
        W[k]=np.stack([b.m[k] for b in poses])
        T[k]=np.stack([b.p[k] for b in poses])
        if loop:
            assert distance(T[k][0]-T[k][-1])<1.e-8 and np.max(abs(W[k][0]-W[k][-1]))<1.e-8,(label,k)
            W[k][-1]=W[k][0]
            T[k][-1]=T[k][0]
        inverse=np.swapaxes(W[parent],1,2)
        delta=inverse@W[k]
        local=np.einsum('tij,tj->ti',inverse,T[k]-T[parent])
        if abs(delta-I).max()>1.e-7:
            q=Rotation.from_matrix(delta).as_quat()
            if q[0,3]<0:q=-q
            q[1:]*=np.cumprod(np.where(np.sum(q[1:]*q[:-1],axis=1)<0.,-1.,1.))[:,None]
            tracks.append((k,'rotation',q))
        if abs(local-(r.pivots[k]-r.pivots.get(parent,O))).max()>1.e-7:
            tracks.append((k,'translation',local))
    r.actions.append((label,mark,times,tracks))

def animate(r):
    cache={}
    for key,(ticks,loop) in CLIPS.items():
        copy={'walk_f':'walk','stagger':'staggered'}.get(key)
        if copy:
            _,m,t,f=cache[copy]
            r.actions.append((key,m.copy(),t,f))
        else:
            packed(r,key,[solve(r,controls(key,n)) for n in range(ticks+1)],loop)
            cache[key]=r.actions[-1]

def spans():
    r=check_rig()
    for name,(ticks,_) in CLIPS.items():
        rec=[]
        for n in range(ticks+1):solve(r,controls(name,n),rec)
        d=np.reshape(rec,(-1,2,3))
        line=[]
        for i,base in enumerate((UPPER+FORE,THIGH+SHIN,0)):
            q=d[:,:,i]
            m=q.min() if not base else q.max()
            n,k=np.unravel_index(np.argmin(q) if not base else np.argmax(q),q.shape)
            line.append('%s%.4f@%s%d'%('*' if (m>base-.002 if base else m<.09) else ' ',m,'RL'[k],n))
        print('%16s'%name,*line)

if __name__=='__main__':spans()
