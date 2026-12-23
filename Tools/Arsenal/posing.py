"""Offline arm and leg solving with the bind lengths in the shipped rigs.

All arrays are time-major. We solve a shared weapon frame before either arm
of a two-handed character. This avoids stretching a forearm to close a grip.
"""
from rigio import *
from weapons import grip, palm, SUPPORT, handposes
from scipy.ndimage import gaussian_filter1d
from scipy.interpolate import PchipInterpolator

SIDES=(("r",-1.),("l",1.))
ARR=lambda *a:np.array(a,float)

def ramp(t,lo,hi):
    f=np.clip((t-lo)/(hi-lo),0.,1.)
    return f*f*(3.-2*f)

def dots(a,b):
    return np.sum(a*b,-1)

def angle(a,b):
    return np.degrees(np.arccos(np.clip(dots(unit(a),unit(b)),-1.,1.)))

def project(v,axis):
    return v-axis*dots(v,axis)[...,None]

def mix(a,b,f):
    return np.asarray(a)+(np.asarray(b)-np.asarray(a))*np.asarray(f)[...,None]

def mix_rot(a,b,t):
    q=quat(a)
    p=quat(b)
    return qmat(unit(mix(q,p*np.where(dots(q,p)<0,-1.,1.)[...,None],t)))

def aim(yaw,elev,roll):
    return ry(yaw)@rx(90-elev)@ry(roll)

def smooth_keys(t, keys):
    """Shape-preserving splines with fractional-second keys retained."""
    times,targets=zip(*keys)
    assert np.all(np.diff(times)>0.), times
    return PchipInterpolator(times,np.asarray(targets),axis=0)(np.clip(t,times[0],times[-1]))

def timeline(duration, keys=(),hz=60.,fast=None):
    if fast:
        # Build each interval from its exact authored endpoints. Overlaying
        # unrelated 60/120 Hz grids creates near-duplicate keys, which can
        # force very high derivative estimates on a sub-millisecond span.
        knots=np.unique(np.clip(np.asarray([0.,*keys,duration],float),0.,duration))
        times=[]
        for a,b in zip(knots,knots[1:]):
            rate=hz*2 if b>fast[0] and a<fast[1] else hz
            count=max(1,int(np.ceil(rate*(b-a)-1.e-7)))
            times.extend(np.linspace(a,b,count+1)[:-1])
        return np.array(times+[duration],dtype='<f4').astype(float)
    t=np.r_[np.arange(0.,duration,1./hz),duration,keys]
    return np.unique(np.round(np.clip(t,0.,duration),6)).astype("<f4").astype(float)

def sample(t,raw,query,rot=False):
    query=np.asarray(query)
    n=len(t)
    if n==1:
        return np.broadcast_to(raw[0],(len(query),raw.shape[1])).copy()
    i=np.clip(np.searchsorted(t,query)-1,0,n-2)
    f=np.clip((query-t[i])/(t[i+1]-t[i]),0.,1.)
    p0,p1=raw[i], raw[i+1]
    if rot:
        p1=p1*np.where(dots(p0,p1)<0,-1.,1.)[:,None]
    return mix(p0,p1,f)

def body_skin(doll, attrs, frames, vertices=None):
    """Evaluate a subset of the exact exported four-weight linear skin."""
    v=slice(None) if vertices is None else vertices
    pts=attrs["POSITION"][v]
    bone=attrs["JOINTS_0"][v].astype(int)
    w=attrs["WEIGHTS_0"][v].astype(float)
    w=w/np.maximum(w.sum(-1)[:,None],1e-9)
    bind=np.asarray([doll.rig.bind[name] for name in doll.rig.joints])
    positions=np.stack([doll.pos[name][frames] for name in doll.rig.joints],axis=1)
    rotations=np.stack([doll.world[name][frames] for name in doll.rig.joints],axis=1)
    out=np.zeros((len(frames),len(pts),3))
    for col,weight in zip(bone.T,w.T):
        mask=weight>1e-9
        if not np.any(mask):
            continue
        ids=col[mask]
        d=pts[mask]-bind[ids]
        out[:,mask,:]+=(positions[:,ids,:]+mv(rotations[:,ids],d[None,:,:]))*weight[mask][None,:,None]
    return out

def hinged_pole(t,axis,wish):
    """Keep the elbow plane continuous as either arm nears full extension.

    A near-straight two-bone chain has two almost identical elbow positions
    whose hinge frames can differ by half a turn. Filter the *unwrapped angle*
    in the elbow plane, never a Cartesian interpolation through the axis.
    """
    direction=unit(wish)
    if len(t)<4 or np.all(dots(direction[1:],direction[:-1])>.960):return direction
    a=np.arange(48)
    h=(a+.5)/48
    axes=vec(np.cos(a*2.4)*np.sqrt(1.-h*h),h,np.sin(a*2.4)*np.sqrt(1.-h*h))
    chosen=axes[np.argmin(np.max(np.abs(axis@axes.T),axis=0))]
    x=unit(project(chosen,axis))
    z=np.cross(x,axis)
    theta=np.unwrap(np.arctan2(dots(wish,z),dots(wish,x)))
    u=np.linspace(t[0],t[-1],max(4,int((t[-1]-t[0])*240)+1))
    raw=np.interp(u,t,theta)
    slow=np.interp(t,u,gaussian_filter1d(raw,.022/(u[1]-u[0]),mode='nearest'))
    # A bent elbow is unambiguous and should retain its fitted contact.
    blend=.21+.79*ramp(norm(wish),.148,.060)
    theta+=(slow-theta)*blend
    return x*np.cos(theta)[:,None]+z*np.sin(theta)[:,None]

class Doll:
    def __init__(self,kind,t,*,loop=False):
        self.kind=kind
        self.t=np.asarray(t)
        self.n=len(t)
        self.loop=loop
        self.rig=rig(kind)
        self.b=self.rig.bind
        self.loc={}
        self.trans={}
        self.pos={}
        self.world={}
        self.proof={}
        self.fk()

    def read(self,source,key,sample_times=None):
        times=self.t if sample_times is None else sample_times
        for (k,path),(t,data) in source.tracks(key).items():
            if k not in self.b:
                continue
            if path=="rotation":
                self.loc[k]=qmat(sample(t,data,times,True))
            elif path=="translation":
                self.trans[k]=sample(t,data,times)
            elif path=="scale":
                assert np.allclose(data,1.)
        self.fk()
        return self

    def v(self,x):return np.broadcast_to(np.asarray(x),(self.n,3))
    def m(self,x):return np.broadcast_to(np.asarray(x),(self.n,3,3))

    def origin(self,k):
        parent=self.rig.parent.get(k)
        t=self.trans.get(k,self.rig.local[k])
        return self.pos[parent]+mv(self.world[parent],t) if parent else self.v(t)

    def bone(self,k,world=None,local=None):
        p=self.rig.parent.get(k)
        parent=self.world[p] if p else self.m(I)
        self.pos[k]=self.origin(k)
        if world is not None:
            self.world[k]=self.m(world)
            self.loc[k]=tr(parent)@self.world[k]
        elif local is not None:
            self.loc[k]=self.m(local)
            self.world[k]=parent@self.loc[k]
        else:
            self.world[k]=parent@self.loc.get(k,I)

    def fk(self):
        for j in self.rig.joints:
            self.bone(j)

    def fingers(self):
        for j,q in handposes().items():
            self.loc[j]=self.m(qmat(q))
        self.fk()

    def socket(self,bone,p):
        return self.pos[bone]+mv(self.world[bone],p)

    def limits(self,u,v,w,hand=True):
        r=norm(self.rig.local[v])
        s=norm(self.rig.local[w])
        minimum=np.sqrt(r*r+s*s-(1.73 if hand else 1.92)*r*s)
        return minimum,r+s-(.005 if hand else .0018)

    def chain(self,u,v,w,target,pole,*,arm=True,solved=False):
        a=self.rig.local[v]
        b=self.rig.local[w]
        r,s=norm(a),norm(b)
        start=self.origin(u)
        delta=target-start
        dist=np.clip(norm(delta),*self.limits(u,v,w,arm))
        mid=(dist**2+r**2-s**2)/(2*dist)
        h=np.sqrt(np.maximum(.0,r*r-mid*mid))
        along=unit(delta)
        want=project(np.asarray(pole,float),along)
        if arm and not solved:
            # Regularize the elbow along time near the singularity where an
            # extended arm lines up with the pole. Preserve matching loop ends.
            branch=unit(want)
            for _ in range(4):
                mode="wrap" if self.loop else "nearest"
                slow=gaussian_filter1d(branch,1.4,axis=0,mode=mode)
                branch=unit(.35*want+project(slow,along))
            if self.loop:
                branch[-1]=branch[0]=unit(branch[0]+branch[-1])
        elif arm and solved:
            branch=hinged_pole(self.t,along,want)
        else:
            branch=unit(want)
        upper=along*mid[:,None]+branch*h[:,None]
        lower=along*dist[:,None]-upper
        hinge=np.cross(upper,lower)
        base=np.cross(a,b)
        self.bone(u,world=basis(upper,hinge)@basis(a,base).T)
        self.bone(v,world=basis(lower,hinge)@basis(b,base).T)
        self.bone(w)
        if arm:
            self.proof[w+"_miss"]=norm(self.pos[w]-target)

    def lower(self,hip,yaw,lean,twist,bank,chin=None,step=None):
        """Stable, split stance. Feet are targets, never just pelvis children."""
        hip=np.array(hip,float)
        self.trans["pelvis"]=hip-self.pos["Root"]
        self.bone("pelvis",world=ry(yaw)@rx(lean*.16)@rz(bank*.24))
        feet={}
        for side,sg in SIDES:
            foot=self.v(self.b["foot_"+side]).copy()
            foot[:,0]*=1.08 if self.kind=="varangian" else .98
            foot[:,2]+=(.168 if self.kind!="melodos" else .132)*sg
            if step is not None:
                foot+=step[side]
            feet[side]=foot
            thigh="thigh_"+side
            off=self.origin(thigh)-hip
            _,cap=self.limits(thigh,"calf_"+side,"foot_"+side,False)
            h=foot[:,1]-off[:,1]+np.sqrt(np.maximum(.05,cap**2-
               np.sum((hip[:,[0,2]]+off[:,[0,2]]-foot[:,[0,2]])**2,axis=1)))
            hip[:,1]=np.minimum(hip[:,1],h)
        self.trans["pelvis"]=hip-self.pos["Root"]
        self.bone("pelvis",world=ry(yaw)@rx(lean*.16)@rz(bank*.24))
        for side,sg in SIDES:
            a,b,c=("thigh_"+side,"calf_"+side,"foot_"+side)
            pole=vec(.34*sg+.0025*yaw,.05,1.)
            self.chain(a,b,c,feet[side],pole,arm=False)
            self.bone(c,world=ry(4. if sg>0 else -24.))
            self.bone("ball_"+side,world=self.world[c])
        for i,q in enumerate([.28,.66,1.],1):
            self.bone(f"spine_0{i}",world=ry(yaw+(twist-yaw)*q)@rx(lean*(.16+.84*q))@rz(bank*(.24+.76*q)))
        if chin is None:
            chin=lean*.33
        self.bone("neck_01",world=ry(twist*.44)@rx(.4*lean+.6*chin)@rz(bank*.52))
        self.bone("head",world=ry(twist*.16)@rx(chin)@rz(bank*.2))
        self.fk()

    def drape(self):
        """Bake a swept leg envelope onto the eight inherited skirt controls.

        A sector can swing out from the waist or slide over a raised knee.
        Damping a little of the displacement leaves a soft trailing edge and
        avoids a crease travelling all the way through the centre seam.
        """
        if self.kind not in NEW and self.kind!='martim':return
        origin=self.origin('fold_0')
        pelvis=tr(self.world['pelvis'])
        hem={'martim':.529,'varangian':.47,'spatharios':.36,'melodos':.263,'alchemist':.354}[self.kind]
        length=self.b['fold_0'][1]-hem
        samples=[]
        for side,_ in SIDES:
            hip,knee,ankle=[self.pos[k+'_'+side] for k in ('thigh','calf','foot')]
            samples.extend([mix(hip,knee,.61),mix(hip,knee,.82),knee,mix(knee,ankle,.24),
                            mix(knee,ankle,.48),mix(knee,ankle,.73)])
        points=mv(pelvis[:,None,:,:],np.stack(samples,1)-origin[:,None,:])
        depth=-points[:,:,1]
        radius=np.tile([.083,.084,.076,.084,.080,.062],2)
        influence=ramp(depth,-.04,.16)*ramp(depth,length+.11,length-.03)
        if self.kind=='varangian':
            radius*=.94
        width=np.interp(depth,[.0,.15,.3,.5,.71],[.164,.208,.255,.288,.319])
        half=np.interp(depth,[.0,.15,.3,.5,.71],[.135,.16,.19,.209,.24])
        t=np.arange(8)*TAU/8.
        normals=vec(np.sin(t),0.,np.cos(t))
        u=points@normals.T
        h=depth[...,None]
        shell=1./np.hypot(np.sin(t)/width[...,None],np.cos(t)/half[...,None])
        # Fit to the inside of the pleats. Ragna's shorter red hem is level
        # with the widest part of the padded knee, so allow for both layers.
        shell-=.037 if self.kind=='varangian' else .014
        offset=np.maximum(.0,u+radius[None,:,None]-shell)
        wish=np.arctan2(offset,np.maximum(.18,h))
        demand=np.max(wish*influence[...,None],axis=1)
        smooth=demand*.59+.205*(np.roll(demand,1,1)+np.roll(demand,-1,1))
        target=np.clip(np.maximum(.98*demand,smooth*1.06),0.,1.04)
        delayed=gaussian_filter1d(target,1.75,axis=0,mode='wrap' if self.loop else 'nearest')
        target=np.maximum(.95*target,delayed)
        if self.loop:target[0]=target[-1]=(target[0]+target[-1])*.5
        for j,normal in enumerate(normals):
            key=f'fold_{j}'
            a=target[:,j]
            spread=np.sin(a)*min(.52,length)
            translated=self.rig.local[key]+normal*(.41*spread[:,None])-Y*(.019*np.sin(a)[:,None])
            rotated=r(np.cross(normal,Y),np.rad2deg(a)*.64)
            if self.kind=='martim':
                # The original woven hem already drapes in the inherited
                # drinking motion. Retain most of that fold response there.
                # The new sentry idle needs the wider travelling envelope.
                influence=getattr(self,'fresh',.81 if self.loop else .38)
                translated=mix(self.trans.get(key,self.v(self.rig.local[key])),translated,influence)
                rotated=mix_rot(self.loc.get(key,self.m(I)),rotated,influence)
            self.trans[key]=translated
            self.bone(key,local=rotated)

    def prepare_shoulder(self,side,aimpoint):
        sg=-1 if side=="r" else 1
        s=self.world["spine_03"]
        local=mv(tr(s),aimpoint-self.origin("clavicle_"+side))
        reach=ramp(local[:,2],.14,.66)
        lift=ramp(local[:,1],.09,.49)
        clav=ry(-sg*(4+15*reach))@rz(sg*(3+16*lift))
        self.bone("clavicle_"+side,world=s@clav)
        return self.origin("upperarm_"+side)

    def pronate(self):
        """Spread wrist roll between forearm and hand while preserving the grip.

        The forearm's local Y in an imported rig is not necessarily its long
        axis. Extract the twist about the actual elbow-to-wrist vector. Rotate
        the forearm around this axis, then restore the hand in world space.
        """
        for side,sg in SIDES:
            forearm='lowerarm_'+side
            hand='hand_'+side
            world=self.world[hand].copy()
            axis=unit(self.rig.local[hand])
            q=quat(self.loc[hand])
            twist=2.*np.arctan2(q[:,:3]@axis,q[:,3])
            twist=np.unwrap((twist+np.pi)%TAU-np.pi)
            twist-=TAU*np.rint((np.max(twist)+np.min(twist))/(2*TAU))
            spread=np.clip(np.degrees(twist)*.575,-134.,134.)
            self.bone(forearm,world=self.world[forearm]@r(axis,spread))
            self.bone(hand,world=world)
            self.proof['wrist_roll_'+side]=np.abs((np.degrees(twist)-spread+180.)%360.-180.)
        self.fk()

    def arm(self,side,wrist,rotation,raised=None,elbow=None):
        s=self.world["spine_03"]
        sg=-1 if side=="r" else 1
        u,v,w=("upperarm_"+side,"lowerarm_"+side,"hand_"+side)
        start=self.origin(u)
        if raised is None:
            raised=ramp(wrist[:,1]-start[:,1],-.25,.25)
        pole=mv(s,vec(sg*(.85+.54*raised),-1.23+.83*raised,-.88-.44*raised))
        if elbow is not None:
            pole=elbow-start
        self.chain(u,v,w,wrist,pole,arm=True,solved=elbow is not None)
        self.bone(w,world=rotation)
        # Measure the anatomical hand axis against the forearm rather than
        # constraining it to the shaft, which would prohibit a neutral grip.
        palmvec=mv(self.world[w],self.b["middle_01_"+side]-self.b[w])
        self.proof[w+"_bend"]=angle(palmvec,self.pos[w]-self.pos[v])

    def hold(self,grip_pos,weapon_frame,secondary=None,offhand_frame=None,span=None,steps=12):
        """Fit wrist centres to the same rigid prop. Supports sliding along it."""
        kind=self.kind
        p=np.array(grip_pos,float)
        front=self.m(weapon_frame)
        two=kind in SUPPORT and secondary is None
        if two:
            length=(SUPPORT[kind] if span is None else span)/SCALE[kind]
            offset=front[:,:,1]*np.asarray(length)[...,None]
            second=p+offset
        else:
            second=np.array(secondary,float)
        upper_r=self.prepare_shoulder("r",p)
        upper_l=self.prepare_shoulder("l",second)
        secondary_goal=second.copy()
        if two:
            # The left palm wraps from outside and down. Let it roll along
            # the shaft relative to the leading elbow, with wrist persistence.
            axis=front[:,:,1]
            desired=(second-upper_l)+mv(self.world["spine_03"],ARR(-.22,.19,.28))
            proj=project(desired,axis)
            pole=unit(proj)
            # Avoid a roll discontinuity when approaching a vertical overhead.
            for _ in range(4):
                slow=gaussian_filter1d(pole,1.45,axis=0,mode="wrap" if self.loop else "nearest")
                pole=unit(.33*proj+project(slow,axis))
            if self.loop:
                pole[-1]=pole[0]=unit(pole[-1]+pole[0])
            offhand_frame=basis(axis,pole)
        right=front@palm(kind,"r").T
        left=self.m(offhand_frame)@palm(kind,"l").T
        wr=mv(right,grip(kind,"r"))
        wl=mv(left,grip(kind,"l"))
        def fit(point,center,side):
            delta=point-center
            d=np.clip(norm(delta),*self.limits("upperarm_"+side,"lowerarm_"+side,"hand_"+side))
            return center+unit(delta)*d[:,None]
        if two:
            # Projection onto the intersection of the two reach envelopes.
            # Both shoulders and palm offsets are accounted for.
            for _ in range(15):
                p=fit(p,upper_r+wr,"r")
                p=fit(p,upper_l+wl-offset,"l")
            second=p+offset
        else:
            p=fit(p,upper_r+wr,"r")
            second=fit(second,upper_l+wl,"l")
        self.arm("r",p-wr,right)
        self.arm("l",second-wl,left)
        if steps:
            from balance import solve
            p,front,second,offhand_frame,e1,e2=solve(
                self,grip_pos,front,secondary_goal,self.m(offhand_frame),length if two else None,steps=steps)
            right=front@palm(kind,"r").T
            left=offhand_frame@palm(kind,"l").T
            wr=mv(right,grip(kind,"r"))
            wl=mv(left,grip(kind,"l"))
            if two:
                offset=front[:,:,1]*np.asarray(length)[...,None]
                for _ in range(15):
                    p=fit(p,upper_r+wr,"r")
                    p=fit(p,upper_l+wl-offset,"l")
                second=p+offset
            else:
                p=fit(p,upper_r+wr,"r")
                second=fit(second,upper_l+wl,"l")
            self.arm("r",p-wr,right,elbow=e1)
            self.arm("l",second-wl,left,elbow=e2)
        self.fingers()
        if two:
            second_actual=self.socket("hand_l",grip(kind,"l"))
            first_actual=self.socket("hand_r",grip(kind,"r"))
            self.proof["support_miss"]=norm(second_actual-first_actual-offset)
        self.proof["adjustment"]=norm(grip_pos-p)

    def save(self,writer,key):
        # Digit rotations are written once in the shared grip table. The
        # original free hand on the lamplighter remains open.
        finger=handposes()
        out={k:v for k,v in self.loc.items() if k not in finger}
        writer.add_clip(key,self.t,out,self.trans)
