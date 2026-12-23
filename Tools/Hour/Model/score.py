"""The strike clock, mechanical stops and return trajectories in 60 Hz ticks."""
from workshop import *
from dataclasses import dataclass,field
from scipy.optimize import brentq

@lru_cache(None)
def spline(keys):return PchipInterpolator(*zip(*keys))
def path(n,*keys):return float(spline(keys)(min(keys[-1][0],max(keys[0][0],n))))
def ease(n,a,b):return easy((n-a)/(b-a))
def swell(n,a,b,c):return ease(n,a,b)*(1-ease(n,b,c))
def ringdown(t,ticks,decay=2.8):
    u=max(0,t/ticks)
    return sin(tau*u)*np.exp(-decay*u)*(1-easy((u-1.55)/.45))

@dataclass
class Score:
    pivot:float=STOW
    fold:float=90.
    draw:float=0.
    raise_heel:float=0.
    lift:float=0.
    lens:float=0.
    pitch:float=0.
    yaw:float=0.
    roll:float=0.
    crank:float=0.
    pawl:float=0.
    gear:float=0.
    anchor:float=0.
    stars:tuple=(0.,0.,0.)
    gate:float=0.
    planet:float=0.
    tilt:float=0.
    alignment:float=0.
    eclipse:float=0.
    curtain:float=0.
    drop:float=0.
    nest:float=0.
    face:float=0.
    look:float=0.
    slide:np.ndarray=field(default_factory=lambda:O.copy())
    strain:float=0.
    heel:float=0.
    skirt:float=0.
    step:dict=field(default_factory=dict)
    offset:np.ndarray=field(default_factory=lambda:O.copy())

def index(n,period=30):
    beat=n/period
    k=int(beat);p=beat-k
    lift=swell(p,.48,.745,.975)
    return (k+ease(p,.69,.965))*30,(lift if not k%2 else -lift)

def step(n):
    h=n%STEP_TICKS
    # 32 ticks of support. Cubic swing has the same backward velocity as
    # contact at both ends and a late toe release. Both shoes are down at 0.
    support=32.
    per_tick=SPEED/60
    if h<=support:return Z*((support*.5-h)*per_tick),0.
    s=(h-support)/(STEP_TICKS-support)
    air=sin(pi*s)**2
    progress=easy(s)
    stride=(-support*.5-(h-support)+STEP_TICKS*progress)*per_tick
    return V(.042*air,.213*air,stride),18.5*air*cos(pi*s)

def processional(p,n):
    q=tau*n/STEP_TICKS
    sway=-.07*sin(q)
    p.offset=V(sway,-.072+.041*sin(q-.095)**2,.43*max(0,sway))
    for k,s in SIDES:
        foot,roll=step(n+(STEP_TICKS/2 if s>0 else 0))
        p.step[k]=(foot*V(s,1,1),roll)
    p.gear,p.anchor=index(n+8)
    p.pawl=-9*p.anchor
    p.anchor*=14
    p.crank=30*n/STEP_TICKS*2+9*sin(q*2)
    p.pitch=3.8+1.33*cos(2*q-.452)
    p.yaw=6.4*cos(q-.19)
    p.roll=2.8*sin(q-.64)
    p.planet=8*sin(q*.5-.36)+6*sin(q)
    p.face=2.4*sin(2*q-.97)
    p.look=-.5*p.yaw
    p.skirt=5.5*cos(q)
    p.tilt=-4.6*sin(q-.76)
    p.heel=4.89*sin(q-.29)

def sweep(p,n,paired):
    # Collar turns first. The fairing swings open in the cleared side sector.
    # The collar's stop, the two interlocked gates and the tip are distinct.
    p.pivot=path(n,(0,STOW-360),(10,STOW-350),(39,-78),(72,-78))
    p.draw=.162*swell(n,0,14,54)
    p.fold=path(n,(0,90),(21,90),(39,59),(60,0),(72,0))
    p.lift=path(n,(0,0),(18,0),(36,11),(55,26),(63,33),(69,17),(72,0))
    p.pitch=path(n,(0,0),(23,5),(47,-4),(66,-8),(77,7),(93,4),(99,1),(106,-2))
    p.roll=path(n,(0,0),(33,7),(58,4),(72,1),(95,-6),(106,-3))
    p.yaw=path(n,(0,0),(36,-12),(69,-17),(81,-11),(96,10),(101,15),(106,12))
    p.crank=path(n,(0,0),(14,44),(46,288),(62,344),(71,346),(88,469),(100,542),(106,532))
    p.pawl=path(n,(0,0),(19,-19),(39,-26),(66,-22),(72,17),(83,10),(99,27),(106,10))
    p.gear=path(n,(0,0),(32,30),(41,30),(67,60),(72,60),(98,120),(106,120))
    p.anchor=9*sin(n*pi/15)*swell(n,0,35,106)+12*swell(n,96,100,106)
    p.planet=path(n,(0,0),(66,-20),(98,31),(106,25))
    p.tilt=path(n,(0,0),(45,9),(70,13),(103,-7),(106,-5))
    p.look=-p.yaw*.54;p.strain=swell(n,3,55,106)
    if n>=72:p.pivot=-78+156*min(1,(n-72)/27)
    if n>106 and not paired:
        recoil(p,n-106,72,1)

def recoil(p,t,d,side):
    # Both thrust faces stay locked until the load comes off the end stop.
    u=t/d
    p.fold=90*ease(u,.11,.63)
    p.lift=11.4*swell(u,0,.208,.57)
    p.pivot=mix(side*78,STOW if side>0 else STOW-360,ease(u,.51,1.))
    p.draw=.162*swell(u,.43,.68,1.)
    release=1-ease(u,.05,1)
    for key in ('pitch','roll','yaw','look','planet','tilt','anchor','pawl'):
        setattr(p,key,getattr(p,key)*release)
    p.crank=mix(p.crank,360 if side>0 else 0,ease(u,.06,.926))
    p.gear=mix(p.gear,90 if side>0 else 0,ease(u,.22,.67))
    p.pitch+=5*ringdown(t,24)
    p.pawl+=side*4*ringdown(t,15)
    p.face=3.4*ringdown(t,31)

def backstroke(p,n):
    # Source the whole boundary, including the moon, both hands and the anchor,
    # from the opener. No remapping of the six-tick recovery is required.
    sweep(p,106,True)
    p.pitch=path(n,(0,-2),(14,-4),(39,3),(54,-5),(69,7),(87,3),(94,-1))
    p.yaw=path(n,(0,12),(22,15),(55,17),(72,-1),(86,-12),(94,-13))
    p.roll=path(n,(0,-3),(19,-8),(55,-4),(79,6),(94,4))
    p.crank=path(n,(0,532),(8,515),(46,289),(57,276),(85,53),(90,11),(94,16))
    p.pawl=path(n,(0,10),(11,19),(21,7),(42,-17),(57,-23),(62,16),(84,8),(89,-18),(94,-10))
    p.gear=path(n,(0,120),(18,90),(26,90),(54,60),(60,60),(87,0),(94,0))
    p.anchor=-13*swell(n,2,12,26)+9*swell(n,38,54,70)-11*swell(n,81,88,94)
    p.planet=path(n,(0,25),(51,35),(89,-25),(94,-20))
    p.tilt=path(n,(0,-5),(47,-14),(90,8),(94,6))
    p.look=-p.yaw*.54;p.strain=swell(n,0,51,94)
    p.pivot=78 if n<60 else 78-156*min(1,(n-60)/27)
    if n>94:recoil(p,n-94,84,-1)

def sight(p,n):
    p.pivot=path(n,(0,STOW),(5,STOW),(42,0),(96,0),(148,STOW))
    p.draw=.165*(ease(n,0,13)-ease(n,41,57)+ease(n,91,108)-ease(n,142,156))
    p.fold=path(n,(0,90),(37,90),(54,52),(66,49),(71,49),(76,21),(78,0),(85,0),(111,90))
    # Aim the distal lens down the axis as the accordion thrusts to length.
    p.lift=degrees(atan2(sin(radians(p.fold)),3*cos(radians(p.fold))))*swell(n,35,56,110)
    if 54<=n<=84:p.lift=degrees(atan2(sin(radians(p.fold)),3*cos(radians(p.fold))))
    p.lens=90*ease(n,47,76)*(1-ease(n,86,104))
    p.yaw=-6*swell(n,2,17,46)
    p.pitch=path(n,(0,0),(31,5),(57,-2),(73,-4),(78,8),(84,7),(94,-2),(110,4),(156,0))
    p.crank=path(n,(0,0),(19,-32),(53,221),(72,248),(78,332),(90,348),(145,360))
    p.pawl=-23*swell(n,6,62,79)+12*swell(n,72,80,98)
    p.gear=30*ease(n,18,36)+30*ease(n,68,78)
    p.anchor=11*swell(n,20,33,40)-14*swell(n,69,78,86)
    p.planet=20*swell(n,2,53,87)-8*swell(n,79,92,120)
    p.face=8*swell(n,7,55,97)
    p.look=-p.yaw;p.strain=swell(n,6,68,100)

def noon(p,n,sign):
    turn=min(n/48,1)
    # Linear index is synchronized to the floor before its two-second dwell.
    p.gear=sign*30*turn
    p.planet=sign*30*turn
    p.crank=sign*path(n,(0,0),(11,17),(35,143),(48,180),(53,174),(62,180),
          (86,184),(88,195),(94,188),(124,191),(128,204),(135,198),(164,212),
          (168,240),(178,362),(192,351),(250,360))
    p.anchor=sign*(13*swell(n,38,48,56)-13*swell(n,82,88,94)+13*swell(n,122,128,134)
                  -21*swell(n,157,168,177)+4*ringdown(n-169,12))
    p.pawl=-29*ease(n,2,43)*(1-ease(n,163,171))+p.anchor*.52
    p.stars=tuple(180*(ease(n,at-6,at)-ease(n,208+i*9,221+i*9)) for i,at in enumerate([88,128,168]))
    p.gate=28*ease(n,5,43)*(1-ease(n,174,222))
    p.pitch=-6*ease(n,5,45)+2*ease(n,55,141)+13*ease(n,160,172)-9*ease(n,179,240)
    p.roll=1.52*sin(n*pi/38)*swell(n,0,67,184)
    p.face=-13*swell(n,0,52,136)+9*swell(n,156,170,198)
    p.tilt=11*swell(n,0,90,180)
    p.strain=swell(n,5,148,176)
    if n>173:p.planet*=1-ease(n,173,243)

def withdraw(n):
    x=.287*ease(n,18,42)*(1.-ease(n,78,104))
    y=.110*ease(n,7,26)*(1.-ease(n,101,120))
    return V(x,y,0)

def eclipse(p,n):
    p.slide=withdraw(n)
    p.alignment=ease(n,5,48)*(1-ease(n,72,116))
    p.eclipse=ease(n,24,60)*(1-ease(n,60,95))
    p.curtain=90*ease(n,47,60)*(1-ease(n,62,75))
    p.drop=1.091*ease(n,58,82)*(1-ease(n,89,119))
    p.planet=-23*swell(n,3,27,49)+19*swell(n,72,96,120)
    p.pitch=5*swell(n,4,26,47)+6*swell(n,74,88,120)
    p.face=-14*swell(n,3,26,47)+9*swell(n,71,91,114)
    p.crank=path(n,(0,0),(38,179),(48,193),(60,184),(79,94),(107,-9),(120,0))
    p.pawl=path(n,(0,0),(37,-27),(60,-26),(65,11),(74,8),(120,0))
    p.gear=60*ease(n,0,48)-60*ease(n,64,113)
    p.anchor=14*swell(n,32,47,56)-14*swell(n,59,67,89)
    p.strain=swell(n,0,51,118)

KNEEL_Z=brentq(lambda z:leg(1,V(0,-.4,z))[1][1]-KNEE,.08,.39)
# The outer hoop turns on a fixed inclined stem. Include the rear lip of
# the bell-shaped cap beside the finial in the physical floor stop.
def cap_level(a):
    t=radians(a+MERIDIAN)
    return CAGE[1]-.4+(AXIS[1]-CAGE[1])*cos(radians(a))+min(
       z*cos(t)+w*sin(t) for z,w in [(1.153,.078),(1.181,.072),(CROWN,0)])
STOP=brentq(cap_level,-125,-95)
def arrest(p,n,name):
    broken=name in ('death','executed')
    # An execution begins already on the knees. Death from standing catches
    # the weight on them first, then the upper frame drops behind the casting.
    age=n+36 if name=='executed' else n
    down=ease(age,7,35)*(1 if broken else 1-ease(age,144,179))
    p.offset=V(0,-.40*down,KNEEL_Z*down)
    p.raise_heel=.332*down
    p.draw=.115*down
    p.pitch=18*down-6*swell(age,0,6,17)+3.6*ringdown(age-35,19)*(1-ease(age,55,69))
    p.pitch+=.48*sin((age-35)*pi/32)*swell(age,39,80,148)
    p.pawl=-26*swell(age,0,5,16)+12*down+8*ringdown(age-13,19)
    p.crank=path(age,(0,0),(4,33),(9,-32),(29,-198),(35,-180),(39,-186),
                 (61,-180),(144,-180),(180,0))
    p.gear=-180*ease(age,6,27)+30*swell(age,22,28,35)
    p.anchor=-22*swell(age,1,9,22)+16*ringdown(age-18,25)
    p.face=12*down+13*swell(age,17,38,66)
    p.tilt=16*down-13*swell(age,0,11,31)
    p.planet=35*swell(age,0,16,49)-12*down
    p.strain=-down
    if broken:
        x=ease(age,41,91)
        p.pitch=mix(p.pitch,STOP,x)+4.4*abs(ringdown(age-91,12))
        p.nest=ease(age,28,83)
        p.curtain=90*ease(age,47,77)
        p.face=mix(p.face,-14,x)
        p.crank-=42*x-5*ringdown(age-90,17)
        p.pawl+=13*x;p.tilt*=1-x
        p.anchor+=8*ringdown(age-89,12)

def state(name,n):
    p=Score()
    if name=='idle':
        h=tau*n/360
        p.pitch=1.65*sin(2*h)+.32*sin(5*h)
        p.roll=1.3*sin(h);p.yaw=3.5*sin(2*h)
        p.planet=17*sin(h)+4*sin(3*h)
        p.tilt=4.2*sin(2*h)
        p.face=-3.3*sin(2*h)+1.1*sin(5*h)
        p.look=7*sin(h)-3*sin(3*h)
        p.gear,p.anchor=index(n)
        p.crank=n+6*sin(12*h)
        p.pawl=-10*p.anchor+3*sin(2*h)
        p.anchor*=12
        p.heel=2.4*sin(2*h)+1.5*sin(h)
    elif name in ('walk','walk_f'):processional(p,n)
    elif name in ('hour_sweep','hour_sweep_pair'):sweep(p,n,name.endswith('_pair'))
    elif name=='hour_return':backstroke(p,n)
    elif name=='hour_sight':sight(p,n)
    elif name.startswith('hour_noon'):noon(p,n,-1 if name.endswith('_reverse') else 1)
    elif name=='hour_eclipse':eclipse(p,n)
    elif name in ('staggered','stagger','death','executed'):arrest(p,n,name)
    elif name=='spawn':
        p.offset=V(0,-.40,KNEEL_Z)*(1-ease(n,6,53))
        p.raise_heel=.332*(1-ease(n,6,53))
        p.draw=.115*(1-ease(n,6,53))
        p.slide=withdraw(72+max(0,n-38)*(48/43))
        p.pitch=-61*(1-ease(n,2,59))+6*ringdown(n-59,25)
        p.alignment=1-ease(n,38,79)
        p.curtain=90*(1-ease(n,20,51))
        p.planet=-33*(1-ease(n,27,77))
        p.gear=120*ease(n,11,62)
        p.crank=360*ease(n,4,69)
        p.pawl=-23*swell(n,8,46,80)
        p.face=22*(1-ease(n,13,64))
        p.strain=.74*swell(n,47,63,79)
    elif name in ('hit_light','hit_heavy'):
        v=2.1 if name=='hit_heavy' else 1.
        wave=ringdown(n,11*v)
        end=1-ease(n,STATES[name][0]*.72,STATES[name][0])
        p.pitch=-9*wave*end*v;p.roll=3*wave*v*end
        p.look=-4*wave*end*v;p.face=-14*ringdown(n-1,12*v)*v*end
        p.crank=21*wave*v*end;p.pawl=-8*ringdown(n-1,14*v)*v*end
        p.heel=-3.5*ringdown(n-1,14*v)*v*end
        p.anchor=13*wave*end;p.tilt=7*ringdown(n-2,14*v)*v*end
        p.planet=11*wave*v*end
    else:raise KeyError(name)
    return p
