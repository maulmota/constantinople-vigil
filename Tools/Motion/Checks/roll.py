import sys;sys.path.insert(0,'.')
from act import *
import fighters.martim as M
a=M.acts['thrust_1']
for roll in range(-180,180,30):
    M.W.rolls['r']=np.array([float(roll)])
    d=a.solve()
    out=[]
    for t in (0,.18,.24):
        i=np.argmin(abs(d.t-t));S=d.pos['upperarm_r'][i]
        out.append(f"{t*1000:3.0f}: flex {d.proof['flex_r'][i]:4.0f} side {d.proof['side_r'][i]:4.0f} tw {d.proof['twist_r'][i]:4.0f} elb {(d.pos['lowerarm_r'][i]-S).round(2)}")
    print(roll,' | '.join(out))
