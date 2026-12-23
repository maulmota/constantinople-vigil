import sys;sys.path.insert(0,'.')
from arms import *
import fighters.martim as M
from act import *
b=rig('martim').bind
for s in 'rl':
    a,t,p=anatomy('martim',s)
    F=unit(b['hand_'+s]-b['lowerarm_'+s]);U=unit(b['lowerarm_'+s]-b['upperarm_'+s])
    print(s,'bind along',a.round(2),'thumb',t.round(2),'palm',p.round(2),'forearm',F.round(2),'upper',U.round(2),'hinge',unit(np.cross(U,F)).round(2),'offset',M.W.hold[s].offset.round(3))
v=np.array([0,1.15,2.7])-np.array([-.12,1.1,.85]);L=np.linalg.norm(v)
st=dict(M.READY,hip=(.035,.815,.10),pel=(20,9,1),chest=(38,15,3),R=(-.12,1.10,.85),Rw=(np.degrees(np.arctan2(v[0],v[2])),np.degrees(np.arcsin(v[1]/L)),0))
for roll in range(-180,180,30):
    M.W.rolls['r']=np.array([float(roll)])
    x=Act(M.W,'x',st,seconds=.05);d=x.solve();a,t,p=anatomy('martim','r')
    H=d.world['hand_r'][0];F=unit(d.pos['hand_r'][0]-d.pos['lowerarm_r'][0])
    print(roll,'F',F.round(2),'along',(H@a).round(2),'thumb',(H@t).round(2),'palm',(H@p).round(2),*(f'{k} {d.proof[k+"_r"][0]:.0f}' for k in ('flex','side','twist')),'haft',x.frame[0,:,1].round(2),'elb',(d.pos['lowerarm_r'][0]-d.pos['upperarm_r'][0]).round(2))
