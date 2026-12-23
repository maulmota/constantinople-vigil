"""The moves every fighter shares, performed in each one's own stance.

A fighter module builds a Cast and calls common(cast). Each entry of
cast.acts can be replaced afterwards by a hand-made version.

    READY   fighting stance           REST    between fights
    GUARD   defence held              SLUMP   guard broken, knees soft
    PRONE   prop angles face down     BACK    prop angles lying on the back
    KNEEL   prop angles while kneeling over a friend, STILL='R' if it is planted
    CHARGE  a heavy blow held back    PARRY, BURST  hand offsets, see guards()
    CARRY   see shared.py             GUARDED carry overrides while guarding
"""
from functools import partial
from shared import *

class Cast:
    def __init__(self,W,READY,REST,**k):
        self.W,self.READY,self.REST=W,READY,REST
        self.GUARD=k.get('GUARD',READY)
        self.SLUMP=k.get('SLUMP')
        self.PRONE=k.get('PRONE',{});self.BACK=k.get('BACK',{});self.KNEEL=k.get('KNEEL',{})
        self.STILL=k.get('STILL','')        # hands that rest on a planted weapon
        self.CHARGE=k.get('CHARGE');self.PARRY=k.get('PARRY');self.BURST=k.get('BURST')
        self.CARRY=k['CARRY'];self.GUARDED=k.get('GUARDED',{})
        self.acts=k.get('acts',{})
        self.sway=k.get('sway',1.)
        self.weight=k.get('weight',1.)      # 1.15 falls and recovers heavier
        KIND[0]=W.kind;PLATE[0]=W.plate

    def act(self,name,stance=None,**k):
        a=Act(self.W,name,stance or self.READY,**k);self.acts[name]=a;return a

def pose(p,**change):
    """A stance without its footprints, for keys inside another action."""
    q={k:v for k,v in p.items() if k!='feet'};q.update(change);return q

def ribs(kind,p):
    """Where the chest stands, and how it faces, in a pose."""
    b=rig(kind).bind
    v=lambda k:turn(*np.asarray(p[k],float))
    P,C=v('pel'),v('chest')
    c=np.asarray(p['hip'],float);R=P
    for a,z,f in (('pelvis','spine_01',.30),('spine_01','spine_02',.66),('spine_02','spine_03',1.)):
        c=c+R@(b[z]-b[a]);R=mix_rot(P[None],C[None],np.array([f]))[0]
    return c,C

KIND=[None]
def shift(p,R=(0,0,0),L=None,ride=1.,turned=.7,**change):
    """The stance after the trunk has moved. Arms and props ride on the chest,
    then each grip moves by its own few centimetres."""
    q=pose(p);old=dict(q)
    q.update(change)
    c0,C0=ribs(KIND[0],old);c1,C1=ribs(KIND[0],q)
    M=C1@C0.T
    part=unrotvec(rotvec(M[None])*turned)[0]
    for f,off in (('R',R),('L',R if L is None else L)):
        if f in old and f not in change:
            v=np.asarray(old[f],float)
            q[f]=tuple(v+(c1+M@(v-c0)-v)*ride+np.asarray(off,float))
        a=f+'w'
        if a in old and a not in change:
            w=np.asarray(old[a],float)
            if f.lower() in PLATE[0]:
                q[a]=tuple(near(euler((part@turn(*w))[None])[0],w))
            else:
                y=part@aim(*w)[:,1] if aim(*w).ndim==2 else part@aim(w[:1],w[1:2],w[2:])[0][:,1]
                q[a]=tuple(near(np.array([np.degrees(np.arctan2(y[0],y[2])),np.degrees(np.arcsin(np.clip(y[1],-1,1))),w[2]]),w))
    return q
PLATE=['']

def near(a,b):
    """The same angles, on the turn closest to b."""
    a=np.array(a,float);a[0]+=360.*np.round((b[0]-a[0])/360.);return a

def feet(p,side):return p['feet'][0 if side=='l' else 1]

# ---- Captures brought to the origin ---------------------------------------
def scene(kind,name,a,b,*,at=None,yaw=0.,mirror=False,reverse=False,still=0.,origin='pelvis'):
    """A cut of a take whose pelvis faces +Z and stands on the origin at `at`.

    still: share of the horizontal travel removed over the cut.
    """
    take=takes.manny(name) if name.startswith('M') else takes.cmu(name)
    if mirror:take=take.mirror()
    take=take.cut(a,b)
    body=adopt(take,kind)
    i=int(round(((b if reverse else a) if at is None else at)*60-a*60));i=int(np.clip(i,0,body.n-1))
    f=body.R['pelvis'][i][:,2]
    if np.hypot(f[0],f[2])<.5:f=body.R['spine_03'][i][:,2]
    body.rotate(yaw-np.degrees(np.arctan2(f[0],f[2])))
    o=(body.hip[i] if origin=='pelvis' else .5*(body.foot['l'][i]+body.foot['r'][i]))*[1,0,1]
    drift=gaussian_filter1d(body.hip*[1,0,1],9.,axis=0)
    drift=(drift-drift[i])*still
    body.hip=body.hip-o-drift
    for s in 'lr':body.foot[s]=body.foot[s]-o-drift
    if reverse:
        for name_ in ('R','clav','foot','footR','toe','knee','wrist','elbow','fist'):
            d=getattr(body,name_)
            for k in d:d[k]=d[k][::-1].copy()
        body.hip=body.hip[::-1].copy()
    return body

def about(body,deg):
    """Turn only the direction of a reaction: a blow from the front becomes
    a blow from the side, while the fighter still faces ahead."""
    m=ry(np.array(float(deg)))
    out=body.copy()
    for k in TORSO:
        d=body.R[k]@body.R[k][0].T
        out.R[k]=(m@d@m.T)@body.R[k][0]
    out.hip=body.hip[0]+(body.hip-body.hip[0])@m.T
    return out

def clock(t,*pairs):return [(float(a),float(b)) for a,b in pairs]

# ---- Standing -------------------------------------------------------------
def stands(C):
    W=C.W
    C.acts['idle']=partial(idle,W,C.REST,gain=.9*C.sway,sway=.9*C.sway,seconds=6.4,name='idle')
    C.acts['idle_combat']=partial(idle,W,C.READY,gain=1.25*C.sway,sway=1.2*C.sway,seconds=4.2,name='idle_combat')
    C.acts['guard']=partial(idle,W,C.GUARD,gain=.7*C.sway,sway=.7*C.sway,seconds=3.0,name='guard')

def walks(C,names=None):
    for n in names or GAITS:C.acts[n]=partial(gait,C.W,n,C.CARRY)
    if C.GUARDED and names is None:
        c=dict(C.CARRY);c.update(C.GUARDED);c.pop('by',None)
        C.acts['guard_walk']=partial(gait,C.W,'walk_f',c)

# ---- Starting, stopping and turning. Played over about a fifth of a second. -
def pushes(C):
    R=C.READY
    lx,lz,ly=feet(R,'l');rx_,rz_,ry_=feet(R,'r')
    c=np.asarray(R['chest'],float);p=np.asarray(R['pel'],float);h=np.asarray(R['hip'],float)
    for name,(dx,dz) in dict(start_f=(0,1),start_b=(0,-1),start_l=(1,0),start_r=(-1,0)).items():
        a=C.act(name,seconds=.366667,travel=(.634*dx,.634*dz),pace='start')
        lean=np.array([-6*dx*0,13*dz if dz>0 else 7*dz,-9*dx])
        a.at(.13,**shift(R,R=(0,-.02,-.02*dz),hip=tuple(h+[.045*dx,-.035,.05*dz]),pel=tuple(p*.7+.4*lean),chest=tuple(c*.8+lean)))
        a.at(.366667,**shift(R,R=(.0,-.015,.02),hip=tuple(h+[.05*dx,.0,.07*dz]),pel=tuple(p*.45+.4*lean),chest=tuple(c*.6+lean)))
        first,second=('l','r') if (dz>0 or dx>0) else ('r','l')
        f=a.feet
        x0,z0,y0=feet(R,first)
        f.step(first,.03,.235,x=x0+.634*dx*.95+.10*dx,z=z0+.634*dz*.95+.14*dz,yaw=y0*.6,lift=.06)
        x1,z1,y1=feet(R,second)
        f.step(second,.22,.42,x=x1+.634*dx*1.6,z=z1+.634*dz*1.6,yaw=y1*.7,lift=.06)
        a.marks.update(speed=1.7291,footL=[.235 if first=='l' else .366667],footR=[.235 if first=='r' else .366667])
    for name,first in dict(stop_l='l',stop_r='r').items():
        a=C.act(name,seconds=.466667,travel=(0,.634),pace='stop',stance=dict(R,hip=tuple(h+[0,-.01,.03]),pel=tuple(p*.4+[0,5,0]),chest=tuple(c*.5+[0,9,0])))
        other='r' if first=='l' else 'l'
        a.at(.15,**shift(R,R=(0,-.02,.05),hip=tuple(h+[.0,-.055,-.10]),pel=tuple(p*.7+[0,-3,0]),chest=tuple(c*.8+[0,-5,0])))
        a.at(.30,**shift(R,R=(0,-.012,.02),hip=tuple(h+[.0,-.030,-.01]),pel=tuple(p*.9+[0,3,0]),chest=tuple(c*.95+[0,4,0])))
        a.at(.466667,**pose(R))
        f=a.feet
        f.plan[first]=[(None,None,feet(R,first)[0],-.10,feet(R,first)[2]*.5,0.)]
        f.plan[other]=[(None,None,feet(R,other)[0],.05,feet(R,other)[2]*.5,0.)]
        f.step(first,.0,.17,x=feet(R,first)[0],z=feet(R,first)[1]+.634,yaw=feet(R,first)[2],lift=.05)
        f.step(other,.17,.40,x=feet(R,other)[0],z=feet(R,other)[1]+.634,yaw=feet(R,other)[2],lift=.06)
        a.marks.update(speed=1.3586,footL=[.17 if first=='l' else .40],footR=[.17 if first=='r' else .40])
    for name,sg in dict(pivot_l=1,pivot_r=-1).items():
        a=C.act(name,seconds=.383333)
        a.at(.14,**shift(R,R=(0,-.03,0),hip=tuple(h+[.05*sg,-.075,0]),pel=tuple(p+[16*sg,3,-4*sg]),chest=tuple(c+[5*sg,6,-7*sg])))
        a.back()
        k='l' if sg>0 else 'r';o='r' if sg>0 else 'l'
        a.feet.step(k,.02,.19,x=feet(R,k)[0]+.05*sg,yaw=feet(R,k)[2]+14*sg,lift=.05).step(k,.24,.37,x=feet(R,k)[0],yaw=feet(R,k)[2],lift=.02)
        a.feet.step(o,.15,.31,yaw=feet(R,o)[2],lift=.045)
        a.marks.update(footL=[.19 if sg>0 else .31],footR=[.31 if sg>0 else .19])
    for name,sg in dict(turn_l=1,turn_r=-1).items():
        a=C.act(name,seconds=.483333)
        a.at(.15,**shift(R,R=(-.01*sg,-.01,0),hip=tuple(h+[-.03*sg,-.02,0]),pel=tuple(p+[-17*sg,1,2*sg]),chest=tuple(c+[4*sg,1,-2*sg]),look=(5*sg,2)))
        a.at(.33,**shift(R,R=(0,-.008,0),hip=tuple(h+[.025*sg,-.018,0]),pel=tuple(p+[-5*sg,1,0]),chest=tuple(c+[2*sg,1,0]),look=(1*sg,2)))
        a.back()
        k='l' if sg>0 else 'r';o='r' if sg>0 else 'l'
        f=a.feet
        f.plan[k]=[(None,None,feet(R,k)[0],feet(R,k)[1],feet(R,k)[2]-26*sg,0.)]
        f.plan[o]=[(None,None,feet(R,o)[0],feet(R,o)[1],feet(R,o)[2]-26*sg,0.)]
        f.step(k,.03,.24,yaw=feet(R,k)[2],lift=.055)
        f.step(o,.23,.44,yaw=feet(R,o)[2],lift=.055)
        a.marks.update(footL=[.24 if sg>0 else .44],footR=[.44 if sg>0 else .24])

# ---- Being hit -------------------------------------------------------------
BLOW=dict(f=0.,l=-90.,r=90.,b=180.)       # yaw that carries a frontal blow round

def hits(C):
    R=C.READY;W=C.W
    h=np.asarray(R['hip'],float)
    light={'f':('MM_HitReact_Front_Lgt_02',0.),'b':('MM_HitReact_Back_Med_01',0.),'l':('MM_HitReact_Front_Lgt_02',90.),'r':('MM_HitReact_Front_Med_01',-90.)}
    for k,(cap,deg) in light.items():
        end=.366667
        a=C.act('hit_light_'+k,seconds=end)
        b=scene(W.kind,cap,0,takes.manny(cap).t[-1])
        if deg:b=about(b,deg)
        peak=b.t[np.argmax(np.abs(rotvec(b.R['spine_03']@b.R['spine_03'][0].T)).sum(1))]
        b=b.warp(a.times(),[(0,0),(peak,.085),(b.t[-1],end)])
        push=dict(f=(0,-1),b=(0,1),l=(-1,0),r=(1,0))[k]
        a.at(.085,**shift(R,R=(.02*push[0],-.03,.05*push[1]),L=(.03*push[0],-.05,.07*push[1]),hip=tuple(h+[.05*push[0],-.03,.05*push[1]]),look=(9*push[0],-6 if k=='f' else 8)))
        a.at(.20,**shift(R,R=(.008*push[0],-.012,.02*push[1]),hip=tuple(h+[.02*push[0],-.015,.02*push[1]])))
        a.back()
        a.capture(b,[(0,0),(.03,1),(end*.8,1),(end,0)],parts=('delta','sway'),gain=1.5/C.weight)
        s='r' if k in 'fr' else 'l'
        x,z,y=feet(R,s)
        a.feet.step(s,.05,.17,x=x+.05*push[0],z=z+.07*push[1],lift=.03).step(s,.22,.345,x=x,z=z,lift=.02)
        a.marks.update(footL=[.3] if s=='l' else [],footR=[.3] if s=='r' else [])
    for k in 'fblr':
        end=.8
        push=np.array(dict(f=(0,-1),b=(0,1),l=(-1,0),r=(1,0))[k],float)
        a=C.act('hit_heavy_'+k,seconds=end)
        cap='MM_HitReact_Back_Med_01' if k=='b' else 'MM_HitReact_Front_Hvy_01'
        b=scene(W.kind,cap,0,takes.manny(cap).t[-1])
        if k in 'lr':b=about(b,90. if k=='l' else -90.)
        b=b.warp(a.times(),[(0,0),(.17,.11),(b.t[-1],end)])
        gx,gz=push
        a.at(.10,**shift(R,R=(-.06+.05*gx,.05,.10*gz),L=(.07+.05*gx,-.04,.10*gz),hip=tuple(h+[.10*gx,-.07,.12*gz]),pel=tuple(np.add(R['pel'],[0,9*gz,7*gx])),chest=tuple(np.add(R['chest'],[8*gx,13*gz,11*gx])),look=(14*gx,-9 if gz<0 else 10)))
        a.at(.30,**shift(R,R=(-.04,.0,.05*gz),L=(.05,-.06,.03*gz),hip=tuple(h+[.06*gx,-.10,.05*gz]),pel=tuple(np.add(R['pel'],[0,4,4*gx])),chest=tuple(np.add(R['chest'],[5,15,4*gx])),look=(4*gx,-8)))
        a.at(.55,**shift(R,R=(-.01,-.02,0),hip=tuple(h+[.01*gx,-.045,0]),chest=tuple(np.add(R['chest'],[2,7,0])),look=(0,-1)))
        a.back()
        a.capture(b,[(0,0),(.04,1),(.6,1),(end,0)],parts=('delta','sway'),gain=1.15/C.weight)
        # Two catching steps under the falling weight.
        first='r' if k in 'fr' else 'l';other='l' if first=='r' else 'r'
        for s,t0,t1,d in ((first,.05,.23,.24),(other,.20,.38,.17)):
            x,z,y=feet(R,s);sign=1 if s=='l' else -1
            dx=d*gx if gx*sign>=0 else .3*d*gx
            a.feet.step(s,t0,t1,x=x+dx,z=z+d*gz,yaw=y,lift=.055)
        for s,t0,t1 in ((first,.42,.60),(other,.56,.74)):
            x,z,y=feet(R,s);a.feet.step(s,t0,t1,x=x,z=z,yaw=y,lift=.035)
        a.marks.update(travel=[float(.515*gx),float(.515*gz)],speed=.6437,footL=[.60 if first=='l' else .74],footR=[.60 if first=='r' else .74])

def slump(C):
    """Guard broken. Two staggering steps, then a sway that never settles."""
    S=C.SLUMP;R=C.READY
    intro,loop=.55,1.90
    end=intro+loop
    a=C.act('staggered',seconds=end)
    h=np.asarray(S['hip'],float)
    a.at(.10,**shift(R,R=(-.05,.04,-.10),L=(.10,.02,-.08),hip=(h[0],.86,-.16),pel=tuple(np.add(R['pel'],[4,-6,3])),chest=tuple(np.add(R['chest'],[10,-14,5])),look=(4,-12)))
    a.at(.30,**shift(S,R=(-.02,.05,-.03),L=(.05,.03,-.03),hip=tuple(h+[.03,.05,-.08]),chest=tuple(np.add(S['chest'],[4,-10,4]))))
    for i,u in enumerate(np.linspace(0,1,9)):
        s=np.sin(TAU*u);c=np.sin(2*TAU*u+.6)-np.sin(.6);b=np.sin(3*TAU*u)
        a.at(intro+loop*u,**shift(S,R=(.012*s,-.01*c+.008*b,.012*c),L=(.016*s,-.008*c+.01*b,.01*s),hip=tuple(h+[.030*s,-.010*c,.016*c]),
            pel=tuple(np.add(S['pel'],[3*s,1.2*c,2.6*s])),chest=tuple(np.add(S['chest'],[4*s,2.6*c+1.6*b,4.6*s])),look=(S['look'][0]+7*np.sin(TAU*u-.9)+7*np.sin(.9),S['look'][1]+2.5*c),crown=(5*np.sin(TAU*u-.7)+5*np.sin(.7),)))
    f=a.feet
    for s,t0,t1 in (('r',.03,.21),('l',.17,.36)):
        x,z,y=feet(S,s);f.step(s,t0,t1,x=x,z=z-.10,yaw=y,lift=.05)
    x,z,y=feet(S,'r');f.step('r',.33,.50,x=x,z=z,yaw=y,lift=.035)
    x,z,y=feet(S,'l');f.step('l',.42,.545,x=x,z=z,yaw=y,lift=.02)
    a.marks.update(loop=True,loopStart=round(intro,6),footL=[],footR=[])
    return a

# ---- Falling, lying and getting up -----------------------------------------
def lay(C,key):
    return C.PRONE if key=='prone' else C.BACK

def falls(C):
    W=C.W;R=C.READY
    # A weary fall to the hands and one knee, then down. The capture shows a
    # fighter getting up into a wary stance. Backwards, he lies down.
    def drop(name,cap,a0,b0,end,anchors,hold,*,yaw=0.,mirror=False,reverse=True,at=None,wait=.10,still=.5,marks=None,jolt=(0,-1)):
        b=scene(W.kind,cap,a0,b0,reverse=reverse,yaw=yaw,mirror=mirror,at=at,still=still)
        a=C.act(name,seconds=end)
        b=b.warp(a.times(),anchors)
        h=np.asarray(R['hip'],float)
        a.at(wait,**shift(R,R=(-.02,-.02,.05*jolt[1]),hip=tuple(h+[.06*jolt[0],-.05,.06*jolt[1]]),pel=tuple(np.add(R['pel'],[0,5*jolt[1],5*jolt[0]])),chest=tuple(np.add(R['chest'],[0,12*jolt[1],9*jolt[0]])),look=(8*jolt[0],-8)))
        a.at(end*.45,**{k:v for k,v in hold.items() if k in ('Rw','Lw','slide','span')})
        a.at(end,**{k:v for k,v in hold.items() if k in ('Rw','Lw','slide','span')})
        a.perform(b,[(0,0),(wait*.6,.25),(wait+.16,1),(end,1)],loose=[(0,0),(.16*end,.9),(.62*end,.9),(.92*end,0),(end,0)])
        a.marks.update(footL=[],footR=[],**(marks or {}))
        a.lying=True
        return a
    drop('death_front','90_18',.40,1.70,1.266667,[(.42,0),(.62,.16),(1.12,.70),(1.62,1.266667)],C.BACK,reverse=False,yaw=0.,at=.5,wait=.08,jolt=(0,-1))
    drop('death_back','140_01',1.05,4.35,1.266667,[(4.30-0,0)] and [(0,0),(.55,.20),(1.9,.72),(3.0,1.05),(3.3,1.266667)],C.PRONE,at=4.35,jolt=(0,1))
    drop('death_left','77_16',.85,3.45,1.266667,[(0,0),(.35,.20),(1.55,.74),(2.35,1.05),(2.6,1.266667)],C.PRONE,at=3.45,yaw=-35.,jolt=(-1,0))
    drop('death_right','77_16',.85,3.45,1.266667,[(0,0),(.35,.20),(1.55,.74),(2.35,1.05),(2.6,1.266667)],C.PRONE,at=3.45,yaw=35.,mirror=True,jolt=(1,0))
    drop('knockdown','90_18',.40,1.70,.883333,[(.42,0),(.62,.10),(1.12,.50),(1.62,.883333)],C.BACK,reverse=False,at=.5,wait=.06,jolt=(0,-1),marks=dict(travel=[0,-.83],speed=.9396))

def rises(C):
    W=C.W;R=C.READY
    def up(name,cap,a0,b0,end,anchors,hold,*,yaw=0.,mirror=False,still=1.,marks=None):
        b=scene(W.kind,cap,a0,b0,yaw=yaw,mirror=mirror,at=b0,still=still)
        st=dict(R);st.update({k:v for k,v in hold.items() if k in ('Rw','Lw','slide','span')})
        a=C.act(name,seconds=end,stance=st)
        b=b.warp(a.times(),anchors)
        a.at(end*.42,**{k:v for k,v in hold.items() if k in ('Rw','Lw','slide','span')})
        a.at(end*.82,**shift(R,R=(0,-.03,.02),hip=tuple(np.add(R['hip'],[0,-.05,.0]))))
        a.at(end,**pose(R))
        a.perform(b,[(0,1),(end*.62,1),(end*.94,0),(end,0)],loose=[(0,0),(.16*end,.9),(.80*end,.9),(end,.0)])
        a.marks.update(footL=[round(end*.6,4)],footR=[round(end*.48,4)],**(marks or {}))
        a.lying=True
        return a
    up('get_up','140_08',1.9,5.6,1.55,[(0,0),(1.4,.45),(2.6,1.0),(3.3,1.40),(3.7,1.55)],C.BACK,yaw=0.)
    up('rise','77_16',1.70,3.55,.45,[(0,0),(1.0,.22),(1.7,.40),(1.85,.45)],C.PRONE,yaw=0.)

def downed(C):
    """Struck down but alive. Sinks to the ground once, then fights for breath."""
    W=C.W;R=C.READY
    intro,loop=1.0,2.8
    end=intro+loop
    b=scene(W.kind,'77_16',1.70,3.50,reverse=True,at=3.50,still=.7)
    a=C.act('down',seconds=end)
    t=a.times()
    n=b.n
    q=b.warp(t,[(0,0),(.30,.16),(1.0,.62),(1.62,.95),(1.75,intro)])
    # Hold the last frame, then breathe on it.
    hold=t>=intro
    u=(t-intro)/loop
    brea=np.where(hold,np.sin(TAU*2*u)*np.clip((t-intro)/.3,0,1)*np.clip((end-t)/.3,0,1),0.)
    ache=np.where(hold,np.sin(TAU*u)*1.,0.)
    for k,g in (('spine_02',1.2),('spine_03',2.2),('head',3.0)):
        q.R[k]=q.R[k]@rx(-g*brea)@rz(1.6*ache*(k=='head'))
    q.hip=q.hip+Y*(.004*brea)[:,None]
    P=C.PRONE
    for x in (.45*intro,intro,end):a.at(x,**{k:v for k,v in P.items() if k in ('Rw','Lw','slide','span')})
    a.perform(q,[(0,0),(.10,.5),(.26,1),(end,1)],loose=[(0,0),(.20,.9),(.62,.9),(.95,0),(end,0)])
    a.marks.update(loop=True,loopStart=round(intro,6),footL=[],footR=[])
    a.lying=True
    return a

def helps(C):
    """Kneel beside a friend, lay a hand on them, haul them back."""
    R=C.READY;K=C.KNEEL
    if not K:return
    a=C.act('revive',seconds=3.0)
    base=dict(hip=(-.02,.43,-.08),pel=(-12,12,0),chest=(-8,26,0),look=(0,-22));base.update(K)
    a.at(.22,**shift(R,R=(0,-.08,.02),hip=(-.02,.74,-.04),pel=(-18,14,0),chest=(-18,26,0),look=(0,-12)))
    a.at(.52,**base)
    h=np.asarray(base['hip'],float);c=np.asarray(base['chest'],float)
    keys=[('L','l'),('R','r')]
    for i,t in enumerate((.95,1.35,1.75,2.15)):
        s=1 if i%2==0 else -1
        ch=dict(base,hip=tuple(h+[.01*s,-.015 if s>0 else .01,.03*(s>0)]),chest=tuple(c+[4*s,6*(s>0),2*s]))
        for f in ('R','L'):
            # A planted weapon stays where it stands. Only the free hand works.
            if f in base and f not in C.STILL:ch[f]=tuple(np.add(base[f],[.0,-.03*(s>0),.02*(s>0)]))
        a.at(t,**ch)
    a.at(2.40,**dict(base,hip=tuple(h+[0,.05,.02])))
    a.at(2.74,**shift(R,R=(0,-.05,.02),hip=(-.02,.76,-.02),pel=(-20,10,0),chest=(-22,18,0),look=(0,-4)))
    a.at(3.0,**pose(R))
    x,z,y=feet(R,'r')
    f=a.feet
    f.step('r',.10,.42,x=x,z=z-.16,yaw=-10,lift=.03)
    f.step('l',.06,.34,x=.13,z=.27,yaw=6,lift=.04)
    f.step('r',2.50,2.86,x=x,z=z,yaw=y,lift=.04)
    f.step('l',2.62,2.94,x=feet(R,'l')[0],z=feet(R,'l')[1],yaw=feet(R,'l')[2],lift=.03)
    a.marks.update(footL=[],footR=[])
    a.kneel=('r',.40,2.52)
    return a

# ---- Holding a guard --------------------------------------------------------
def guards(C):
    """Blocks, a parry and a broken guard, all from the guard stance.

    A block is played in nine ticks, so its shock comes early and most of the
    return belongs to the crossfade.
    """
    G=C.GUARD;R=C.READY;k_=C.weight
    h=np.asarray(G['hip'],float);p=np.asarray(G['pel'],float);c=np.asarray(G['chest'],float);look=np.asarray(G.get('look',(0,2)),float)
    # Push of the blow on trunk and hands: sideways, down and back.
    blows=dict(f=(0.,-.35,-1.),l=(-1.,-.15,-.45),r=(1.,-.15,-.45),high=(.10,-1.,-.45))
    for k,(x,y,z) in blows.items():
        a=C.act('guard_hit_'+k,G,seconds=.36)
        shove=dict(R=(.04*x,.04*y+.012,.07*z),L=(.10*x,.075*y,.115*z))
        a.at(.065,**shift(G,hip=tuple(h+np.array([.055*x,-.030+.05*min(y,-.2),.075*z])/k_),pel=tuple(p+np.array([-9*x,-3*z-2,5*x])/k_),chest=tuple(c+np.array([-13*x,7*z-6*y*(k=='high'),9*x])/k_),look=tuple(look+[-6*x,-5]),**shove))
        a.at(.165,**shift(G,R=(-.010*x,-.012,.010),L=(-.012*x,-.012,.022),hip=tuple(h+np.array([.022*x,-.034,-.018])/k_),pel=tuple(p+np.array([-2*x,3,1*x])),chest=tuple(c+np.array([-3*x,6,2*x])),look=tuple(look+[-1*x,-2])))
        a.back()
        s='r' if k!='l' else 'l'
        x0,z0,y0=feet(G,s)
        a.feet.step(s,.015,.105,x=x0+.05*x,z=z0-.075*(k in ('f','high')),lift=.018).step(s,.19,.33,x=x0,z=z0,lift=.018)
        a.marks.update(footL=[.1] if s=='l' else [],footR=[.1] if s=='r' else [])
    C.acts['guard_hit']=C.acts['guard_hit_f']
    a=C.act('perfect_guard',G,seconds=.42)
    out=C.PARRY or dict(R=(-.02,-.01,-.05),L=(.05,.06,.15))
    a.at(.055,**shift(G,R=(-.01,-.01,-.03),L=(-.03,-.03,-.06),hip=tuple(h+[-.01,-.022,-.035]),pel=tuple(p+[-5,1,0]),chest=tuple(c+[-9,1,-2])))
    a.at(.125,**shift(G,hip=tuple(h+[.015,.010,.075]),pel=tuple(p+[13,1,1]),chest=tuple(c+[24,-3,3]),look=tuple(look+[0,1]),**out))
    a.at(.186,**shift(G,hip=tuple(h+[.017,.008,.085]),pel=tuple(p+[14,1,1]),chest=tuple(c+[27,-3,3]),look=tuple(look+[0,1]),**{k:tuple(np.multiply(v,1.08)) if k in 'RL' else v for k,v in out.items()}))
    a.at(.30,**shift(G,R=(0,-.01,0),L=(.012,.012,.03),hip=tuple(h+[.004,-.012,.025]),pel=tuple(p+[4,2,0]),chest=tuple(c+[6,2,1])))
    a.back()
    x0,z0,y0=feet(G,'l')
    a.feet.step('l',.03,.120,z=z0+.12,lift=.03).step('l',.24,.39,z=z0,lift=.02)
    a.marks.update(contact=.125,activeEnd=.186,footL=[.12],footR=[])
    a=C.act('guard_break',G,seconds=.90)
    burst=C.BURST or dict(R=(-.10,.02,-.12),L=(.30,.12,-.16))
    a.at(.065,**shift(G,hip=tuple(h+[-.02,-.01,-.13]),pel=tuple(p+[10,-7,-2]),chest=tuple(c+[26,-20,-5]),look=(6,-14),**{k:tuple(np.multiply(v,.8)) if k in 'RL' else v for k,v in burst.items()}))
    a.at(.17,**shift(G,hip=tuple(h+[-.01,-.03,-.20]),pel=tuple(p+[16,-9,-3]),chest=tuple(c+[38,-22,-7]),look=(5,-15),**burst))
    S=C.SLUMP or R
    a.at(.40,**shift(S,R=(-.02,.02,-.02),L=(.03,.0,.0),hip=tuple(np.add(S['hip'],[.02,-.01,-.03])),look=(3,-14)))
    a.at(.62,**shift(S,R=(0,.03,0),L=(0,.04,.02),hip=tuple(np.add(S['hip'],[0,.02,.02])),chest=tuple(.55*np.asarray(S['chest'],float)+.45*np.asarray(R['chest'],float)),look=(1,-6)))
    a.at(.90,**pose(R))
    f=a.feet
    for s_,t0,t1,dz in (('r',.03,.20,-.22),('l',.17,.36,-.16)):
        x0,z0,y0=feet(G,s_);f.step(s_,t0,t1,x=x0+.03*(1 if s_=='l' else -1),z=z0+dz,yaw=y0,lift=.05)
    for s_,t0,t1 in (('r',.46,.66),('l',.64,.84)):
        x0,z0,y0=feet(R,s_);f.step(s_,t0,t1,x=x0,z=z0,yaw=y0,lift=.035)
    a.marks.update(travel=[0,-.565],speed=.6277,footL=[.36],footR=[.20])

def charges(C,intro=.24,loop=1.0):
    """Sink into the loaded stance once, then strain against it."""
    H=C.CHARGE;R=C.READY
    if not H:return
    a=C.act('charge',seconds=intro+loop)
    h=np.asarray(H['hip'],float);p=np.asarray(H['pel'],float);c=np.asarray(H['chest'],float)
    for u in np.linspace(0,1,9):
        s_=np.sin(TAU*u);b=np.sin(3*TAU*u);q=1-np.cos(TAU*u)
        a.at(intro+loop*u,**shift(H,R=(.0015*b,.002*s_,-.006*q+.002*b),L=(.002*b,.003*s_,.004*q),hip=tuple(h+[.004*s_,-.006*q,-.010*q]),pel=tuple(p+[-1.2*q,.2*s_,0]),chest=tuple(c+[-2.2*q+.4*b,.6*q,.3*b])))
    f=a.feet
    for s_,t0,t1 in (('r',.02,.17),('l',.10,.235)):
        x0,z0,y0=feet(H,s_);f.step(s_,t0,t1,x=x0,z=z0,yaw=y0,lift=.03)
    a.marks.update(loop=True,loopStart=round(intro,6),footL=[.235],footR=[.17])

# ---- Evading ----------------------------------------------------------------
def dodges(C,far=3.8):
    """A low spring. One leg fires, both land under a sinking hip."""
    R=C.READY
    c=np.asarray(R['chest'],float);p=np.asarray(R['pel'],float);h=np.asarray(R['hip'],float)
    end=.5
    lf,rf=feet(R,'l'),feet(R,'r')
    plans=dict(
        dodge_f=((0,1),'l','r'),dodge_b=((0,-1),'l','r'),dodge_l=((1,0),'r','l'),dodge_r=((-1,0),'l','r'))
    for name,((dx,dz),push,lead) in plans.items():
        a=C.act(name,seconds=end,travel=(far*dx,far*dz))
        tuck=dict(R=(.02,-.07,.05),L=(-.02,-.10,-.02))
        lean=np.array([0,26*max(dz,0)+14*(dz<0)+16*abs(dx),-15*dx])
        grips=lambda k:{f:tuple(np.multiply(v,k)) for f,v in tuck.items()}
        a.at(.05,**shift(R,hip=tuple(h+[.10*dx,-.11,.12*dz]),pel=tuple(p*.7+.5*lean),chest=tuple(c*.85+lean),look=(0,-2),**grips(1)))
        a.at(.15,**shift(R,hip=tuple(h+[.06*dx,-.06,.08*dz]),pel=tuple(p*.6+.6*lean),chest=tuple(c*.7+1.2*lean),**grips(1.5)))
        a.at(.275,**shift(R,hip=tuple(h+[-.02*dx,-.20,-.02*dz]),pel=tuple(p*.7+[0,9+7*max(dz,0),2*dx]),chest=tuple(c*.8+[0,16+8*max(dz,0),-2*dx]),**grips(1.6)))
        a.at(.39,**shift(R,hip=tuple(h+[-.05*dx,-.14,-.05*dz]),pel=tuple(p*.9+[0,4,3*dx]),chest=tuple(c*.95+[0,10,5*dx]),**grips(.8)))
        a.back()
        f=a.feet
        d=np.array([dx,dz],float)
        v=far/end
        rel=lambda s:np.array(feet(R,s)[:2],float)
        # Push, fly, land running on the leading leg, gather on the other.
        up,down,leave=.055,.235,.335
        last=float(np.clip(end-(.44-rel(push)@d)/v,.38,.46))
        side=rel(lead)-d*(rel(lead)@d)
        spot=side+d*(v*down+.40)
        f.step(lead,.004,down,x=spot[0],z=spot[1],yaw=feet(R,lead)[2]*(.4 if dz else .8),lift=.12)
        g=rel(push)+far*d
        f.step(push,up,last,x=g[0],z=g[1],yaw=feet(R,push)[2],lift=.17)
        g=rel(lead)+far*d
        f.step(lead,leave,.494,x=g[0],z=g[1],yaw=feet(R,lead)[2],lift=.08)
        a.marks.update(footL=[down if lead=='l' else last],footR=[down if lead=='r' else last])
    C.acts['dodge']=C.acts['dodge_f']

def common(C,only=None):
    KIND[0]=C.W.kind;PLATE[0]=C.W.plate
    for f in (stands,walks,pushes,hits,slump,falls,rises,downed,helps,guards,charges,dodges):
        if only and f.__name__ not in only:continue
        if f is slump and not C.SLUMP:continue
        f(C)
    # Names of the first game, kept for old callers.
    alias=dict(walk='walk_f',run='run_f',walk_back='walk_b',strafe_l='run_l',strafe_r='run_r',hit_light='hit_light_f',hit_heavy='hit_heavy_f',death='death_front')
    for k,v in alias.items():
        if v in C.acts:C.acts[k]=C.acts[v]
