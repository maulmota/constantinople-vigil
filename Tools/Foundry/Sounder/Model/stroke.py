"""Bake the two-hand inverse kinematic solve and swivel travel into a 60 Hz GLB."""
from timing import *

class Pose:
    def __init__(self,r):
        self.r=r
        self.position={'root':O}
        self.world={'root':I}
        self.local={'root':I}
        self.move={}
    def current(self,k):
        j=self.r.parents[k]
        return self.position[j]+self.world[j]@(self.r.pivots[k]-self.r.pivots[j])
    def put(self,k,turn=I,delta=O,local=True):
        base=self.world[self.r.parents[k]]
        self.local[k]=turn if local else base.T@turn
        self.world[k]=base@turn if local else turn
        self.position[k]=self.current(k)+base@delta
        if np.any(delta):self.move[k]=delta
    def export(self):
        names=list(self.local)
        assert set(names)==set(self.r.bones)
        with warnings.catch_warnings():
            warnings.filterwarnings('ignore',message='Gimbal lock detected.*')
            xyz=Rotation.from_matrix(np.stack(list(self.local.values()))).as_euler('xyz',degrees=True)
        return {key:(*angles,*self.move.get(key,())) for key,angles in zip(names,xyz)}

def bottom(r):
    bits=[]
    for g in r.parts.values():
        for points,_,_,_,joints,weights,_ in g:
            mask=(joints[:,0]==r.bones['keel'])&(points[:,1]<.221)
            if np.any(mask):bits.append(points[mask])
    return np.concatenate(bits)-KEEL

@lru_cache(None)
def arcs(name):
    # The elbows come up BEFORE the return stroke. Turning them strictly
    # with blade yaw leads to a pronounced wrist snap as the oars come in.
    if name=='walk':
        return tracks((0.,43.),(.105,10.),(.188,0.),(.39,2.),(.73,34.),
                      (.95,56.),(1.218,74.),(1.352,72.),(1.438,60.),(1.50,43.))
    return tracks((0.,0.),(.295,4.),(.709,28.),(.954,37.),(1.106,35.),
                  (1.254,39.),(1.366,54.),(1.529,62.),(1.897,67.),(2.219,71.),
                  (2.351,68.),(2.481,48.),(2.673,2.),(2.72,0.),(2.75,0.))

def arms(body,k,s,frame,theta,name,t,lean):
    r=body.r
    bones=('upper'+k,'lower'+k,'hand'+k)
    a=body.current(bones[0])
    hand=body.position['oar'+k]-frame[:,1]*GRIP
    # Swing the elbow clear of both the mast and the handle. The wrist
    # remains free to pronate as the painted blade turns on its shaft.
    rotation=38*easy((58-theta)/36)*easy((22.-lean)/17.)
    if name in ('walk','sounder_scull'):rotation=float(arcs(name)(t))
    pole=Rotation.from_rotvec(unit(hand-a)*radians(rotation)*s).as_matrix()@V(s*.92,-.18,-.63)
    mid=joint(a,hand,pole)
    na,nb,nc=[r.pivots[j] for j in bones]
    rest=np.cross(nb-na,nc-nb)
    bend=np.cross(mid-a,hand-mid)
    upper=pointing(mid-a,bend)@pointing(nb-na,rest).T
    lower=pointing(hand-mid,bend)@pointing(nc-nb,rest).T
    wrist=palm(s,frame[:,1],mid,hand)@palm(s,bind(s)[:,1],nb,nc).T
    for key,spin in zip(bones,(upper,lower,wrist)):body.put(key,spin,local=False)
    assert norm(body.position[bones[-1]]-hand)<1e-7

def solve(r,name,t,u,hull):
    sides,p=states(name,t,u)
    boat=rot(p[7],0,p[8])
    lift=-(hull@boat[1]+KEEL[1]).min()
    body=Pose(r)
    body.put('keel',boat,Y*lift)
    body.put('pilot',rot(*p[:3]))
    body.put('head',rot(*p[3:6]))
    body.put('mantle',rot(p[6],-p[1]*.22,-p[2]*.48))
    for k,s in SIDES:
        theta,elev,roll,flag,furl,swell=sides[s]
        axis=shaft(s,theta,elev,roll)
        body.put('oar'+k,axis@bind(s).T)
        body.put('yoke'+k,shaft(s,theta,0)@shaft(s,REST[0],0).T)
        arms(body,k,s,boat@axis,theta,name,t,p[0])
        # The two ratchets lift their own yard. The waxed tails fold
        # beneath the spar as three connected strips of fabric.
        body.put('vane'+k,rot(0,s*(furl*.14+.07*p[9]),s*flag))
        for i,angle in enumerate([.75*furl+.46*swell,-.55*furl+.85*swell,
                                   .93*furl-.38*swell]):
            body.put('sail'+k+str(i),rot(angle,.035*p[9],0))
        body.put('tail'+k,rot(.83*p[9]+.28*p[6]+.14*swell,-.36*p[1],.77*p[2]))
    return body

def animate(r):
    hull=bottom(r)
    def add(key,d,loop=False,**kwargs):
        r.clip(key,d,lambda t,u:solve(r,key,t,u,hull).export(),loop=loop,fps=60,**kwargs)
    for key,d,loop in STATES:
        add(key,d,loop,speed=SPEED if key=='walk' else None)
    for key,(start,span,tail) in ACTIONS.items():
        add(key,.001*(start+span+tail),contact=.001*start,active=.001*span)
