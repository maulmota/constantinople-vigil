"""Martim's skills, his drink and his close work with the spear drawn back."""
from shared import *
from fighters.martim_base import *
from moves import shift,pose,KIND,PLATE
KIND[0]=W.kind;PLATE[0]=W.plate

def spun(p,deg,**change):
    """A pose after the whole fighter has turned to the left by deg."""
    m=ry(np.array(float(deg)));q={k:v for k,v in p.items() if k!='feet'};q.update(change)
    for k in ('hip','R','L'):
        if k in q:q[k]=tuple(m@np.asarray(q[k],float))
    for k in ('pel','chest','look','Rw','Lw'):
        if k in q:q[k]=tuple(np.add(q[k],[deg]+[0]*(len(q[k])-1)))
    return q

DOWN=(-.35,-.9,-.25)       # keeps an elbow under its fist

def shield_rush(far=6.5,on=.52):
    """A dead run behind the rim. The brake is a long skid on two flat feet."""
    a=act('shield_rush',seconds=.70)
    a.marks.update(contact=0,activeEnd=on,travel=[0,far])
    a.route=lambda t:np.stack([t*0,t*0,far*np.clip(t/on,0,1)],-1)
    ram=dict(hip=(.0,.875,.0),pel=(4,15,0),chest=(18,27,3),look=(0,-4),R=(-.35,.99,-.14),Rw=(6,1,0),slide=.02,L=(.07,1.10,.60),Lw=(4,-11,0))
    a.at(.075,**ram)
    a.at(.20,**dict(ram,chest=(21,29,3)))
    a.at(.36,**dict(ram,chest=(17,28,2),L=(.06,1.09,.61)))
    a.at(.50,**dict(ram,hip=(.0,.83,-.03),chest=(22,20,3),L=(.06,1.12,.60),Lw=(5,-8,0)))
    a.at(.575,hip=(-.02,.80,-.12),pel=(-10,2,0),chest=(-2,6,0),look=(0,0),R=(-.37,.98,-.08),Rw=(4,4,0),slide=.08,L=(.12,1.13,.46),Lw=(18,-6,0))
    a.back()
    run=gait_body(W,'sprint')
    beat=.40;T=run.t[-1]
    b=run.at((a.times()/beat*T+.10*T)%T);b.t=a.times()
    a.legs(b,[(0,0),(.06,1),(.44,1),(.53,0),(.70,0)])
    f=a.feet
    f.step('r',.02,.46,x=-.17,z=far-.20,yaw=-30,lift=.05)
    f.step('l',.03,.52,x=.12,z=far+.36,yaw=8,lift=.05)
    f.step('r',.555,.65,x=-.15,z=far-.24,yaw=-48,lift=.02)
    f.step('l',.60,.695,x=.10,z=far+.20,yaw=6,lift=.02)
    a.marks.update(footL=[.0667,.4667],footR=[.2667,.4667])
    return a
shield_rush()

def plant():
    """Lift the spear plumb and drive its butt into the stones."""
    a=act('plant_standard',ms=(220,55,145))
    down=dict(hip=(.0,.825,.05),pel=(-8,9,0),chest=(-6,16,2),look=(0,1),R=(-.31,.985,.36),Rw=(-60,88,0),slide=-.125,L=(.44,1.10,.18),Lw=(70,-8,-4))
    a.at(.115,hip=(-.01,.905,.0),pel=(-20,-2,0),chest=(-34,-7,-3),look=(-4,-9),R=(-.33,1.37,.27),Rw=(-60,86,0),slide=-.10,L=(.32,1.12,.30),Lw=(48,-3,0))
    a.at(.220,**down)
    a.at(.275,**dict(down,hip=(.0,.815,.052),pel=(-7,10,0),chest=(-4,18,2),look=(0,-1),L=(.46,1.09,.16),Lw=(74,-8,-4)))
    a.at(.345,hip=(-.01,.86,.01),pel=(-16,5,0),chest=(-18,11,0),look=(0,1),R=(-.345,1.06,.17),Rw=(-14,44,0),slide=.0,L=(.28,1.10,.28),Lw=(52,-5,0))
    a.back()
    a.feet.step('l',.06,.215,z=.30,x=.12,yaw=8,lift=.075).step('l',.29,.41,z=.20,x=.10,yaw=6,lift=.025)
    return a
plant()

def harvest():
    """Wind up away from the turn, then let hip, shoulders and steel follow
    each other through a whole circle at arm's length."""
    a=act('harvest',ms=(650,120,500),stance=dict(READY,Re=DOWN))
    a.at(.15,hip=(-.05,.845,-.08),pel=(-40,5,-2),chest=(-56,9,-4),look=(-8,2),R=(-.49,1.06,-.14),Rw=(-58,1,0),slide=.22,L=(.09,1.16,.41),Lw=(8,-5,0))
    a.at(.31,hip=(-.03,.80,-.05),pel=(-46,7,-2),chest=(-76,13,-6),look=(-24,2),R=(-.56,1.07,-.20),Rw=(-140,-3,0),slide=.42,L=(.02,1.16,.40),Lw=(-10,-4,0))
    # Hips first. The spear trails the chest and catches up at the hit.
    swing=dict(hip=(.0,.80,.02),pel=(0,7,0),chest=(-18,13,3),look=(12,2),slide=.55,L=(.33,1.12,.27),Lw=(56,-4,0))
    for t,deg,late in ((.42,70,0),(.50,165,4),(.575,260,6),(.650,340,8)):
        q=spun(swing,deg)
        q['R']=tuple(ry(np.array(float(deg+late)))@np.array([-.44+.02*late,1.05,.40]));q['Rw']=(deg-52+4*late,-1,0)
        a.at(t,**q)
    end=dict(swing,pel=(20,7,1),chest=(38,14,3),look=(2,1),R=(.22,1.05,.55),Rw=(52,-1,0),slide=.55,L=(.44,1.10,.02),Lw=(96,-4,0))
    a.at(.770,**spun(end,360))
    a.at(.86,**spun(dict(end,pel=(30,6,2),chest=(58,11,4),look=(4,2),R=(.40,1.08,.36),Rw=(98,2,0),slide=.42,L=(.45,1.10,-.10),Lw=(112,-2,0)),360))
    a.at(1.02,**spun(dict(pose(READY),hip=(.01,.850,.02),pel=(8,5,1),chest=(14,10,2),R=(-.05,1.10,.36),Rw=(38,8,0),slide=.28,L=(.36,1.10,.18),Lw=(66,-3,0)),360))
    a.at(1.27,**spun(pose(READY),360))
    f=a.feet
    f.pivot('l',.16,.30,-14)
    for s,t0,t1,x,z,deg,yaw in (('r',.33,.465,-.20,.24,120,-20),('l',.455,.575,.17,.24,225,6),('r',.565,.675,-.18,-.24,360,-40),('l',.665,.775,.14,.30,360,12)):
        p=ry(np.array(float(deg)))@np.array([x,0,z]);f.step(s,t0,t1,x=p[0],z=p[2],yaw=deg+yaw,lift=.055)
    f.step('r',.92,1.08,x=-.15,z=-.24,yaw=360-48,lift=.04)
    f.step('l',1.05,1.22,x=.10,z=.20,yaw=366,lift=.03)
    return a
harvest()

def taunt():
    """Twice the haft on the rim, then the point, held level at one man."""
    a=act('taunt',seconds=1.27,stance=dict(READY,Re=DOWN))
    up=dict(hip=(-.015,.90,-.01),pel=(-16,2,0),chest=(-14,4,0),look=(0,-2))
    beat=dict(up,L=(.20,1.13,.40),Lw=(28,-9,0),R=(-.33,1.18,.16),Rw=(24,38,0),slide=-.02)
    hit=dict(up,chest=(-4,7,1),L=(.17,1.15,.42),Lw=(22,-11,0),R=(-.25,1.15,.29),Rw=(38,24,0),slide=-.02)
    a.at(.17,**beat);a.at(.255,**hit);a.at(.30,**dict(hit,R=(-.255,1.155,.28)))
    a.at(.40,**beat);a.at(.485,**dict(hit,hip=(-.01,.895,.0)));a.at(.53,**dict(hit,R=(-.255,1.155,.28)))
    point_=dict(hip=(.02,.90,.05),pel=(6,2,0),chest=(24,3,1),look=(0,-2),R=(-.13,1.27,.58),Rw=(4,6,0),slide=.12,L=(.38,1.00,.12),Lw=(74,-6,-3))
    a.at(.78,**point_);a.at(1.00,**dict(point_,R=(-.13,1.275,.59),chest=(25,2,1)))
    a.back()
    a.feet.step('l',.52,.72,z=.32,x=.10,yaw=4,lift=.05).step('l',1.04,1.23,z=.20,x=.10,yaw=6,lift=.03)
    return a
taunt()

def flask():
    """Stand the spear in the crook of the shield arm and drink with the right."""
    g=read(OUT/'martim/grips.json')['flask']
    a=Drink(W,'flask',READY,seconds=1.10);acts['flask']=a
    stand=dict(hip=(.0,.905,-.02),pel=(-10,2,0),chest=(-10,4,0),look=(2,-2),L=(.24,1.07,.36),Lw=(30,-5,0),R=(.075,1.20,.285),Rw=(150,86.5,0),slide=-.335)
    a.at(.17,**stand)
    a.at(.30,**dict(stand,chest=(-20,5,-2),look=(-12,14)))
    a.at(.47,**dict(stand,chest=(-8,-3,0),look=(0,-15)))
    a.at(.60,**dict(stand,chest=(-7,-7,0),look=(0,-25),hip=(.0,.905,.0)))
    a.at(.72,**dict(stand,chest=(-7,-7,0),look=(0,-26),hip=(.0,.905,.0)))
    a.at(.85,**dict(stand,chest=(-18,4,-2),look=(-6,4)))
    a.at(.96,**stand)
    a.back()
    a.pour(Hold('martim','r',g['offset'],g['rotation']),
        [(0,'belt',(0,88)),(.30,'belt',(0,88)),(.40,(-.10,.02,.33),(150,55)),(.48,'mouth',(158,8)),(.60,'mouth',(160,-24)),(.71,'mouth',(160,-30)),(.79,(-.10,.02,.33),(150,45)),(.88,'belt',(0,88)),(1.10,'belt',(0,88))],
        leave=.17,grab=.30,drop=.88,take=.97,mouth=(0.,-.056,.150))
    a.marks.update(keep=True)
    a.feet.step('r',.04,.20,x=-.14,z=-.12,yaw=-36,lift=.03).step('r',.94,1.08,x=-.15,z=-.24,yaw=-48,lift=.03)
    return a
flask()

# ---- Against a body at arm's length ----------------------------------------
def close(name,spot=(.13,1.15,1.52),pull=.42,stand=0.):
    """The same blow with the haft drawn back and the elbow kept bent."""
    src=acts[name]
    a=Act(W,name+'_close',src.stance,ms=tuple(round(x*1000) for x in (src.w,src.a,src.r)),step=src.step)
    acts[a.name]=a
    a.feet.plan={k:list(v) for k,v in src.feet.plan.items()}
    T=np.asarray(spot,float)
    a.keys=[]
    for i,(t,p) in enumerate(src.keys):
        q=dict(p);R=np.asarray(q['R'],float);s=float(np.ravel(q['slide'])[0])
        if 0<i<len(src.keys)-1:
            z=R[2] if R[2]<.12 else .12+(R[2]-.12)*pull
            w=float(np.clip((R[2]-.12)/.6,0,1))
            q['R']=(R[0]-.13*w,R[1]+.03*w,z)
            q['chest']=tuple(np.multiply(q['chest'],(1-.35*w,1-stand*w,1.)))
            q['L']=tuple(np.add(q['L'],(.0,.12*stand*w,.42*stand*w)))
            v=T-np.asarray(q['R']);n_=float(np.linalg.norm(v))
            if t<=src.w+src.a+1e-6:
                k=float(ramp(np.array([t]),.30*src.w,.80*src.w)[0])
                q['Rw']=tuple(np.array(q['Rw'],float)*(1-k)+np.array([np.degrees(np.arctan2(v[0],v[2])),np.degrees(np.arcsin(v[1]/n_)),q['Rw'][2]])*k)
                q['slide']=s*(1-k)+(n_-TIP)*k
            else:
                k=float(np.clip((src.end-t)/src.r,0,1));q['slide']=s*(1-k)-.45*k
        a.keys.append((t,q))
    a.strike(T,TIP,ease=src.hit['ease'])
    return a
for k in ('thrust_1','thrust_2','guard_thrust'):close(k)
# The great blows stand taller here. There is no room to dive.
for k in ('heavy','execute'):close(k,stand=.40)
