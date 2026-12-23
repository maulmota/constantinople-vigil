"""Martim's spear attacks. Imported by martim.py, which owns the stances."""
from shared import *
from fighters.martim_base import *

# ---- Thrusts --------------------------------------------------------------
def thrust(name,ms,reach,step,*,h=1.15,deep=0.,passing=False):
    """Load over the back leg, drive the hip, then the shoulder, then the fist."""
    a=act(name,ms=ms,step=step)
    w,on,rec=a.w,a.a,a.r
    T=point(reach,h)
    a.aim(.42*w,T,TIP,hip=(-.045,.862,-.10-.35*step*.42),pel=(-36,6,-1),chest=(-46,9,-3),R=(-.34,1.03,-.20),L=(.15,1.15,.42),Lw=(16,-8,0),slide=.10,look=(2,3))
    a.aim(.74*w,T,TIP,hip=(.0,.825,.02),pel=(-8,8,0),chest=(-12,13,-1),R=(-.25,1.02,.22),L=(.23,1.12,.36),Lw=(44,-5,0),slide=.10)
    a.aim(w,T,TIP,hip=(.035,.815-deep,.10),pel=(20,9,1),chest=(38,15,3),R=(-.09,1.01,.80),L=(.36,1.08,.16),Lw=(68,-8,0))
    a.aim(w+on,T,TIP,hip=(.04,.81-deep,.12),pel=(22,9,1),chest=(41,16,3),R=(-.085,1.01,.81),L=(.375,1.07,.14),Lw=(72,-8,0))
    a.at(w+on+.36*rec,hip=(.015,.83,.07),pel=(-2,6,0),chest=(4,11,1),R=(-.24,1.02,.38),Rw=(4,3,0),slide=.10,L=(.27,1.10,.28),Lw=(52,-6,0))
    a.at(w+on+.72*rec,hip=(-.015,.872,-.005),pel=(-19,4,0),chest=(-22,10,0),R=(-.355,1.01,.03),Rw=(2,5,0),slide=.10,L=(.19,1.10,.335),Lw=(37,-4,0))
    a.back()
    f=a.feet
    if passing:
        # The rear foot passes. The whole right side follows the point.
        f.pivot('l',.05*w,w,-4)
        f.step('r',.06*w,w+.01,z=step+.44,x=-.13,yaw=-6,lift=.07)
        f.step('r',w+on+.05*rec,w+on+.70*rec,z=-.24+step,x=-.15,yaw=-48,lift=.06)
        f.step('l',w+on+.50*rec,a.end-.005,z=.20+step,x=.10,yaw=6,lift=.03)
    else:
        f.step('l',.06*w,w-.005,z=.20+step+.22,x=.09,yaw=2,lift=.06)
        f.step('r',.42*w,w+.035,z=step-.43,x=-.15,yaw=-34,lift=.018)
        f.step('r',w+on+.10*rec,w+on+.62*rec,z=-.24+step,x=-.15,yaw=-48,lift=.04)
        f.step('l',w+on+.46*rec,a.end-.005,z=.20+step,x=.10,yaw=6,lift=.03)
    a.strike(T,TIP)
    return a
thrust('thrust_1',(180,80,260),2.70,.45)
thrust('thrust_2',(170,80,260),2.80,.50,passing=True)

def sweep():
    """Coil right with the haft let out to its heel, then reap from hip to hip."""
    a=act('sweep_3',ms=(260,110,380),step=.30)
    t0,t1=16/60.,22/60.
    def arc(t):
        b=np.radians(-85.+170.*np.clip((t-t0)/(t1-t0),-.04,1.04))
        return np.stack([2.70*np.sin(b),np.full_like(b,1.05),2.70*np.cos(b)],-1)
    at=lambda deg:np.array([2.70*np.sin(np.radians(deg)),1.05,2.70*np.cos(np.radians(deg))])
    a.at(.085,hip=(-.05,.860,-.09),pel=(-40,5,-2),chest=(-54,8,-4),R=(-.47,1.05,-.16),Rw=(-46,2,0),slide=.22,L=(.09,1.16,.42),Lw=(8,-6,0),look=(-3,2))
    a.at(.180,hip=(-.055,.835,-.10),pel=(-50,6,-3),chest=(-80,11,-6),R=(-.60,1.08,-.18),Rw=(-122,-2,0),slide=.42,L=(.05,1.16,.40),Lw=(-4,-4,0),look=(-4,2))
    a.aim(t0,at(-85),TIP,hip=(-.02,.815,-.02),pel=(-20,7,-1),chest=(-46,13,-2),R=(-.56,1.05,.16),L=(.24,1.14,.32),Lw=(44,-4,0),look=(0,2))
    a.aim(.5*(t0+t1),at(0),TIP,hip=(.02,.81,.03),pel=(14,8,1),chest=(18,15,3),R=(-.08,1.04,.60),L=(.42,1.12,.10),Lw=(80,-4,0))
    a.aim(t1,at(85),TIP,hip=(.045,.815,.04),pel=(38,7,2),chest=(66,13,5),R=(.44,1.06,.36),L=(.46,1.12,-.12),Lw=(112,-2,0),look=(5,2))
    a.at(.440,hip=(.05,.825,.03),pel=(44,6,3),chest=(78,10,5),R=(.46,1.11,.22),Rw=(126,3,0),slide=.42,L=(.44,1.11,-.18),Lw=(124,0,0),look=(6,2))
    a.at(.560,hip=(.02,.850,.02),pel=(18,5,1),chest=(30,9,2),R=(.10,1.12,.36),Rw=(58,8,0),slide=.30,L=(.40,1.10,.10),Lw=(80,-2,0),look=(3,2))
    a.at(.665,hip=(-.012,.874,-.01),pel=(-14,4,0),chest=(-16,10,0),R=(-.32,1.02,.08),Rw=(8,7,0),slide=.14,L=(.22,1.10,.32),Lw=(42,-4,0),look=(0,2))
    a.back()
    f=a.feet
    f.step('l',.05,.245,z=.20+.30+.10,x=.17,yaw=16,lift=.05)
    f.pivot('r',.16,.36,-6)
    f.step('r',.40,.60,z=-.24+.30,x=-.15,yaw=-48,lift=.05)
    f.step('l',.55,.735,z=.20+.30,x=.10,yaw=6,lift=.03)
    a.strike(arc,TIP,t0=t0,t1=t1,ease=(.035,.05))
    return a
sweep()

def home(a,t):
    """Close an action that began in another stance on the fighting stance."""
    return a.at(t,**{k:v for k,v in READY.items() if k!='feet'})

def heavy():
    """A running couched charge. Two real steps carry the metre and more."""
    a=act('heavy',ms=(420,120,480),step=1.20,stance=CHARGE)
    T=point(3.20)
    a.at(.10,hip=(-.055,.755,-.17),pel=(-45,8,-2),chest=(-63,16,-5),R=(-.37,.96,-.36),Rw=(4,3,0),L=(.08,1.09,.42),Lw=(8,-10,0),slide=.09)
    a.at(.235,hip=(-.01,.850,.05),pel=(-12,14,0),chest=(-34,22,-2),R=(-.35,.98,-.12),Rw=(4,3,0),L=(.12,1.10,.46),Lw=(18,-12,0),slide=.12,look=(1,0))
    a.aim(.340,T,TIP,hip=(.0,.850,.17),pel=(0,16,0),chest=(-8,25,0),R=(-.26,1.02,.38),L=(.25,1.08,.56),Lw=(42,-13,0),slide=.22)
    a.aim(.420,T,TIP,hip=(.035,.790,.25),pel=(22,14,2),chest=(42,26,4),R=(-.09,1.00,.99),L=(.38,1.00,.24),Lw=(74,-14,0))
    a.aim(.540,T,TIP,hip=(.04,.770,.28),pel=(26,14,2),chest=(47,28,4),R=(-.085,.985,1.00),L=(.40,.98,.20),Lw=(82,-14,0),look=(0,-1))
    a.at(.690,hip=(.02,.80,.20),pel=(8,11,1),chest=(16,20,2),R=(-.24,1.01,.58),Rw=(4,5,0),slide=.16,L=(.32,1.05,.28),Lw=(58,-9,0))
    a.at(.860,hip=(-.01,.860,.05),pel=(-14,6,0),chest=(-16,12,0),R=(-.34,1.01,.12),Rw=(3,6,0),slide=.10,L=(.22,1.10,.33),Lw=(42,-5,0))
    home(a,1.02)
    f=a.feet
    f.step('r',.05,.225,z=.62,x=-.14,yaw=-16,lift=.10)
    f.step('l',.20,.415,z=1.20+.60,x=.09,yaw=2,lift=.09)
    f.step('r',.335,.445,z=1.20-.36,x=-.15,yaw=-30,lift=.02)
    f.step('r',.60,.82,z=1.20-.24,x=-.15,yaw=-48,lift=.05)
    f.step('l',.80,.985,z=1.20+.20,x=.10,yaw=6,lift=.04)
    a.strike(T,TIP,ease=(.06,.10))
    return a
heavy()

def execute():
    """Wrench the point back a hand's width, then put the whole back behind it."""
    S=dict(CHARGE,feet=((.09,.40,3),(-.15,-.30,-36)),hip=(-.01,.815,.02),pel=(-14,9,0),chest=(-20,18,-2),R=(-.30,1.00,.22),Rw=(4,3,0),slide=.20,L=(.20,1.09,.38),Lw=(34,-10,0))
    a=act('execute',ms=(420,120,480),stance=S)
    T=point(3.20)
    a.at(.17,hip=(-.05,.790,-.12),pel=(-38,7,-2),chest=(-58,14,-5),R=(-.37,.98,-.26),Rw=(4,3,0),slide=.12,L=(.09,1.12,.42),Lw=(8,-10,0))
    a.aim(.33,T,TIP,hip=(-.01,.820,.10),pel=(-6,12,0),chest=(-20,22,-1),R=(-.30,1.00,.24),slide=.20,L=(.24,1.09,.52),Lw=(36,-12,0))
    a.aim(.42,T,TIP,hip=(.035,.755,.27),pel=(22,15,2),chest=(43,29,4),R=(-.09,.98,1.00),L=(.38,.97,.24),Lw=(76,-15,0),look=(0,-3))
    a.aim(.54,T,TIP,hip=(.04,.735,.31),pel=(26,16,2),chest=(48,32,5),R=(-.085,.96,1.02),L=(.40,.95,.20),Lw=(84,-15,0),look=(0,-4))
    a.at(.66,hip=(.02,.765,.22),pel=(12,12,1),chest=(24,24,2),R=(-.20,.99,.72),Rw=(4,4,0),slide=.24,L=(.36,1.00,.24),Lw=(66,-10,0),look=(0,-2))
    a.at(.80,hip=(-.03,.830,-.02),pel=(-20,5,-1),chest=(-26,11,-2),R=(-.36,1.01,-.06),Rw=(4,6,0),slide=.12,L=(.18,1.10,.37),Lw=(34,-6,0),look=(0,1))
    home(a,1.02)
    f=a.feet
    f.step('l',.20,.415,z=.62,x=.09,yaw=2,lift=.10)
    f.pivot('r',.20,.42,-24)
    f.step('l',.66,.86,z=.20,x=.10,yaw=6,lift=.05)
    f.step('r',.80,.985,z=-.24,x=-.15,yaw=-48,lift=.03)
    a.strike(T,TIP,ease=(.06,.09))
    return a
execute()

def guard_thrust():
    """The shield never leaves. Only the hip and the far shoulder travel."""
    a=act('guard_thrust',ms=(180,80,260),step=.45,stance=GUARD)
    T=point(2.70)
    a.aim(.070,T,TIP,hip=(-.045,.840,-.13),pel=(-32,7,-1),chest=(-44,12,-2),R=(-.35,1.05,-.17),L=(.07,1.15,.41),Lw=(6,-7,0),slide=.10)
    a.aim(.130,T,TIP,hip=(-.005,.820,.0),pel=(-10,9,0),chest=(-16,16,0),R=(-.28,1.04,.24),L=(.12,1.14,.41),Lw=(14,-8,0),slide=.12)
    a.aim(.180,T,TIP,hip=(.02,.80,.09),pel=(8,10,1),chest=(20,18,2),R=(-.20,1.03,.72),L=(.21,1.11,.34),Lw=(26,-9,0))
    a.aim(.260,T,TIP,hip=(.022,.795,.11),pel=(10,10,1),chest=(22,19,2),R=(-.195,1.02,.735),L=(.215,1.11,.33),Lw=(28,-9,0))
    a.at(.370,hip=(.0,.825,.05),pel=(-8,8,0),chest=(-8,15,0),R=(-.30,1.03,.28),Rw=(3,6,0),slide=.12,L=(.12,1.13,.39),Lw=(16,-8,0))
    a.back()
    f=a.feet
    f.step('l',.012,.174,z=.20+.45+.17,x=.09,yaw=3,lift=.05)
    f.step('r',.09,.225,z=.45-.40,x=-.16,yaw=-36,lift=.018)
    f.step('r',.285,.42,z=-.23+.45,x=-.16,yaw=-46,lift=.035)
    f.step('l',.385,.51,z=.20+.45,x=.10,yaw=8,lift=.025)
    a.strike(T,TIP)
    return a
guard_thrust()
