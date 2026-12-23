"""Everything Martim does. Stances in martim_base.py, attacks in martim_spear.py."""
from fighters.martim_base import *
from fighters import martim_spear,martim_skills
from moves import *

SLUMP=dict(feet=((.15,.14,14),(-.17,-.26,-44)),hip=(.0,.80,-.06),pel=(-18,10,2),chest=(-20,31,3),look=(4,-16),
    R=(-.36,.84,.10),Rw=(12,-17,0),L=(.34,.84,.16),Lw=(62,-14,-10),slide=.10)
PRONE=dict(Rw=(8,0,0),Lw=(40,-70,0),slide=.10)
BACK=dict(Rw=(-18,2,0),Lw=(80,-72,0),slide=.10)
KNEEL=dict(R=(-.37,.66,.14),Rw=(-150,86,0),slide=.22,L=(.18,.46,.46),Lw=(40,-26,-10))
C=Cast(W,READY,REST,GUARD=GUARD,SLUMP=SLUMP,PRONE=PRONE,BACK=BACK,KNEEL=KNEEL,CARRY=CARRY,CHARGE=CHARGE,STILL='R',
    GUARDED=dict(chest=(-28,14,0),R=(-.30,-.07,.06),Rw=(3,7,0),L=(.10,.03,.40),Lw=(10,-7,0),swingR=(.15,.2,.2),swingL=(.08,.1,.1)),acts=acts)
common(C)
