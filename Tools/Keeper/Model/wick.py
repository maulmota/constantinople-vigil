"""Silhouette pieces for the Keeper. Charred rope, compressed linen and lamp oil."""
from form import *

def place(r):
    up=r.pose=='reach'
    brace=r.pose in ('sweep','tamp')
    r.brace=brace
    r.up=up
    r.height=3.25075775 if up else 2.345 if brace else 2.705
    r.hip=v(.341,1.34,-.489) if brace else v(-.024,1.64,-.155)
    r.chest=v(.245,r.height,-.400) if brace else v(.013,r.height,.001 if up else .182)
    r.face=r.chest+(v(0,.271,.267) if up else v(.021,.262,.508))
    r.facer=rot(-28 if up else 12.,-27 if up else 18.,4.3 if up else -5.7)
    r.gap=.105 if up else .057
    r.marks.update(chest=r.chest.tolist(),face=r.face.tolist())
    r.shoulders={s:r.chest+v(.617*s,-.068*s if up else .039*s,-.051 if up else .026) for s in [-1,1]}

def shell(r,t,theta,extra=0.):
    # The weft folds away from a tall cut in the front of the coat.
    h=profile(t,[.17,.451,.973,1.49,r.height-.548,r.height-.258,r.height+.012])
    dx=profile(t,[.826,.767,.662,.52,.476,.614,.628])
    dz=profile(t,[.708,.628,.545,.431,.381,.366,.273])
    shift=np.clip((h-.43)/(r.height-.43),0,1)
    x=r.hip[0]+(r.chest[0]-r.hip[0])*shift**2
    z=r.hip[2]+(r.chest[2]-r.hip[2])*shift**2.9
    if r.brace:
        x*=.54+.46*np.clip(h,0,1)
        z-=.097
    rear=.5-.5*np.cos(theta)
    a=theta+.054*np.sin(theta*3.2+t*4.11)*np.sin(theta)**2
    cords=np.cos(theta*25.+.72*np.sin(3*t+theta*7.))*.36+np.cos(13*theta+t*2.76)*.52+.31*np.cos(theta*41-t*6.)
    fold=.052*(1.-.53*t)*cords+.012*np.sin(6*t+theta*9.)+.017*np.cos(theta*7.-t*2.7)
    fold*=.4+.6*np.minimum(1,abs(np.sin(theta))*4)
    drop=(.033*np.cos(theta*22+.25)+.024*np.cos(theta*7.1)+.041*np.sin(15*theta)+.071*np.cos(theta))*(1.-t)**5
    return vec(x+(dx+fold+extra)*np.sin(a),h+drop,
               z+(dz+fold+extra+.25*rear*(1.-t)**3)*np.cos(a))

def coat(r):
    dressed=getattr(r,'dressed',False)
    u,t=grid(136,33 if dressed else 39)
    def opening(t):return r.gap+.211*(1-t)**4+.034*np.sin(t*pi)**4
    a=opening(t)+(tau-2*opening(t))*u
    p=shell(r,t,a)
    r.net('wick',p,'coat',wrap=False)
    if dressed:
        # The facing can use a looser weave than the exterior.
        lining=shell(r,t[::3,::2],a[::3,::2],-.092)
        r.net('pitch',lining,'coat',wrap=False,reverse=True)
    else:r.net('pitch',shell(r,t,a,-.044),'coat',wrap=False,reverse=True)
    # A luminous seam sits behind the selvedge, opening into a shallow door.
    c=(p[:,0]+p[:,-1])*.5
    path=c.copy();path[:,2]-=.031
    path[:3,1]+=[.104,.052,.024]
    w=.018+.019*np.sin(pi*t[:,0])**2+.018*r.up
    w[[0,-1]]=.006
    r.net('light',np.stack((path-w[:,None]*X,path+w[:,None]*X),axis=1),'slit',wrap=False)
    r.marks['slit']=path[23].tolist()
    for s in (-1,1):
        edge=p[:,0 if s>0 else -1]
        alt=path+X*w[:,None]*s
        r.net('ember',np.stack((alt,edge-Z*.023),axis=1),'slit',wrap=False,reverse=s<0)
        r.tube('selvedge',edge,.026,'coat',n=8,cap=True)
        r.tube('rim',edge+Z*.024,.005,'coat',n=6)
        r.tube('burn',edge+X*.038*s,.023,'coat',n=7,cap=True)
    # Long folded strips terminate in separated cords. Leave the opening clean.
    for j in range(36):
        phase=(j+.5)*tau/36
        ss=np.linspace(.05,.963,19 if dressed else 27)
        angle=phase+.018*np.sin(5*ss+phase*4)
        if min(phase,tau-phase)<.37:continue
        points=shell(r,ss,angle,.007)
        thickness=.015+.013*np.sin(pi*ss)**2
        r.tube('rope' if j%4 else 'pitch',points,thickness,'coat',n=6,
               r2=thickness*.53,axis=v(cos(phase),0,-sin(phase)),cap=True)
        k=points[0].copy()
        tip=k.copy();tip[1]=max(.026,p[0,int(j*136/36),1]-.041)
        tip+=v(.028*sin(phase),0,.053*cos(phase))
        r.tube('pitch',[points[3],points[1],k,tip],[.017,.016,.021,.009],'coat',n=7,cap=True)
        if j%3==0:r.ringed('brass',k,Y,.024,.007,'coat',n=8)
    for i in (1,3,23 if dressed else 27):
        r.tube('selvedge' if i!=3 else 'rope',p[i],.010 if i<4 else .019,'coat',n=6)
    # Two layers of heavy shoulder folds. The lining has only a narrow brass rim.
    for side in [-1,1]:
        for j in range(2):
            u,t=grid(46,10) if dressed else grid(52,14)
            a=side*(.142+u*3.04+.103*t+.054*np.sin(pi*t+5*u))
            widths=(.343+.513*np.sin(t*pi*.67)**.9+.049*j)
            y=.335-.08*j-(.452+.304*np.sin(pi*u)**2+.172*j)*t
            y+=.047*np.sin(5.25*u*pi+1.32)*t-.125*(.5-.5*np.cos(a))*t
            folds=t*(.029*np.cos(11*a+3*t)+.017*np.cos(23*a+4.1*t))
            q=r.chest+vec((widths+folds)*np.sin(a),y,
                  (.272+.143*np.sin(t*pi*.73)+.034*j+folds)*np.cos(a)+.087+.065*(1-t))
            r.net('pitch' if j else 'rope',q,'mantle',wrap=False,reverse=side>0)
            r.tube('selvedge' if j else 'weft',q[-1],.013,'mantle',n=6)
            r.tube('burn',q[:,0],.019,'mantle',n=7)
            for n in range(5,45 if dressed else 51,4):
                line=q[:,n]
                r.tube('wick' if j else 'rope',line,np.linspace(.008,.026,len(line)),'mantle',n=6)
                if j and n%8==1:r.ball('bone',line[-1],[.013,.023,.014],'mantle',9,6)
    # The upper seam disappears into the throat.
    top=path[-1]
    r.tube('light',curve([top-.08*Y,top,top+.11*Y-.013*Z,r.face-.156*Y-.038*Z],10),
          .022,'slit',n=8,cap=True)

def hood(r):
    c=r.face;B=r.facer
    def turn(p):return c+np.asarray(p)@B.T
    # Slumped bell cowl. A doubled rolled edge flattens at the brow.
    u,t=grid(78,27)
    a=u*tau
    x=(.262+.124*np.sin(t*pi*.899)+.031*np.cos(15*a+t*4.2)*t)*np.sin(a)
    y=(.353+.064*np.sin(pi*t)-.019*np.cos(t*pi))*np.cos(a)-.043*t-.126*t*t
    z=.106-.18*t-.512*t*t+.062*np.cos(a)
    shell=turn(vec(x,y,z))
    r.net('pitch',shell,'hood')
    r.tube('rope',shell[0],.033,'hood',n=10)
    r.tube('selvedge',shell[0]+B[:,2]*.027,.009,'hood',n=8)
    r.tube('burn',shell[4],.019,'hood',n=8)
    # Hollow arch of the hood has a short, scorched peak.
    t=np.linspace(-1,1,28)
    for i in range(10):
        s=i/9
        span=.91+.48*s
        line=turn(vec((.268+.097*s)*np.sin(t*span),(.341+.061*s)*np.cos(t*span)+.05*np.exp(-t*t*44),
                       .204-.394*s+.027*np.cos(t*5.8)))
        r.tube('wick' if i%3 else 'rope',line,.032,'hood',n=7,cap=True)
    # A single shaped oil surface. The low meniscus takes a warm return
    # from the aperture. White pinpoints look towards the escaping name.
    u,t=grid(88,40)
    a=(u-.5)*tau
    h=-.299+.616*t
    girth=(.174+.065*t)*np.maximum(0.,np.sin(pi*t))**.46
    x=girth*np.sin(a)
    relief=.024*np.exp(-((h-.074-.21*abs(x))/.046)**2)
    relief+=.024*np.exp(-((h+.044)/.103)**2-(x/.051)**2)
    relief-=.014*np.exp(-((h-.024)/.022)**2-((abs(x)-.082)/.062)**2)
    front=.089+.164*np.cos(a)*np.sin(t*pi)**.55
    face=turn(vec(x,h,front+relief+.002*np.sin(53*h+13*x)))
    r.net('face',face,'face')
    r.ball('black',turn([0,0,-.016]),[.268,.348,.152],'face',26,17,B)
    r.marks['face']=turn([0,.041,.257]).tolist()
    r.marks['head']=c.tolist()
    for side in (-1,1):
        for n in range(4):
            q=np.linspace(.0,1,10)
            p=turn(vec(side*(.192+.022*n+.034*np.sin(q*pi)),.18-.438*q-.117*q*q-.017*n,
               .085-.034*n+.031*np.sin(pi*q)))
            r.tube('burn' if n==0 else 'wick',p,np.linspace(.034,.013,len(p)),'hood',n=8,cap=True)
        spot=turn([.079*side+.009,.033,.235])
        r.ball('glint',spot,[.018,.012,.022],'face',12,7,B)
        r.ball('amber',spot-.025*Y- .004*side*X,.008,'face',9,6)
        # Light streaks break on oil. No broad painted mask.
        line=face[11:23,44+side*8]
        r.tube('oil',line,.004,'face',n=6)
    r.ball('glint',turn([.039,.057,.261]),[.008,.016,.008],'face',9,6,B)
    # Narrow throat load and a double rope cinch follow the stoop.
    r.tube('black',curve([r.chest-.19*Y,r.chest+.12*Y,c-.16*Y-.11*B[:,2],c],10),
           np.linspace(.237,.162,10),'neck',n=16,cap=True)
    for j in range(2):
        a=np.linspace(0,tau,54)
        line=r.chest+vec(.366*np.sin(a),.221-.056*j-.136*np.cos(a),.177+.259*np.cos(a))
        r.tube('selvedge' if j else 'rope',line,.031 if j else .044,'mantle',n=8)
    r.ball('brass',r.chest+v(.17,.065,.437),[.054,.079,.046],'mantle')

def boots(r):
    for s in (-1,1):
        c=v(s*.338,0.,.047*s-.012)
        M=rot(y=9*s)
        r.lathe('leather',[(.0,.127,.21,.074),(.025,.159,.269,.113),(.082,.174,.299,.121),
            (.141,.165,.254,.086),(.205,.139,.185,.02),(.39,.126,.15,-.008),(.691,.136,.14,-.027)],
             'boot',20,loc=c,rotation=M)
        r.lathe('iron',[(.019,.156,.269,.114),(.044,.175,.295,.121),(.067,.171,.291,.12)],
             'boot',22,loc=c,rotation=M)
        for i in range(3):
            t=np.linspace(-1.17,1.17,15)
            q=c+vec(.156*np.sin(t),.117+.069*np.cos(t)-.016*i,.094+.066*i+.018*np.cos(t))@M.T
            r.tube('burn' if i!=2 else 'selvedge',q,.015,'boot',n=6)
