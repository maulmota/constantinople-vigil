"""Lamp Moth. Cut-glass windows, patinated leadwork and a lantern abdomen."""
from studio import Sculpture, grid, curve, np, vec, sin, cos, tau, pi, rot, easy, pulse, unit

def window(rig, s, bone, outline, centre, lower=False):
    # Cut the outline with rays. Each ray ends on the actual taper of the wing.
    # The panes have bevelled backs as well as fronts, since both are seen in flight.
    outline = np.array(outline)
    centre = np.array(centre)
    n = 16 if lower else 24
    dirs = np.stack((np.cos(np.arange(n)*tau/n),np.sin(np.arange(n)*tau/n)),-1)
    def cross(x,y): return x[0]*y[1]-x[1]*y[0]
    lengths=[]
    for d in dirs:
        best = 1.e3
        for i,a in enumerate(outline):
            v = outline[(i+1)%len(outline)]-a
            if abs(cross(d,v))<1.e-9:continue
            t = cross(a-centre,v)/cross(d,v)
            u = cross(a-centre,d)/cross(d,v)
            if t>0 and -.0001<=u<=1.0001:best=min(best,t)
        assert best<2
        lengths.append(best)
    rad = np.asarray(lengths)
    def xyz(p, z=0.):
        x,y=np.asarray(p).T
        return vec(s*x,y,z-.09*(x-.1)**2+.035*(y-1.2))
    def seam(points,r=.006):
        rig.sweep('lead',xyz(points),r,bone,n=6,shade=.89)
    if lower:
        fractions=[np.full(n,.044),rad*np.where(np.arange(n)%2==0,.72,.46),rad]
    else:
        fractions=[np.full(n,.113),.113+np.maximum(0,rad-.113)*np.where(np.arange(n)%3==0,.48,.35),
                   .113+np.maximum(0,rad-.113)*np.where(np.arange(n)%3==0,.87,.59),rad]
    rows=[centre+dirs*q[:,None] for q in fractions]
    for k,row in enumerate(rows[:-1]):
        seam(np.concatenate((row,row[:1])),.0115 if k==0 else .0065)
    angles=np.arctan2(outline[:,1]-centre[1],outline[:,0]-centre[0])
    for i in range(n):
        seam([row[i] for row in rows])
        j=(i+1)%n
        for k in range(len(rows)-1):
            # Avoid a straight chord across a tapered glass point. Every
            # corner of the scalloped frame is also a vertex of the pane.
            join=[]
            if k==len(rows)-2:
                arc=(angles-i*tau/n)%tau
                join=[outline[m] for m in np.argsort(arc) if 1.e-6<arc[m]<tau/n-1.e-6]
            corners=np.array([rows[k][i],rows[k+1][i],*join,rows[k+1][j],rows[k][j]])
            tint=.72+.27*rig.rng.random()
            if lower:m='garnet' if k==0 else ('ivory' if i%4==0 else 'lapis')
            else:m=('ivory' if i%3 else 'honey') if k==0 else ('garnet' if k==1 else 'lapis')
            # Small uneven inward facets catch a different reflection in each pane.
            mid=corners.mean(0)
            inner=mid+(corners-mid)*.82
            q=np.concatenate((xyz(corners),xyz(inner,.016),xyz(mid,.020)[None],xyz(inner,-.016),xyz(mid,-.020)[None]))
            faces=[]
            count=len(corners)
            back=2*count+1
            for a in range(count):
                b=(a+1)%count
                faces.extend(((a,b,b+count),(a,b+count,a+count),(a+count,b+count,2*count),
                              (b,a,a+back),(b,a+back,b+back),(b+back,a+back,3*count+1)))
            rig.mesh(m,q,faces,bone,tint,reverse=s<0)
    # Reinforce the glass point and leading edge with two real raised brass wires.
    rim=np.concatenate((outline,outline[:1]))
    rig.sweep('lead',xyz(rim),.011,bone,n=7)
    rig.sweep('brass',xyz(rim,.01),.0039,bone,n=5)
    mid=xyz(centre)
    R=.048 if lower else .113
    rig.oval('flame',mid,[R,R,R*.37],bone,n=24,h=9)
    rig.ring('brass',mid,R,R,.009,bone,n=30,sides=7,rotation=rot(90,0,0))
    for i in range(0,n,3 if not lower else 4):
        rig.oval('brass',xyz(rows[1][i],.012),.009,bone,n=6,h=4)

def build():
    r=Sculpture('lamp_moth',1.95)
    root=r.bone('thorax','root',[0,1.26,0])
    belly=r.bone('abdomen',root,[0,1.14,0])
    head=r.bone('head',root,[0,1.405,.045])
    r.socket('head',head,[0,.09,0]);r.socket('chest',root,[0,.02,.075])
    r.material('lead','604233',.79,.45,'bronze')
    r.material('brass','e8af67',.79,.41,'bronze')
    r.material('velvet','2b1b24',.035,.93)
    r.material('eyes','241911',.32,.22,glow=('964b26',.14))
    r.material('honey','dd8622',.18,.35,'glass',('e56812',.52))
    r.material('flame','ffaf25',.19,.28,'glass',('ff8511',2.1))
    r.material('ivory','f3dfaf',.16,.36,'glass',('ffdb9c',.27))
    r.material('lapis','193b94',.31,.36,'glass',('193abb',.24))
    r.material('garnet','9d1835',.21,.35,'glass',('c51736',.36))

    r.oval('velvet',[0,1.296,.01],[.17,.219,.139],root,n=23,h=13)
    r.oval('velvet',[0,1.494,.046],[.102,.107,.099],head,n=20,h=10)
    # Hand-placed silhouette type, deterministic combing direction and length.
    for _ in range(645):
        a=r.rng.uniform(0,tau); d=r.rng.uniform(-1,1); b=(1-d*d)**.5
        angle=np.array([sin(a)*b,d,cos(a)*b])
        p=np.array([0,1.296,.01])+angle*[.166,.216,.135]
        v=angle*.026+r.rng.uniform(.021,.065)*unit(angle-[0,1.7,.1])
        lateral=np.array([cos(a),0,-sin(a)])*r.rng.uniform(.004,.014)
        up=unit(np.cross(v,lateral))*.007
        q=np.array([p-lateral,p+up,p+lateral,p-up,p+v])
        r.mesh('velvet',q,[[0,1,4],[1,2,4],[2,3,4],[3,0,4]],root,r.rng.uniform(.4,1.24))
    # Amber vessel and a cage of chased hoops.
    profile=np.array([[.587,.006],[.62,.018],[.69,.05],[.77,.091],[.87,.12],[.98,.128],[1.058,.117],[1.143,.076],[1.17,.01]])
    curve_b=curve(profile,29)
    r.lathe('flame',curve_b,belly,n=28,uvscale=(1.4,2.2))
    for y,rr in profile[1:-1]:
        r.ring('lead',[0,y,0],rr+.002,rr+.002,.008,belly,n=25)
        r.ring('brass',[0,y+.002,0],rr+.006,rr+.006,.0037,belly,n=24,sides=5)
    for a in np.arange(10)*tau/10:
        y,rr=curve_b.T
        t=a+.16*np.sin((y-.5)*7)
        r.sweep('lead',vec(np.sin(t)*rr,y,np.cos(t)*rr),.0036,belly,n=4)
    r.oval('brass',[0,.585,0],[.018,.026,.018],belly)
    # The proboscis unrolls in front of the face.
    t=np.linspace(0,1,26)
    spiral=t*2.38*pi
    rad=.045*(1-.88*t)
    pts=vec(.02+rad*np.sin(spiral),1.354+rad*np.cos(spiral),.219+0*t)
    pts=np.concatenate(([[.002,1.475,.132],[-.003,1.454,.166],[.004,1.421,.195]],pts))
    r.sweep('brass',pts,np.linspace(.009,.003,len(pts)),head,n=7,cap=True)
    for s,label in [(-1,'R'),(1,'L')]:
        wing=r.bone('wing'+label,root,[s*.093,1.33,-.018])
        lower=r.bone('fan'+label,root,[s*.105,1.223,-.039])
        tail=r.bone('tail'+label,lower,[s*.595,.9,-.042])
        antenna=r.bone('feeler'+label,head,[s*.034,1.55,.035])
        r.oval('eyes',[s*.078,1.503,.11],[.041,.061,.044],head,n=14,h=9)
        r.ring('brass',[s*.076,1.503,.117],.04,.06,.006,head,n=18,sides=5,rotation=rot(90,0,0))
        # Feathered antennae flex separately from the head.
        stalk=curve([[s*.031,1.55,.042],[s*.083,1.66,.055],[s*.178,1.733,.078],
                     [s*.331,1.792,.057],[s*.405,1.861,.025]],24)
        r.sweep('brass',stalk,np.linspace(.009,.002,len(stalk)),antenna,n=6)
        for i in range(1,len(stalk)-1):
            t=i/(len(stalk)-1)
            p=stalk[i]
            d=unit(stalk[i+1]-stalk[i-1])
            normal=np.array([-d[1]*s,d[0]*s,0])
            for f in [-1,1]:
                span=.07*sin(pi*t)**.66
                r.sweep('brass',[p,p+span*(normal*.62*f+d*.16),p+span*(normal*f+d*.63)],
                        [.0038,.003,.00042],antenna,n=4)
        # Six hinged legs, each finished with a return hook.
        for i in range(3):
            y=1.278-i*.061
            b=r.bone('tarsus'+label+str(i),root,[s*.095,y,.081])
            reach=.29-.031*i
            path=np.array([[s*.08,y,.08],[s*(reach-.09),y-.038,.116],[s*reach,y-.126,.18],
                           [s*(reach+.02),y-.213,.155],[s*(reach+.01),y-.253,.132],[s*(reach-.009),y-.27,.142]])
            r.sweep('lead',path,[.025,.017,.011,.008,.006,.001],b,n=7)
            for joint,p in enumerate(path[1:4]): r.oval('brass',p,.014*(1-.19*joint),b,n=7,h=5)
        window(r,s,wing,[[.09,1.36],[.35,1.557],[.624,1.743],[.835,1.82],[1.045,1.858],[1.181,1.83],
                [1.197,1.777],[1.156,1.63],[1.019,1.374],[.916,1.24],[.812,1.19],[.701,1.195],[.36,1.284],[.1,1.277]],
                [.718,1.508])
        window(r,s,lower,[[.1,1.251],[.315,1.27],[.565,1.19],[.721,1.112],[.8,1.02],
                [.721,.993],[.666,.877],[.613,.861],[.578,.903],[.463,.911],[.315,.984],[.178,1.12]],
                [.49,1.077],True)
        stream=curve([[s*.643,.925,-.032],[s*.639,.802,-.04],[s*.733,.594,-.036],
                     [s*.868,.449,.016],[s*.896,.329,.012],[s*.858,.246,-.026]],24)
        width=.056*np.linspace(1,.04,len(stream))**2
        r.sweep('garnet',stream,width,tail,n=8,r2=width*.34,axis=(1,0,0))
        for f in [-1,1]:
            r.sweep('brass',stream+vec(width*f,0,0),np.linspace(.007,.001,len(stream)),tail,n=5)

    def pose(t,u,mode='',wind=1.,active=.15):
        freq={'idle':6,'walk':6,'drink':5,'enshroud':4,'singe':4,'spawn':5,'staggered':4}.get(mode,4)
        a=tau*u*freq
        wave=sin(a)
        land=easy(u*1.55) if mode in ('death','executed') else 0.
        stunned=1 if mode=='staggered' else 0.
        hit=sin(u*pi)**2 if mode.startswith('hit') else 0.
        suck=easy(t/.79)*(1-easy((t-1.56)/.51)) if mode=='drink' else 0.
        cast=pulse(t,wind,.27,.38) if mode=='singe' else 0.
        rise=1-easy(u*1.5) if mode=='spawn' else 0.
        now=(1-land)*(1-stunned*.78)
        f={'thorax':(-3+4*sin(a*.5)+24*suck-35*cast-22*hit-54*land,6*sin(tau*u),5*sin(tau*u)+75*land,
                     .025*sin(tau*u),.052*cos(a*.5)*now+.17*suck-.96*land-.52*stunned-.2*hit-.58*rise,.27*cast),
           'abdomen':(5+15*sin(a*.5-.6)+18*suck,0,6*sin(tau*u)+24*stunned),
           'head':(-12*suck-5*sin(tau*u),8*cos(tau*u),-3*cos(a*.5))}
        for s,label in [(-1,'R'),(1,'L')]:
            f['wing'+label]=(5*wave, s*(12+38*wave*now+27*cast+52*rise),s*(4*cos(a)+12*suck-30*land))
            f['fan'+label]=(-6*sin(a-.4),s*(20+26*sin(a-.65)*now+17*cast),s*(-6+6*wave-12*land))
            f['tail'+label]=(-8+15*cos(a-.8),0,s*9*sin(a-.9))
            f['feeler'+label]=(-4+9*cos(a*.5),0,s*(6*cos(a*.5)+18*suck))
            for i in range(3):f['tarsus'+label+str(i)]=(-12+11*cos(a*.5+i*.63)+23*suck,0,s*(5*cos(a-i*.63)+14*cast))
        return f
    for mode,duration,loop in [('idle',1.8,True),('walk',1.35,True),('enshroud',1.56,True),('spawn',1.42,False),
                 ('hit_light',.36,False),('hit_heavy',.52,False),('staggered',1.6,True),('death',1.25,False),('executed',1.15,False)]:
        r.clip(mode,duration,lambda t,u:pose(t,u,mode),loop,speed=3.6 if mode=='walk' else None)
    for mode,wind,active,rec in [('drink',1.35,.25,.48),('singe',.83,.16,.72)]:
        r.clip(mode,wind+active+rec,lambda t,u:pose(t,u,mode,wind,active),contact=wind,active=active)
    r.save()

if __name__=='__main__':build()
