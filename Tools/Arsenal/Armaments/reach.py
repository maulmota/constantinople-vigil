"""Search the exact wrist envelope before choosing a planted contact frame."""
from motion_alt import *

def candidate(d,g,frame,span):
    axis=frame[:,:,1]
    offset=axis*span[:,None]
    penalties=[]
    for side,goal,preferred in (
        ('r',g,vec3(.184,-.088,.231)),
        ('l',g+offset,vec3(-.189,.145,.23))):
        upper=d.prepare_shoulder(side,goal)
        proj=project(goal-upper+mv(d.world['spine_03'],preferred),axis)
        A=basis(axis,unit(proj))@ry(20. if side=='r' else -20.)
        R=A@palm(d.kind,side).T
        wrist=goal-mv(R,grip(d.kind,side))
        reach=norm(wrist-upper)
        lo,hi=d.limits('upperarm_'+side,'lowerarm_'+side,'hand_'+side)
        alignment=angle(mv(R,d.rig.local['middle_01_'+side]),wrist-upper)
        penalties.append(np.maximum(.0,reach-hi+.004)*1000+np.maximum(.0,lo-reach)*1000+np.maximum(0,alignment-49)*.08)
    return sum(penalties)

def heavy():
    n=30000
    d=Doll('martim',np.linspace(0,1,n))
    rnd=np.random.default_rng(451).uniform
    pitch=rnd(-36,-20,n)
    yaw=rnd(0,10,n)
    span=rnd(.285,.401,n)
    F=aim(yaw,pitch,0)
    goal=vec3(0,.002,1.65)-mv(F,hoe.TIP)
    hips=vec(rnd(-.10,.05,n),rnd(.577,.737,n),rnd(.1,.235,n))
    tilt=rnd(35,63,n)
    twist=rnd(-30,4,n)
    bank=rnd(-3,11,n)
    d.lower(hips,np.full(n,-9),tilt,twist,bank)
    cost=candidate(d,goal,F,span)
    c=cost+np.abs(pitch+23)*.12+np.abs(yaw-4)*.16+np.abs(tilt-43)*.25+np.abs(twist+15)*.13+np.abs(bank-4)*.14+np.abs(span-.358)*12+np.abs(hips[:,2]-.14)*26+np.abs(hips[:,1]-.68)*28+np.abs(hips[:,0])*20
    for i in np.argsort(c)[:5]:
        print(round(c[i],3),round(cost[i],3),np.r_[hips[i],-9,tilt[i],twist[i],bank[i],goal[i],yaw[i],pitch[i],span[i]].round(4))
if __name__=='__main__':heavy()
