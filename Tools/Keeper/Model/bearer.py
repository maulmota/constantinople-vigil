"""Five static tool fits. Every limb curve here is measured in a single world pose."""
from wick import *

def grasp(r,s,p,M):
    k='handR' if s<0 else 'handL'
    r.marks[k]=p.tolist()
    x=s*M[:,0];y=M[:,1];z=M[:,2]
    # The inner arcs contact the wrapped 32 mm spindle. Four coils
    # establish its actual working length rather than covering the whole tool.
    for j in range(4):
        o=p+y*((j-1.5)*.048)
        theta=np.linspace(.26,3.91,19)
        rad=.052+.005*np.exp(-theta*1.4)
        d=np.cos(theta[:,None])*x+np.sin(theta[:,None])*z
        q=o+d*rad[:,None]
        start=o+x*.101-.017*z
        r.tube('soot',np.vstack([start,q]),.021,k,n=9,axis=y,cap=True)
        for a,b in [(0,6),(7,12),(13,18)]:
            r.tube('iron' if a!=13 else 'bone',q[a:b+1],.021,k,n=8,axis=y,cap=True)
            r.tube('brass',q[a:b+1]+d[a:b+1]*.019,.0042,k,n=6)
        r.ball('brass',q[0]+.007*x,.023,k,n=9,h=6)
    r.ball('leather',p+.087*x-.014*z,[.059,.117,.089],k,n=15,h=11,R=M)
    q=curve([p+.133*x-.078*y-.023*z,p+.101*x+.026*y-.087*z,
             p+.021*x+.045*y-.073*z,p-.036*x+.052*y-.041*z],16)
    r.tube('iron',q,.036,k,n=10,cap=True)
    r.tube('brass',q[-7:]-.019*z,.017,k,n=8,cap=True)
    w=p+.164*x-.042*y-.07*z
    r.tube('leather',[p+.088*x-.014*z,w],.074,k,n=10,cap=True)
    r.ball('leather',w,.092,k,n=12,h=7)
    return w

def empty(r):
    k='handL';w=v(1.03,1.878,.654) if r.up else v(.895,1.502,1.05)
    if r.brace:w=v(1.18,1.385,.645)
    y=unit(v(.096,-.56,.89) if not r.up else v(.174,-.83,.357))
    x=unit(np.cross(y,Y));z=np.cross(x,y)
    m=np.column_stack((x,y,z))
    p=w+y*.127
    r.marks[k]=p.tolist()
    r.ball('oil',p,[.129,.151,.063],k,n=15,h=9,R=m)
    r.ball('leather',w,.082,k,n=12,h=8)
    for j in range(4):
        dx=(j-1.5)*.059
        root=p+x*dx
        end=root+y*(.343-.056*abs(j-1.4))+x*dx*.64
        q=curve([root,root+.092*y+.021*z,root+.197*y+.032*z+x*dx*.28,end-.026*z,end-.086*z+.01*y],19)
        r.tube('iron',q,np.linspace(.033,.015,len(q)),k,n=8,cap=True)
        r.tube('bone',q[15:]+.005*y,.014,k,n=7,cap=True)
        for i in (5,11):
            r.ball('brass',q[i],.031 if i<10 else .023,k,n=9,h=6)
        r.tube('gold' if 'gold' in r.parts else 'brass',q[1:8]+.029*z,.006,k,n=5)
    q=curve([w,p+.121*x,p+.162*x+.088*y-.025*z,p+.134*x+.154*y-.093*z],11)
    r.tube('iron',q,np.linspace(.052,.024,len(q)),k,n=9,cap=True)
    r.ball('bone',q[-1],.022,k,n=8,h=5)
    return w

def arm(r,s,w):
    k='rightSleeve' if s<0 else 'leftSleeve'
    dressed=getattr(r,'dressed',False)
    a=r.shoulders[s]
    pole=v(s,.28 if r.up and s==-1 else -.166,-.625)
    elbow=hinge(a,w,pole,.869,.849)
    r.marks[k]=elbow.tolist()
    r.ball('rope',a,[.235,.235,.213],k,n=18,h=10)
    for i,(start,end) in enumerate([(a,elbow),(elbow,w)]):
        d=unit(end-start)
        basis=frame(d)
        t=np.linspace(0.,1.,17)[:,None]
        ang=np.linspace(0.,tau,47 if dressed else 55)[None,:]+.51*t
        corr=.019*np.cos(11*ang+1.73*t)+.011*np.sin(18*ang-2.47*t)
        ri=(.247-.071*t if i==0 else .182-.087*t)+corr*(1.-.44*t)
        ri=ri*(1.+.04*np.sin(33*t))
        line=start+(end-start)*t
        surface=line[:,None,:]+vec(ri*np.sin(ang),0,ri*np.cos(ang))@basis.T
        r.net('wick',surface,k)
        # Thin ribbons follow the sleeve instead of a second solid gauntlet.
        for j in range(3,46 if dressed else 54,7):
            r.tube('pitch' if j%3 else 'rope',surface[:,j],.018,k,n=7,cap=True)
        for j in ([5,13] if i==0 else [2,4,13,14]):r.tube('selvedge' if j!=14 else 'rim',surface[j],.011,k,n=5 if dressed else 6)
        if i==0:
            r.ball('wick',elbow,.188,k,n=14,h=8)
            for j in [8,11,16,19]:
                pos=surface[10,j]
                line=curve([surface[7,j],pos-.019*Y,surface[14,j]-.116*Y,elbow-.243*Y+.082*s*X],11)
                r.tube('pitch',line,np.linspace(.027,.009,len(line)),k,n=7,cap=True)
        else:
            r.bell('iron',w,d,[(-.145,.11),(-.075,.118),(-.021,.113),(.022,.098)],k,n=18)
            for t0 in [-.127,-.046]:r.ringed('brass',w+t0*d,d,.119,.012,k,n=16)

def actor(pose):
    r=Clay(pose)
    staff(r);place(r)
    boots(r);coat(r);hood(r)
    right=grasp(r,-1,r.grip,r.orient)
    left=empty(r)
    arm(r,-1,right);arm(r,1,left)
    return r

if __name__=='__main__':
    for pose in POSES:actor(pose).save_study()
