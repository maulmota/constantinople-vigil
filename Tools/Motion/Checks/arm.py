import sys;sys.path.insert(0,'.')
from act import *
import importlib
who,names=sys.argv[1],sys.argv[2].split(',')
M=importlib.import_module('fighters.'+who)
for n in names:
    a=M.acts[n];d=a.solve()
    print(n);q=np.linspace(0,a.end,14)
    ids=np.unique([np.argmin(abs(d.t-x)) for x in np.r_[q,a.w or 0]])
    for i in ids:
        S=d.pos['upperarm_r'][i]
        print(f'{d.t[i]*1000:4.0f}',*(f'{k}{s} {d.wrist[s][k][i]:4.0f}' for s in 'rl' for k in ('flex','side','twist')),'miss',*(f'{d.proof["reach_"+s][i]*100:4.1f}' for s in 'rl'),'S',S.round(2),'g',a.grip[i].round(2),'yaw/el',np.degrees([np.arctan2(a.frame[i,0,1],a.frame[i,2,1]),np.arcsin(a.frame[i,1,1])]).round(0),'sl',a.slide[i].round(2),'elb',(d.pos['lowerarm_r'][i]-S).round(2))
