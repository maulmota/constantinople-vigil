"""Martim Anes. A 2.6 m ash spear and a round shield on a centre grip."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from shared import *

TIP=1.740       # metres from the fist to the point when the slide is zero

def fighter():
    w=Fighter('martim')
    # A round haft turns freely in the fist and lies across the palm.
    w.rolls['r']=np.arange(-180,180,15.)
    w.hold['r'].tilt=(8.,42.)
    w.plate='l'
    w.shaft=(.860,1.740)
    w.fingers=manifest('toxotes')['gripPose']
    return w
W=fighter()

# Spear couched at the short ribs, elbow behind. Shield edge under the eyes,
# far enough ahead to move, close enough to rest on a bent arm. The fist holds
# the haft .10 m behind its balance.
READY=dict(feet=((.10,.20,6),(-.15,-.24,-48)),hip=(-.02,.885,-.02),pel=(-22,4,0),chest=(-26,10,0),look=(0,2),
    R=(-.36,1.00,-.02),Rw=(2,6,0),L=(.18,1.10,.34),Lw=(35,-4,0),slide=.10)
W.home=READY
# Between fights the butt stands on the stones and the shield hangs low.
REST=dict(feet=((.12,.06,10),(-.13,-.07,-22)),hip=(.022,.935,-.005),pel=(-6,1,-2),chest=(-9,3,2),look=(3,1),
    R=(-.37,1.085,.20),Rw=(-150,86,0),L=(.36,.86,.10),Lw=(68,-6,-4),slide=-.21)
# The rim stays under the eyes, the point waits beside it.
GUARD=dict(feet=((.10,.20,8),(-.16,-.23,-46)),hip=(-.015,.850,-.01),pel=(-20,6,0),chest=(-30,13,0),look=(1,1),
    R=(-.35,1.03,-.02),Rw=(3,7,0),L=(.075,1.13,.40),Lw=(10,-7,0),slide=.10)
# All the weight on the back leg, point low and still, shoulder behind the rim.
CHARGE=dict(feet=((.11,.30,6),(-.17,-.30,-52)),hip=(-.05,.775,-.12),pel=(-40,8,-2),chest=(-56,16,-4),look=(2,-2),
    R=(-.36,.95,-.27),Rw=(3,3,0),L=(.09,1.08,.40),Lw=(12,-10,0),slide=.10)

CARRY=dict(R=(-.28,-.22,.02),Rw=(3,5,0),L=(.24,-.02,.27),Lw=(44,-4,-3),swingR=(.35,.45,.55),swingL=(.2,.25,.25),follow=.75,steady=.25,lag=2,
    chest=(-14,12,0),by=dict(run=dict(chest=(-8,22,0),R=(-.27,-.25,.06),Rw=(3,3,0)),sprint=dict(chest=(-6,27,0),R=(-.27,-.25,.08),Rw=(4,2,0),L=(.25,-.04,.24)),
    run_b=dict(chest=(-10,8,0)),walk_l=dict(chest=(-24,11,0)),walk_r=dict(chest=(-24,11,0)),run_l=dict(chest=(-22,14,0)),run_r=dict(chest=(-22,16,0))))

acts={}
def act(name,*a,**k):
    x=Act(W,name,k.pop('stance',READY),*a,**k);acts[name]=x;return x
def point(reach,h=1.15):return np.array([0.,h,reach])
