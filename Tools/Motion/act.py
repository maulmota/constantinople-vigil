"""Author a fighting action from a few honest poses, footsteps and captures.

A pose is a dict in the fighter's root frame (metres, degrees):

    hip    (x,y,z) of the pelvis              pel    (yaw,pitch,bank)
    chest  (yaw,pitch,bank)                   look   (yaw,pitch) of the gaze
    R, L   grip centre of each hand           Rw, Lw (yaw,elev,roll) of its prop
    slide  metres the haft moves through the right fist
    span   distance from the right grip to the left on a two-handed haft
    Re, Le elbow hints in chest space

Yaw turns to the fighter's left, pitch leans forward, bank tips the crown to
the fighter's right. `aim(yaw,elev,roll)` is the direction of a haft: yaw 0 and
elev 0 point straight ahead, elev 90 points up. Later poses inherit earlier
fields, so only write what changes.

The body leads and the hands follow: hips, chest and head keys are shifted
earlier by a share of the wind-up. Hands and weapons land on their own times,
so contact ticks and reach never move.
"""
from arms import *
from posing import aim,timeline
from scipy.interpolate import Akima1DInterpolator
from weapons import original_props,palm,grip as grip_point

VEC=dict(hip=3,pel=3,chest=3,look=2,R=3,Rw=3,L=3,Lw=3,slide=1,span=1,Re=3,Le=3,heel=2,crown=1)
LEAD=dict(hip=1.,pel=1.,chest=.45,look=.8,crown=.4,heel=.6)
DEFAULT=dict(look=(0.,0.),slide=(0.,),span=(0.,),heel=(0.,0.),crown=(0.,))

def spline(times,values,q,hold=()):
    """Modified Akima: passes keys with speed, without wild overshoot."""
    times=np.asarray(times,float)
    values=np.asarray(values,float)
    if len(times)==1:return np.broadcast_to(values[0],(len(q),values.shape[1])).copy()
    if len(times)==2:
        f=ramp(q,times[0],times[1])[:,None]
        return values[0]*(1-f)+values[1]*f
    # Rest softly at both ends of an action.
    pad=.06*(times[-1]-times[0])
    T=np.r_[times[0]-pad,times,times[-1]+pad]
    V=np.r_[values[:1],values,values[-1:]]
    return Akima1DInterpolator(T,V,axis=0,method='makima')(np.clip(q,times[0],times[-1]))

def spline_rot(times,mats,q):
    qs=qtrack(np.asarray(mats))
    if len(times)==1:return np.broadcast_to(mats[0],(len(q),3,3)).copy()
    return qmat(unit(spline(times,qs,q)))

class Feet:
    """Footsteps in the world. Steps have a start, a landing and a new place."""
    def __init__(self,kind,left,right):
        b=rig(kind).bind
        self.kind,self.b=kind,b
        self.plan={'l':[(None,None,*left,0.)],'r':[(None,None,*right,0.)]}

    def step(self,side,t0,t1,x=None,z=None,yaw=None,lift=.07):
        last=self.plan[side][-1]
        self.plan[side].append((t0,t1,last[2] if x is None else x,last[3] if z is None else z,last[4] if yaw is None else yaw,lift))
        return self

    def pivot(self,side,t0,t1,yaw):
        """Turn on the ball of the foot without leaving the floor."""
        last=self.plan[side][-1]
        # Keep the ball in place while the ankle swings around it.
        ball=self.b['ball_'+side]-self.b['foot_'+side]
        p=np.array([last[2],0,last[3]])
        hub=p+ry(np.array(last[4],float))@(ball*[1,0,1])
        new=hub-ry(np.array(yaw,float))@(ball*[1,0,1])
        self.plan[side].append((t0,t1,new[0],new[2],yaw,-1.))
        return self

    def solve(self,t,root):
        """Flat ankle position, yaw and swing pitch for both feet, minus root."""
        out={}
        for s in 'lr':
            plan=self.plan[s]
            _,_,x,z,yaw,_=plan[0]
            P=np.tile([x,self.b['foot_'+s][1],z],(len(t),1)).astype(float)
            W=np.full(len(t),float(yaw))
            pitch=np.zeros(len(t))
            for t0,t1,x1,z1,y1,lift in plan[1:]:
                u=np.clip((t-t0)/(t1-t0),0.,1.)
                live=t>t0
                if lift<0:
                    f=u*u*(3-2*u)
                    start=P[max(0,np.searchsorted(t,t0,side='right')-1)].copy()
                    sy=W[max(0,np.searchsorted(t,t0,side='right')-1)]
                    P[live]=start+(np.array([x1,start[1],z1])-start)*f[live,None]
                    W[live]=sy+(y1-sy)*f[live]
                    continue
                k=max(0,np.searchsorted(t,t0,side='right')-1)
                start=P[k].copy();sy=W[k]
                # Peel, swing late, then set the foot down with little drift.
                f=np.clip((u-.10)/.84,0,1);f=f*f*f*(f*(6*f-15)+10)
                r0=np.array([np.interp(t0,t,root[:,i]) for i in range(3)]);r1=np.array([np.interp(t1,t,root[:,i]) for i in range(3)])
                aim_=np.array([x1,start[1],z1])
                P[live]=start+(aim_-start)*f[live,None]
                if np.hypot(*(r1-r0)[[0,2]])>.8:
                    # At speed a swinging leg moves with the body, not the road.
                    e=np.clip(u,0,1);e=e*e*(3-2*e)
                    q=root+(start-r0)*(1-e)[:,None]+(aim_-r1)*e[:,None]
                    q[:,1]=start[1]
                    now=live&(t<t1)
                    P[now]=q[now]
                W[live]=sy+(y1-sy)*f[live]
                arc=np.sin(np.pi*np.clip(u,0,1)**.86)
                P[:,1]+=lift*arc*(live&(t<t1))
                far=np.hypot(x1-start[0],z1-start[2])
                fwd=np.sign((z1-start[2])*np.cos(np.radians(sy))+(x1-start[0])*np.sin(np.radians(sy))+1e-9)
                swing=np.where(u<.45,np.sin(np.pi*u/.45*.98)*30.,-np.sin(np.pi*(u-.45)/.55)*16.*max(fwd,0.))
                pitch+=swing*min(1.,far/.35)*(live&(t<t1))
            P=P-root
            out[s]=(P,W,pitch)
        return out

def heel_peel(d,s,flat,yaw,pitch,R,hip,slack=.004,extra=None):
    """Raise a planted heel about the ball when the leg runs out of length."""
    b=d.b
    off=mv(R,b['thigh_'+s]-b['pelvis'])
    H=hip+off
    _,cap=d.limits('thigh_'+s,'calf_'+s,'foot_'+s,False)
    cap-=slack
    ball=b['ball_'+s]-b['foot_'+s]
    Ry=ry(yaw)
    hub=flat+mv(Ry,np.broadcast_to(ball,flat.shape))
    grid=np.arange(0.,66.,1.5)
    need=np.zeros(len(yaw))
    best=np.full(len(yaw),np.inf)
    done=np.zeros(len(yaw),bool)
    for a in grid:
        A=hub-mv(Ry@rx(np.full(len(yaw),a)),np.broadcast_to(ball,flat.shape))
        gap=norm(H-A)
        ok=(gap<=cap)&~done
        need[ok]=a;done|=ok
        better=~done&(gap<best)
        need[better]=a;best=np.minimum(best,gap)
    if extra is not None:need=np.maximum(need,extra)
    if len(need)>7:need=np.maximum(gaussian_filter1d(need,2.),need*.85)
    ang=need+np.maximum(pitch,0.)
    toe_up=np.minimum(pitch,0.)
    A=hub-mv(Ry@rx(ang),np.broadcast_to(ball,flat.shape))
    foot=Ry@rx(ang+toe_up)
    toe=Ry@rx(toe_up)
    return A,foot,toe,ang

class Fighter:
    """Grip anatomy of one fighter: which hand holds what, and how."""
    def __init__(self,kind,props=None):
        self.kind=kind
        self.b=rig(kind).bind
        self.hold={}
        props=props or {}
        if not props:
            if kind in NEW:props={k:v for k,v in outfit(kind).items() if k in ('primary','secondary')}
            else:props=original_props(kind)
        self.main='r'               # the hand that owns the weapon
        self.fixed={}               # rotation of the shipped model in each hand
        for key,p in props.items():
            s=p['bone'][-1]
            if key=='primary':self.main=s
            self.hold[s]=Hold(kind,s,p['offset'],p['rotation'])
            self.fixed[s]=self.hold[s].Q.copy()
        self.two=False
        self.rolls={'r':None,'l':None}
        self.fingers={}
        self.pace=1.
        self.plate=''
        self.memory={}      # solved stances, by pose
        self.home=None      # the stance every other one keeps its fists near
        self.trunk=(.185,.135)
        self.disc=.43                # shield radius
        self.shaft=None              # prop length behind and ahead of the fist

    def frame(self,side,v):
        """A haft points along (yaw,elev) and rolls. A shield faces (yaw,pitch,bank)."""
        if side in self.plate:return turn(v[:,0],v[:,1],v[:,2])
        return aim(v[:,0],v[:,1],v[:,2])

    def clear(self,side,g,F,slide=None,gap=.014):
        """Tilt a prop just enough to keep it above the floor."""
        room=np.maximum(g[:,1]-gap,.001)
        if side in self.plate:
            n_=F[:,:,2]
            need=np.sqrt(np.maximum(0.,1.-np.minimum(1.,room/self.disc)**2))    # smallest |n.y|
            have=n_[:,1]
            s=np.where(have<0,-1.,1.)
            short=np.arcsin(np.clip(need,0,1))-np.arcsin(np.clip(np.abs(have),0,1))
            turn_=np.maximum(0.,short)*s
            ax=np.cross(n_,np.broadcast_to(Y,n_.shape));ax=ax/np.maximum(norm(ax),1e-6)[:,None]
            return unrotvec(ax*turn_[:,None])@F
        if self.shaft is None:return F
        y=F[:,:,1];off=slide if slide is not None and self.kind=='martim' else 0.
        front,rear=self.shaft[1]+off,self.shaft[0]-off
        e=np.arcsin(np.clip(y[:,1],-1,1))
        lo=-np.arcsin(np.clip(room/front,0,1));hi=np.arcsin(np.clip(room/rear,0,1))
        want=np.clip(e,np.minimum(lo,hi),np.maximum(lo,hi))
        ax=np.cross(y,np.broadcast_to(Y,y.shape));m=norm(ax)
        ax=ax/np.maximum(m,1e-6)[:,None]
        return unrotvec(ax*np.where(m>1e-4,want-e,0.)[:,None])@F

    def support(self,side='l'):
        """Second hand on the same haft."""
        self.two=True
        self.hold[side]=Hold(self.kind,side,grip_point(self.kind,side),palm(self.kind,side))
        return self

class Act:
    def __init__(self,who,name,stance,*,ms=None,seconds=None,step=0.,travel=None,pace='even',loop=False,marks=None,lead=None,feet=None,rate=60.):
        self.who,self.name,self.kind=who,name,who.kind
        self.stance=dict(DEFAULT,**stance)
        self.loop=loop
        self.marks=dict(marks or {})
        if ms:
            w,a,r_=[x/1000. for x in ms]
            self.w,self.a,self.r=w,a,r_
            self.end=round(w+a+r_,6)
            self.marks.update(contact=round(w,6),activeEnd=round(w+a,6))
        else:
            self.end=seconds
            self.w=self.a=None
        self.marks.update(duration=round(self.end,6),loop=loop)
        self.step=step
        if step:self.marks['travel']=[0,step]
        self.lead=(min(.055,.22*self.w) if self.w else 0.) if lead is None else lead
        self.keys=[(0.,dict(self.stance))]
        f=feet or stance['feet']
        self.feet=Feet(self.kind,*f)
        self.layers=[]
        self.hit=None
        self.stride=None
        self.show=None
        self.travel=travel;self.pace=pace
        self.route=None             # own root path, seconds -> (n,3)
        self.aims={}                # keys whose haft was pointed at a target
        if travel is not None:self.marks['travel']=[round(float(v),4) for v in travel]

    # -- authoring --------------------------------------------------------
    def at(self,t,**change):
        """A pose at t seconds. Fields not given come from the previous pose."""
        p=dict(self.keys[-1][1]);p.update(change)
        self.keys.append((float(t),p))
        return self

    def back(self,t=None,**change):
        """Return to the opening stance."""
        p=dict(self.stance);p.update(change)
        self.keys.append((self.end if t is None else t,p))
        return self

    def aim(self,t,target,tip,**change):
        """A pose whose haft points from the right grip at a world target."""
        p=dict(self.keys[-1][1]);p.update(change)
        v=np.asarray(target,float)-np.asarray(p['R'],float)
        length=float(np.linalg.norm(v))
        yaw=np.degrees(np.arctan2(v[0],v[2]));elev=np.degrees(np.arcsin(v[1]/length))
        last=self.keys[-1][1].get('Rw',(yaw,elev,0.))
        while yaw-last[0]>180.:yaw-=360.
        while yaw-last[0]<-180.:yaw+=360.
        change.update(Rw=(yaw,elev,change.get('roll',last[2])))
        change.pop('roll',None)
        self.aims[len(self.keys)]=(np.asarray(target,float),tip)
        if 'slide' not in change:change['slide']=length-tip
        return self.at(t,**change)

    def strike(self,target,tip,*,t0=None,t1=None,ease=(.05,.08),slides=True):
        """Hold the tip exactly on target(t) for the active window."""
        self.hit=dict(target=target,tip=tip,t0=self.w if t0 is None else t0,t1=self.w+self.a if t1 is None else t1,ease=ease,slides=slides)
        return self

    def capture(self,body,w,parts=('torso','hip'),gain=1.):
        """Layer a captured body, already warped to clip time. w: (N,) or [(t,w)]."""
        self.layers.append((body,w,parts,gain))
        return self

    def perform(self,body,w,hands='rl',reach=.075,feet=True,loose=None):
        """Give the whole body to a capture by w = [(t,weight)].

        Hands follow the captured wrists. Props keep the angles keyed here, so
        a shield can lie down with its owner instead of cutting the floor.
        loose: [(t,weight)] of props that follow a relaxed wrist in mid-fall.
        """
        self.loose=loose
        self.show=(body,w,hands,reach,feet)
        return self

    def legs(self,body,w):
        """Blend the hips' rise and both feet towards a captured stride."""
        self.stride=(body,w)
        return self

    def root(self,t):
        """The rules move the fighter forward evenly through the wind-up."""
        if self.route is not None:return self.route(t)
        if self.travel is not None:
            u=np.clip(t/self.end,0,1)
            u=dict(even=u,start=u**1.6,stop=1-(1-u)**1.8)[self.pace]
            return np.stack([u*self.travel[0],u*0,u*self.travel[1]],-1)
        z=self.step*np.clip(t/self.w,0,1) if self.step else np.zeros(len(t))
        return np.stack([z*0,z*0,z],-1)

    # -- solve ------------------------------------------------------------
    def times(self):
        extra=[k for k,_ in self.keys]
        if self.w is not None:
            return timeline(self.end,extra,fast=[max(0.,self.w-.05),self.w+self.a+.03])
        return timeline(self.end,[]) if self.loop else timeline(self.end,extra)

    def track(self,field,t,lead=0.):
        ks=[(k,np.atleast_1d(np.asarray(p[field],float))) for k,p in self.keys if field in p]
        T=np.array([k for k,_ in ks]);V=np.array([v for _,v in ks])
        if lead and len(T)>2:
            shift=np.full(len(T),lead)
            shift[0]=shift[-1]=0.
            T=np.maximum.accumulate(T-shift)
            for i in range(1,len(T)):T[i]=max(T[i],T[i-1]+.012)
        return T,V

    def solve(self):
        t=self.times();n=len(t)
        who=self.who
        body=Body(self.kind,t)
        L=self.lead
        body.hip=spline(*self.track('hip',t,L*LEAD['hip']),t)
        rot=lambda f:spline_rot(*(lambda T,V:(T,turn(V[:,0],V[:,1],V[:,2])))(*self.track(f,t,L*LEAD[f])),t)
        P=rot('pel');C=rot('chest')
        look=spline(*self.track('look',t,L*LEAD['look']),t)
        tilt=spline(*self.track('crown',t,L*LEAD['crown']),t)[:,0]
        body.R['pelvis']=P
        for k,f in (('spine_01',.30),('spine_02',.66)):body.R[k]=mix_rot(P,C,f)
        body.R['spine_03']=C
        for b_,w,parts,gain in self.layers:
            b_=b_.at(t) if len(b_.t)!=n or np.max(np.abs(b_.t-t))>1e-6 else b_
            w=np.interp(t,*zip(*w)) if isinstance(w,(list,tuple)) else np.broadcast_to(w,(n,))
            w=w*gain
            if 'torso' in parts:
                for k in ('pelvis','spine_01','spine_02','spine_03'):body.R[k]=mix_rot(body.R[k],b_.R[k],w)
            if 'delta' in parts:
                # Add only how the capture moves away from its first frame.
                for k in ('pelvis','spine_01','spine_02','spine_03'):
                    body.R[k]=unrotvec(rotvec(b_.R[k]@b_.R[k][0].T)*w[:,None])@body.R[k]
            if 'hip' in parts:body.hip=mix(body.hip,b_.hip,w)
            if 'sway' in parts:body.hip=body.hip+(b_.hip-b_.hip[0])*w[:,None]
        e=euler(body.R['spine_03'])
        # The gaze stays on the enemy while the trunk works under it.
        body.R['head']=turn(look[:,0]+.14*e[:,0],look[:,1]+.16*e[:,1],.22*e[:,2]+tilt)
        body.R['neck_01']=mix_rot(body.R['spine_03'],body.R['head'],.55)
        d=Doll(self.kind,t,loop=self.loop)
        root=self.root(t)
        plan=self.feet.solve(t,root)
        extra=spline(*self.track('heel',t,L*.6),t)
        hip=np.array(body.hip)
        for i,s in enumerate('lr'):
            flat,yaw,pitch=plan[s]
            A,foot,toe,ang=heel_peel(d,s,flat,yaw,pitch,body.R['pelvis'],hip,extra=np.maximum(0.,extra[:,i]))
            body.foot[s],body.footR[s],body.toe[s]=A,foot,toe
            py=euler(body.R['pelvis'])[:,0]
            ky=yaw*.68+py*.32+SIDE[s]*6.
            body.knee[s]=mv(ry(ky),np.broadcast_to([0.,.04,1.],(n,3)))
        if self.show:
            b_,w,_,_,feet=self.show
            if len(b_.t)!=n or np.max(np.abs(b_.t-t))>1e-6:
                b_=b_.at(t);self.show=(b_,)+self.show[1:]
            w=np.interp(t,*zip(*w)) if isinstance(w,(list,tuple)) else np.broadcast_to(w,(n,))
            for k in TORSO:body.R[k]=mix_rot(body.R[k],b_.R[k],w)
            body.hip=mix(body.hip,b_.hip,w)
            if feet:
                for s in 'lr':
                    body.foot[s]=mix(body.foot[s],b_.foot[s],w);body.knee[s]=unit(mix(body.knee[s],b_.knee[s],w))
                    body.footR[s]=mix_rot(body.footR[s],b_.footR[s],w);body.toe[s]=mix_rot(body.toe[s],b_.toe[s],w)
            self.share=w
        if self.stride:
            b_,w=self.stride
            w=np.interp(t,*zip(*w)) if isinstance(w,(list,tuple)) else np.broadcast_to(w,(n,))
            low=b_.hip[:,1]-np.median(b_.hip[:,1])
            body.hip=body.hip+Y*(low*w)[:,None]
            for s in 'lr':
                body.foot[s]=mix(body.foot[s],b_.foot[s],w);body.knee[s]=mix(body.knee[s],b_.knee[s],w)
                body.footR[s]=mix_rot(body.footR[s],b_.footR[s],w);body.toe[s]=mix_rot(body.toe[s],b_.toe[s],w)
        body.lower(d)
        self.body=body
        self.arms(d,t)
        d.fk()
        self.d=d
        return d

    def stance_id(self):return pose_id(self.keys[0][1])

    def slide_at(self,t):return spline(*self.track('slide',t),t)[:,0]

    def anchors(self):
        """Arm solutions of the first and last pose, shared by all actions."""
        if self.loop or getattr(self,'still',False):return {},{}
        out=({},{})
        for i,(k,p) in ((0,self.keys[0]),(-1,self.keys[-1])):
            sol=stance_arms(self.who,p)
            for j,s in enumerate('rl'):
                if s in sol:out[j][i]=sol[s]
        return out

    def arms(self,d,t):
        who=self.who
        pr,pl=self.anchors()
        home=stance_arms(who,who.home) if who.home and getattr(self,"still",False) and self.stance_id()!=pose_id(who.home) else {}
        near=lambda s:(home[s]['roll'],.06) if s in home else None
        self.arm={}
        C=d.world['spine_03'];c=d.pos['spine_03']
        carry={}
        def place(field,rot,side):
            T,V=self.track(field,t)
            Tw,Vw=self.track(rot,t)
            Ck=resample(t,C,T);ck=resample(t,c,T)
            local=mv(tr(Ck),V-ck)
            g=c+mv(C,spline(T,local,t))
            Fk=tr(resample(t,C,Tw))@who.frame(side,Vw)
            F=C@spline_rot(Tw,Fk,t)
            if self.show and side in self.show[2]:
                b_=self.show[0]
                shoulder=d.origin('upperarm_'+side) if d.world.get('clavicle_'+side) is not None else c
                arm=b_.wrist[side]
                g=mix(g,shoulder+arm+unit(arm)*self.show[3],self.share)
                if self.loose:
                    free_arm(d,b_,side)
                    # A long haft in a limp hand would whirl. A shield may not fold the wrist.
                    k=1. if side in who.plate else .35
                    F=mix_rot(F,d.world['hand_'+side]@who.hold[side].Q,k*np.interp(t,*zip(*self.loose))*self.share)
            return g,who.clear(side,g,F,self.slide_at(t) if side=='r' else None)
        g,F=place('R','Rw','r') if 'R' in self.stance else (None,None)
        hint=lambda f:spline(*self.track(f,t),t) if f in self.stance or any(f in p for _,p in self.keys) else None
        if g is not None:
            slide=self.slide_at(t)
            if self.hit:
                h=self.hit
                q=h['target'](t) if callable(h['target']) else np.broadcast_to(np.asarray(h['target'],float),(len(t),3))
                v=q-g;length=norm(v);v=v/length[:,None]
                w=ramp(t,h['t0']-h['ease'][0],h['t0'])*(1-ramp(t,h['t1'],h['t1']+h['ease'][1]))
                y=F[:,:,1];c=np.cross(y,v);sn=norm(c);cs=np.sum(y*v,-1)
                F=unrotvec(c/np.maximum(sn,1e-9)[:,None]*(np.arctan2(sn,cs)*w)[:,None])@F
                if h['slides']:slide=mix(slide[:,None],(length-h['tip'])[:,None],w)[:,0]
            self.slide=slide
            self.frame=F;self.grip=g
            self.arm['r']=solve_arm(d,'r',g,F,who.hold['r'],rolls=who.rolls['r'],bias=hint('Re'),trunk=who.trunk,pin=pr,near=near('r'))
        if who.two:
            span=spline(*self.track('span',t),t)[:,0]
            g2=g+F[:,:,1]*span[:,None]
            self.arm['l']=solve_arm(d,'l',g2,F,who.hold['l'],rolls=who.rolls['l'] if who.rolls['l'] is not None else np.arange(-150,151,15.),bias=hint('Le'),trunk=who.trunk,pin=pl,near=near('l'))
        elif 'L' in self.stance and 'l' in who.hold:
            g2,F2=place('L','Lw','l')
            self.grip2,self.frame2=g2,F2
            self.arm['l']=solve_arm(d,'l',g2,F2,who.hold['l'],rolls=who.rolls['l'],bias=hint('Le'),trunk=who.trunk,pin=pl,near=near('l'))
        self.finish(d)

    def finish(self,d):
        for j,q in self.who.fingers.items():d.loc[j]=d.m(qmat(q))
        d.fresh=.92 if not getattr(self,'lying',False) else .55
        d.drape()
        d.fk()

class Drink(Act):
    """The right hand leaves its weapon, takes a flask from the belt and drinks.

    Keys move the weapon as usual: hand it over or stand it on the floor before
    `leave`, keep it still, and bring it back after `take`. flask is a list of
    (t,'belt'|'mouth'|(x,y,z) in chest space, (yaw,elev)). The two hand tracks
    are blended, so the fist opens on one prop and closes on the other.
    """
    lip=.066
    def pour(self,hold,flask,*,leave,grab,drop,take,mouth,belt=(-.20,.015,.05),rolls=None):
        self.sip=dict(hold=hold,flask=flask,times=(leave,grab,drop,take),mouth=np.asarray(mouth,float),belt=np.asarray(belt,float),rolls=np.arange(-180,180,15.) if rolls is None else rolls)
        return self

    def arms(self,d,t):
        super().arms(d,t)
        q=self.sip;n=len(t)
        d.prop=getattr(d,'prop',{})
        if hasattr(self,'frame'):
            d.prop['primary']=(self.grip+self.frame[:,:,1]*self.slide[:,None],self.frame.copy())
        d.fk()
        first=(d.pos['hand_r'].copy(),d.world['hand_r'].copy())
        C=d.world['spine_03'];c=d.pos['spine_03'];P=d.world['pelvis'];p0=d.pos['pelvis']
        T=np.array([k[0] for k in q['flask']])
        F=[];V=[]
        for k,where,ang in q['flask']:
            i=int(np.argmin(np.abs(t-k)))
            if where=='belt':
                M=P[i]@aim(np.array([ang[0]]),np.array([ang[1]]),np.array([0.]))[0]
                g=p0[i]+P[i]@q['belt']
            else:
                M=aim(np.array([ang[0]]),np.array([ang[1]]),np.array([0.]))[0]
                g=d.pos['head'][i]+d.world['head'][i]@q['mouth']-M[:,1]*self.lip if where=='mouth' else c[i]+C[i]@np.asarray(where,float)
            V.append(C[i].T@(g-c[i]));F.append(C[i].T@M)
        g=c+mv(C,spline(T,np.array(V),t))
        F=C@spline_rot(T,np.array(F),t)
        # The flask hangs on the belt until the hand has it.
        leave,grab,drop,take=q['times']
        hung=np.where(t<=grab,1.,np.where(t>=drop,1.,0.))
        for side in (t<=grab,t>=drop):
            if side.any():
                i=np.flatnonzero(side)[-1 if side is not None and side[0] else 0]
                rel=P[i].T@(g[i]-p0[i]);R_=P[i].T@F[i]
                g[side]=p0[side]+mv(P[side],np.broadcast_to(rel,(side.sum(),3)));F[side]=P[side]@R_
        solve_arm(d,'r',g,F,q['hold'],rolls=q['rolls'],trunk=self.who.trunk)
        d.fk()
        second=(d.pos['hand_r'].copy(),d.world['hand_r'].copy())
        w=ramp(t,leave,grab)*(1-ramp(t,drop,take))
        local=mix(mv(tr(C),first[0]-c),mv(tr(C),second[0]-c),w)
        bow=np.sin(np.pi*w)
        local=local+np.stack([-.05*bow,-.0*bow,.03*bow],-1)
        H=C@mix_rot(tr(C)@first[1],tr(C)@second[1],w)
        free=Hold(self.kind,'r',np.zeros(3),np.eye(3))
        self.arm['r']=solve_arm(d,'r',c+mv(C,local),H,free,trunk=self.who.trunk)
        d.lean.pop('r',None)
        # Exact contact while held, on the belt otherwise.
        hw=ramp(t,grab-.001,grab)*(1-ramp(t,drop,drop+.001))
        d.fk()
        hold=q['hold']
        rel=tr(second[1])@F;off=mv(tr(second[1]),g-second[0])
        g=mix(g,d.pos['hand_r']+mv(d.world['hand_r'],off),hw);F=mix_rot(F,d.world['hand_r']@rel,hw)
        d.prop['flask']=(g,F)
        self.finish(d)

def pose_id(pose):
    return tuple((k,tuple(np.round(np.ravel(v),4))) for k,v in sorted(pose.items()) if k in ('hip','pel','chest','R','Rw','L','Lw','Re','Le'))

def stance_arms(who,pose):
    """Solve one held pose and remember its elbow swivel and fist roll."""
    key=pose_id(pose)
    if key not in who.memory:
        a=Act(who,'stance',{k:v for k,v in pose.items()},seconds=.1)
        a.still=True
        a.solve()
        who.memory[key]={s:dict(phi=float(np.median(v['phi'])),roll=float(np.median(v['roll']))) for s,v in a.arm.items()}
    return who.memory[key]

