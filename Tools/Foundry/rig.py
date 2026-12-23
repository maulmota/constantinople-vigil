"""Bake a planted stance and arm reach onto the local glTF skeleton."""
from motion import *
from bell import WIDTH

STATES=[('idle',3.6,True),('walk',WALK_TIME,True),('spawn',1.5,False),
        ('hit_light',.3,False),('hit_heavy',.55,False),('staggered',2.2,True),
        ('death',1.5,False),('executed',1.3,False)]

def legs(t,name,k,hip):
    foot=SUPPORT[k].copy()
    spin=I
    if name=='walk':
        phase=(t/WALK_TIME+(.5 if k=='L' else 0.))%1.
        contact=.55
        u=max(0.,(phase-contact)/(1.-contact))
        # Exactly cancel gameplay travel while carrying weight. Flat
        # derivatives at lift and landing avoid a snap into the ground.
        foot[2]+=WALK_TIME*SPEED*(.5*contact-phase+easy(u))
        foot[1]+=.192*sin(pi*u)**2
        spin=rx(-12.*sin(2*pi*u)*sin(pi*u))
    return foot,spin

class Posture:
    def __init__(self,r,name,time):
        self.r,self.name,self.time=r,name,time
        self.position={'root':O}
        self.world={'root':I}
        self.relative={'root':I}
        self.moves={}

    def current(self,bone):
        j=self.r.parents[bone]
        return self.position[j]+self.world[j]@(self.r.pivots[bone]-self.r.pivots[j])

    def put(self,bone,spin=I,offset=O,local=False):
        j=self.r.parents[bone]
        self.relative[bone]=spin if local else self.world[j].T@spin
        self.world[bone]=self.world[j]@spin if local else spin
        self.position[bone]=self.current(bone)+self.world[j]@offset
        if np.any(offset):self.moves[bone]=offset

    def hinge(self,chain,goal,spin,pole):
        u,v,w=chain
        a=self.current(u)
        start,middle,finish=[self.r.pivots[j] for j in chain]
        first,second=middle-start,finish-middle
        f,s=norm(first),norm(second)
        direction=unit(goal-a)
        distance=norm(goal-a)
        if distance>f+s+.0001 or distance<abs(f-s)-.0001:
            raise ValueError(('IK reach',self.name,self.time,u,distance,(abs(f-s),f+s)))
        reach=(f*f+distance*distance-s*s)/(2*distance)
        height=sqrt(max(f*f-reach*reach,0.))
        side=unit(pole-direction*np.dot(direction,pole))
        hinge=a+direction*reach+side*height
        flat=np.cross(first,second)
        current=np.cross(hinge-a,goal-hinge)
        self.put(u,pointing(hinge-a,current)@pointing(first,flat).T)
        self.put(v,pointing(goal-hinge,current)@pointing(second,flat).T)
        self.put(w,spin)
        assert norm(self.position[w]-goal)<.0001

    def export(self):
        labels=list(self.relative)
        matrices=np.stack(list(self.relative.values()))
        with warnings.catch_warnings():
            warnings.filterwarnings('ignore',message='Gimbal lock detected.*')
            angles=Rotation.from_matrix(matrices).as_euler('xyz',degrees=True)
        assert len(labels)==len(self.r.bones),self.r.bones.keys()-set(labels)
        return {name:(*euler,*self.moves.get(name,())) for name,euler in zip(labels,angles)}

def strike_rebound(name,t,grip,shaft,axle,bell):
    if name not in ('foundry_toll','foundry_echo'):return grip
    delta=abs(t-ACTIONS[name][0]*.001)
    if delta>.115:return grip
    # As the bell swings back it pushes the mallet away. Solve the minimum
    # radial position of the sphere by intersecting each section of the bell
    # with a sphere of its radius, starting at exact contact.
    p=bell.T@(grip+shaft[:,1]*MALLET_LENGTH-axle)+BELL_AXIS
    normal=unit(p*V(1,0,1))
    margin=.042*min(1.,delta/.048)
    h=np.linspace(WIDTH[:-1,0],WIDTH[1:,0],12).ravel()
    rr=(BULB+margin)**2-(h-p[1])**2
    radius=np.interp(h,*WIDTH.T)+np.sqrt(np.maximum(0.,rr))
    dr=np.max(np.where(rr>=0.,radius,0.))-np.dot(normal,p)
    return grip+(bell@normal)*max(0.,dr)

def solve(r,t,u,name,elbows=None):
    q=states(t,u,name)
    grip=q[:3].copy()
    grip[1]=max(grip[1],BULB-MALLET_LENGTH*sin(radians(q[4])))
    shaft=axis(*q[3:5])
    stance=q[5:9]
    tilt=q[9:12]
    face=q[12:15]
    claw=q[15:18]
    wrist=rot(*q[18:21])
    flex,call,sway=q[21:]
    hip,trunk,axle,bar=beam(stance)
    bell=rot(*tilt)
    body=Posture(r,name,t)
    body.put('chassis',trunk,hip-CHASSIS)
    body.put('yoke',bar,trunk.T@(axle-body.current('yoke')))
    body.put('bell',bell)
    body.put('rim',I,local=True)
    body.put('mask',rot(*face),local=True)
    body.put('nimbus',rz(-face[2]*.61+1.4*sway/10.),local=True)
    body.put('jaw',rx(17.*call),local=True)
    # The hammer and cast tongue move independently. The small internal
    # clapper folds back as the bell comes to rest on the floor.
    collapse=easy((-stance[0]-.62)/.56)
    body.put('pendulum',rot(x=sway-31.*collapse,z=-.43*sway),
             Y*.123*collapse,local=True)
    body.put('fire',rot(x=1.7*call,y=5.1*call),Y*(.021*sin(u*5*tau)*call),local=True)
    grip=strike_rebound(name,t,grip,shaft,axle,bell)
    for k,s in SIDES:
        body.put('ear'+k,rot(x=-face[0]*.27+sway*.39,z=-face[2]*.72+s*call*8.),local=True)
        foot,level=legs(t,name,k,hip)
        body.hinge(('thigh'+k,'shin'+k,'foot'+k),foot,level,
                   V(s*.194,.102+1.28*collapse,-1.))
        goal=grip if k=='R' else claw
        orientation=shaft if k=='R' else wrist
        pole=elbows[k] if elbows else bar@V(s*.94,-.1,-.89)+Y*.67*collapse
        body.hinge(('upper'+k,'lower'+k,'hand'+k),goal,orientation,pole)
    # Seat the heel of the closed hand against the approaching forearm,
    # retaining the shaft axis through the full range of wrist roll.
    shaft=pointing(shaft[:,1],grip-body.position['lowerR'])
    body.put('handR',shaft)
    for i in range(3):
        body.put('tine'+str(i),rot(x=12.*flex-4.+i*3.,z=(i-1)*12.*flex),local=True)
    body.put('mallet_head',I,local=True)
    centre=body.position['mallet_head']
    contact=shaft
    if name in ('foundry_toll','foundry_echo'):
        contact=pointing(-rim_contact(stance,tilt)[1],Y)
    if name=='foundry_crush' or name in ('staggered','death','executed'):
        contact=rx(180.)
    if name=='foundry_sweep':
        contact=pointing(centre*V(1,0,1),Y)
    # Rotate a fixed radial socket. Linear interpolation of two positions
    # on a sphere would otherwise describe a chord through the brass.
    body.put('hammer_contact',contact)
    return body

def elbows(r,name,duration,loop):
    """Choose a continuous swivel for both elbows.

    Every reachable grip admits a circle of elbow positions. Select a path
    through those circles that keeps the counterweight out of the bracer
    while retaining a clear silhouette around the bell and the votive mask.
    """
    from scipy.ndimage import gaussian_filter1d
    from bell import radius
    frames=[]
    for t in np.linspace(0,duration,round(duration*60)+1):
        q=states(t,t/duration,name)
        hip,trunk,axle,bar=beam(q[5:9])
        bell=rot(*q[9:12])
        shaft=axis(*q[3:5])
        hand=q[:3].copy()
        hand[1]=max(hand[1],BULB-MALLET_LENGTH*sin(radians(q[4])))
        target=strike_rebound(name,t,hand,shaft,axle,bell)
        frames.append((axle,bar,bell,target,q[15:18],shaft[:,1]))
    axle,bar,bell,grip,claw,shaft=map(np.stack,zip(*frames))
    samples=len(frames)
    result=[dict() for _ in frames]
    theta=np.linspace(-pi,pi,96,endpoint=False)
    costheta=np.cos(theta)[None,:,None]
    sintheta=np.sin(theta)[None,:,None]
    for key,s in SIDES:
        a,h,d=(r.pivots[part+key] for part in ['upper','lower','hand'])
        length=norm(h-a)
        fore=norm(d-h)
        shoulder=axle+bar@(a-BELL_AXIS)
        goal=grip if key=='R' else claw
        line=unit(goal-shoulder)
        dist=norm(goal-shoulder)
        reach=(length**2-fore**2+dist**2)/(2*dist)
        center=shoulder+line*reach[:,None]
        height=np.sqrt(np.maximum(0.,length**2-reach**2))
        anchor=bar@V(s*.94,-.18,-.69)
        if key=='L':
            # As the yoke pivots, keep the thin fork behind the body but
            # below eye height. It counterbalances the mallet.
            anchor=.5*anchor+V(.49,-.25,-.29)
        primary=unit(anchor-line*(line*anchor).sum(-1)[:,None])
        secondary=np.cross(line,primary)
        pole=costheta*primary[:,None,:]+sintheta*secondary[:,None,:]
        elbow=center[:,None,:]+pole*height[:,None,None]
        diff=elbow[:,:,1]-shoulder[:,None,1]
        score=np.broadcast_to(.16*(1.-np.cos(theta)),(samples,len(theta))).copy()
        score+=.085*(diff+.53)**2
        score+=40.*np.maximum(.264-elbow[:,:,1],0.)**2
        if key=='L':
            score+=4.*np.maximum(diff-.057,0.)**2
        if key=='R':
            relative=(elbow-goal[:,None,:])/fore
            projection=np.abs((relative*shaft[:,None,:]).sum(-1))
            score+=.31*projection**2+94.*np.maximum(projection-.589,0.)**2
            if name=='walk':
                score+=2.4*(diff+.562)**2+.72*(elbow[:,:,2]+.41)**2
        for point in [elbow,mix(elbow,goal[:,None,:],.59)]:
            local=np.einsum('tij,tki->tkj',bell,point-axle[:,None,:])+BELL_AXIS
            obstacle=radius(local[:,:,1])+.235
            score+=30.*np.maximum(obstacle-norm(local[:,:,[0,2]]),0.)**2
        # Penalize a discontinuous branch change even when the two local
        # swivel directions momentarily have very similar posing cost.
        indices=np.arange(len(theta))
        links=[]
        best=score[0].copy()
        best[indices!=np.argmin(best)]=1.e6
        for i in range(1,samples):
            delta=1.-pole[i-1]@pole[i].T
            penalty=12.*delta+180.*np.maximum(0.,delta-.046)**2
            step=best[:,None]+penalty
            source=np.argmin(step,axis=0)
            links.append(source)
            best=step[source,indices]+score[i]
        path=[np.argmin(score[-1])]
        for link in links[::-1]:path.append(link[path[-1]])
        selected=pole[np.arange(samples),path[::-1]]
        if loop:
            answer=gaussian_filter1d(selected[:-1],1.36,axis=0,mode='wrap')
            answer=np.vstack((answer,answer[0]))
        else:
            filtered=gaussian_filter1d(selected,1.36,axis=0,mode='nearest')
            ease=np.minimum(np.arange(samples),np.arange(samples)[::-1])
            answer=mix(selected,filtered,smooth(ease/4.)[:,None])
        for i,direction in enumerate(answer):result[i][key]=direction
    return result

def bake(r):
    def action(name,duration,loop,**kw):
        guides=elbows(r,name,duration,loop)
        def pose(t,u):return solve(r,t,u,name,guides[round(t*60)]).export()
        r.clip(name,duration,pose,loop,fps=60,**kw)
    for name,duration,loop in STATES:
        action(name,duration,loop,speed=SPEED if name=='walk' else None)
    for name,(wind,active,recover) in ACTIONS.items():
        action(name,(wind+active+recover)/1000.,False,contact=wind/1000.,active=active/1000.)
