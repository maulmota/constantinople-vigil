"""The Quadriga. A common chased bronze barrel, four animated necks, an empty car.

The branch points head0 through head3 and chariot are severable at runtime.
All hooves use an analytical two-link placement solve, with a planted interval
matched to the speed of the simulation. Wheel rotation follows linear travel.
"""
from math import atan2, acos, hypot, degrees
from scipy.spatial.transform import Rotation
import quadriga_finish as metalwork
from studio import (Sculpture, np, curve, grid, rot, vec, unit, blend, smooth, easy, pulse, mix,
                    pi, tau, sin, cos, sqrt, exp, PchipInterpolator)

# From the front the two lower outer heads turn aside while the middle pair
# look forward. A player standing on the flank can deliberately take one off.
HEADS = [
    (-1.12,3.57,1.949,-31,26),
    ( 1.12,3.57,1.949, 31,26),
    (-.284,4.13,1.939,-5,33),
    ( .284,4.13,1.939, 5,33),
]
WHEEL = 1.238
AXLE_Z = -2.543
LEG_X = .536


def materials(r):
    r.textures['bronze'] = metalwork.metal()
    r.textures['gold'] = metalwork.metal(chased=True)
    r.material('cast','c1a479',.83,.66,'bronze')
    r.material('patina','3c736d',.63,.86,'bronze')
    r.material('chased','d7a65e',.84,.48,'gold')
    r.material('gilt','ffbd5e',.78,.46,'gold',('ff8c27',.08))
    r.material('hollow','241813',.63,.91)
    r.material('mane','a04618',.73,.58,'bronze',('ea490d',.30))
    r.material('melt','ffd79c',.43,.29,glow=('ff640c',3.3))
    r.material('coal','ffb043',.39,.35,'gold',('ff5307',1.25))


def loft(r,mat,profile,bone,n=28,density=2,warp=None,at=(0,0,0),spin=None,texture=(2,1)):
    """Closed horse cross sections along +Z, [z, breadth, roof, under, centreX?]."""
    keys=np.array(profile)
    fn=PchipInterpolator(keys[:,0],keys[:,1:])
    z = np.concatenate([np.linspace(x,y,density+1)[:-1] for x,y in zip(keys[:-1,0],keys[1:,0])]+[keys[-1:,0]])
    values=fn(z).T
    w,top,base=values[:3,None,:].transpose(0,2,1)
    shift=values[3,:,None] if values.shape[0]>3 else 0
    a=np.linspace(0,tau,n+1)[None,:]
    x=shift+w*np.sin(a)
    y=(top+base)*.5+(top-base)*.5*np.cos(a)
    pos=vec(x,y,z[:,None])
    shade=.83+.145*np.cos(a)
    if warp is not None:pos,shade=warp(pos,a)
    if callable(bone):bone=bone(pos)
    if spin is not None:pos=pos@spin.T
    pos+=at
    uv=np.stack(np.broadcast_arrays(texture[0]*a/tau,-texture[1]*z[:,None]),-1)
    r.net(mat,pos,bone,shade,uv,reverse=True)
    return fn


def barrel(r):
    r.bone('body','root',[0,2.065,-.09])
    r.bone('chest','body',[0,2.16,.84])
    r.socket('chest','chest',[0,.08,.514])
    r.socket('head','chest',[0,1.69,1.184])
    def muscle(p,a):
        x,y,z=p[...,0],p[...,1],p[...,2]
        flank=np.exp(-((z+.84)/.4)**2-((y-2.19)/.47)**2)
        shoulder=np.exp(-((z-.97)/.44)**2-((y-2.19)/.58)**2)
        pec=np.exp(-((z-1.47)/.42)**2-((y-1.98)/.58)**2)
        lower=np.exp(-((y-1.92)/.42)**2)
        ridge=np.exp(-((abs(x)-.078)/.11)**2)*np.maximum(np.cos(a),0)
        x=x*(1+.06*flank+.055*shoulder-.061*lower+.017*np.cos(z*9+y*3)*lower)
        z=z+(.129*np.exp(-((abs(x)-.41)/.22)**2)-.064*np.exp(-(x/.16)**2))*pec
        y=y+.051*ridge
        shade=.84+.15*np.cos(a)-.04*lower+.05*shoulder+.038*flank
        surface=vec(x,y,z)
        return surface,metalwork.barrel(surface,shade)
    loft(r,'cast',[
        [-1.89,.022,2.01,1.93],[-1.796,.44,2.44,1.77],[-1.572,.701,2.749,1.571],
        [-1.235,.805,2.901,1.483],[-.972,.763,2.927,1.486],[-.713,.679,2.87,1.478],
        [-.47,.631,2.836,1.418],[-.185,.74,2.868,1.335],[.168,.827,2.922,1.322],
        [.438,.855,2.993,1.391],[.768,.872,3.025,1.462],[1.094,.882,2.947,1.473],
        [1.328,.754,2.753,1.573],[1.525,.572,2.518,1.764],[1.619,.423,2.275,1.917],
        [1.656,.07,2.106,2.035]],'body',n=40,density=3,warp=muscle,texture=(3.6,.91))
    # Broad breast muscles and haunches overlap the articulated leg caps.
    for s in [-1,1]:
        r.oval('cast',[s*.448,2.119,1.16],[.441,.56,.497],'chest',n=21,h=13,shade=metalwork.finish(.9,.36),rotation=rot(-7,17*s,7*s))
        r.oval('cast',[s*.514,2.103,-1.165],[.38,.684,.598],'body',n=19,h=12,shade=metalwork.finish(.9,.29),rotation=rot(21,4*s,8*s))
        p=curve([[s*.49,1.67,1.353],[s*.61,1.819,1.548],[s*.604,2.058,1.61],
                 [s*.722,2.234,1.54],[s*.755,2.342,1.429],[s*.769,2.504,1.285]],18)
        r.sweep('melt',p,np.linspace(.006,.013,len(p)),'chest',n=5)
        # A gold harness follows the chest to the shafts.
        q=curve([[s*.139,2.193,1.671],[s*.373,2.143,1.745],[s*.563,2.111,1.738],
                 [s*.809,2.103,1.563],[s*.972,2.146,1.17],[s*.95,2.204,.747],[s*.824,2.304,.266]],23)
        r.sweep('patina',q,.058,'chest',n=9,r2=.022,axis=(0,1,0))
        for d in (-.039,.039):
            r.sweep('chased',q+[0,d,0],.009,'chest',n=5)
        r.oval('chased',q[16],[.052,.125,.128],'chest',n=13,h=7)
        r.oval('gilt',q[16]+[s*.042,0,0],[.037,.076,.076],'chest',n=10,h=7)
    r.oval('patina',[0,2.195,1.631],[.189,.237,.079],'chest',n=18,h=9)
    r.oval('gilt',[0,2.197,1.686],[.129,.171,.068],'chest',n=16,h=9)
    r.oval('melt',[0,2.224,1.739],[.037,.09,.017],'chest',n=12,h=6)


def tail(r):
    """A fluted bronze switch, bound high to clear the floor of the car."""
    path=curve([[0,2.526,-1.526],[0,2.591,-1.739],[.005,2.548,-1.949],
                [.016,2.416,-2.036],[.028,2.27,-2.058],[.037,2.103,-2.11],
                [.039,1.921,-2.203],[.017,1.71,-2.221],[-.028,1.531,-2.174]],31)
    joint=r.bone('switch','body',path[10])
    t=np.linspace(0.,1.,len(path))
    tan=unit(np.gradient(path,axis=0))
    side=unit(np.cross(tan,np.array([1.,0.,0.])))
    across=unit(np.cross(side,tan))
    width=PchipInterpolator([0,.13,.32,.45,.73,.9,1],[.136,.143,.097,.099,.128,.074,.005])(t)
    weights=blend('body',joint,smooth((t[:,None]-.26)/.24))
    r.sweep('cast',path,width,weights,n=13,axis=(1,0,0))
    for strand in range(14):
        a=strand*tau/14+.53*np.sin(t*4-.3)+.12*np.sin(t*9+strand)
        offset=across*np.cos(a[:,None])+side*np.sin(a[:,None])
        # Distinct overlapping streamers fan from the same bronze collar.
        flick=smooth((t-.68)/.32)
        p=path+offset*(width*(.91+.12*np.cos(7*t+strand))+.049*flick)[:,None]
        p[:,1]+=flick*(.042*sin(strand*5))
        p[:,2]-=flick*.036*(strand%3)
        size=.25*width+.0034
        r.sweep('mane' if strand%3 else 'patina',p,size,weights,n=5,r2=size*.78,axis=(1,0,0))
        if strand%3==1:
            r.sweep('coal',p+offset*size[:,None],.0065-.005*t,weights,n=4,axis=(1,0,0))
    for i in (8,10):
        a=np.linspace(0,tau,19)
        hoop=path[i]+(np.cos(a[:,None])*across[i]+np.sin(a[:,None])*side[i])*(width[i]*1.24)
        r.sweep('chased',hoop,.018,'body',n=6)


def bridle(r,i,bone,skin):
    """Gilt phalerae mark the low attackable section of each bridle."""
    s=1 if i&1 else -1
    outer=i<2
    pivot=rot(0,s*(28 if outer else 7),0)
    centre=np.array([s*(.735 if outer else .233),2.49 if outer else 2.555,1.506 if outer else 1.61])
    def at(x,y,z):return centre+pivot@np.array([x,y,z])
    # The browband follows the animated neck. The central fastening sits in
    # the same jaw of the skeleton, so severing the neck takes its icon away.
    chain=skin[3].copy()
    chain=chain.mean(0)+(chain-chain.mean(0))*1.014
    r.sweep('patina',chain,.053,bone,n=6,r2=.021,axis=(0,1,0))
    for d in (-.037,.037):r.sweep('chased',chain+[0,d,0],.009,bone,n=5)
    r.oval('chased',centre,[.165,.17,.073],bone,n=19,h=8,rotation=pivot)
    r.oval('hollow',at(0,0,.064),[.123,.133,.029],bone,n=18,h=7,rotation=pivot)
    r.ring('gilt',at(0,0,.066),.129,.138,.014,bone,n=22,sides=6,rotation=pivot@rot(90,0,0))
    # Enameled furnace, echo, hoof and fang. Visibility survives texture LOD.
    motifs=[
      [[(-4,8),(-2,4),(-6,-1),(-6,-4),(-3,-7),(1,-8),(6,-5),(6,-1),(4,3),(3,0),(-4,8)]],
      [[(-6,-2),(-4,-4),(-4,4),(-6,2)],[(0,5),(2,2),(2,-2),(0,-5)],[(4,7),(7,3),(7,-3),(4,-7)]],
      [[(-6,6),(-7,-1),(-6,-5),(-4,-7),(0,-8),(4,-7),(6,-5),(7,-1),(6,6)]],
      [[(-7,5),(-5,-6),(-2,3),(2,3),(5,-6),(7,5),(-7,5)]]]
    for stroke in motifs[i]:
        r.sweep('melt',[at(.0095*x,.0095*y,.096) for x,y in stroke],.012,bone,n=6,cap=True)
    for n in range(8):
        a=tau*n/8
        r.oval('gilt',at(.147*sin(a),.153*cos(a),.039),.013,bone,n=6,h=4)


def neck(r,i):
    x,y,z,fan,pitch=HEADS[i]
    s=-1 if x<0 else 1
    inner=i>1
    origin=np.array([s*(.148 if inner else .453),2.297,.964])
    crown=np.array([x,y,z])
    pivot=rot(0,fan,0)@rot(pitch,0,0)
    bone=r.bone('head'+str(i),'chest',origin)
    poll=r.bone('poll'+str(i),bone,crown)
    jaw=r.bone('jaw'+str(i),poll,crown+pivot@np.array([0,-.081,.191]))
    origin_front=crown+pivot@np.array([0,-.048,.189])
    mid=np.array([s*(.259 if inner else .861),y-.431,1.064 if inner else 1.11])
    path=curve([origin,[origin[0]+s*(.053 if inner else .142),2.693,.978],mid,
                 [x*.967,y-.093,1.466],crown,origin_front],27)
    width=np.interp(np.linspace(0,1,len(path)),[0,.2,.52,.81,1],[.377,.334,.243,.22,.155])
    deep=np.interp(np.linspace(0,1,len(path)),[0,.26,.56,.85,1],[.579,.57,.436,.258,.186])
    t=unit(np.gradient(path,axis=0))
    east=unit(np.cross(t,np.array([0,0,1.])))
    across=np.array([cos(fan*pi/180),0,-sin(fan*pi/180)])
    east=unit(across[None,:]-t*(t@across)[:,None])
    front=np.cross(east,t)
    a=np.linspace(0,tau,29)[None,:]
    v=np.linspace(0,1,len(path))[:,None]
    relief=1+.028*np.cos(3*a+2*v)+.078*np.exp(-((v-.398)/.158)**2)*np.cos(2*a)
    pos=path[:,None]+east[:,None]*(width[:,None]*relief*np.sin(a))[...,None]+front[:,None]*(deep[:,None]*np.cos(a))[...,None]
    shade=.81+.164*np.sin(v*pi)+.035*np.cos(a*4+v*2)
    r.net('cast',pos,bone,metalwork.neck(a,v,shade),np.stack(np.broadcast_arrays(1.5*a/tau,1-v*1.8),-1))
    bridle(r,i,bone,pos)
    # Two articulated ridges per neck and leaf-shaped, not billboard, flames.
    outer=path-front*deep[:,None]
    for f in (-1,1):
        ridge=outer+east*(width*f*.14)[:,None]
        r.sweep('mane',ridge[3:-3],np.linspace(.041,.02,len(ridge)-6),bone,n=6)
    for j in range(5,24):
        u=(j-5)/18
        at=outer[j]+east[j]*(.015*sin(j*4.93+i))
        d=-front[j]
        height=(.105+.05*sin(pi*u))*(.88+.16*sin(j*4))
        flow=height*(1.35*d-.43*t[j])
        q=np.stack([at-.033*d,at+flow*.46,at+flow*.819-t[j]*.029,at+flow-t[j]*.051])
        r.sweep('mane' if j%4 else 'coal',q,[.05,.044,.021,.001],bone,n=6,r2=[.082,.059,.036,.004],axis=east[j],cap=True)
        for side in (-1,1):
            angle=.044*side*east[j]
            p=np.array([at+angle-.032*d,at+angle+.57*flow-.012*t[j],
                        at+1.05*angle+.84*flow-.029*t[j],at+.56*angle+1.1*flow-.087*t[j]])
            r.sweep('mane' if j%3 else 'coal',p,[.026,.016,.009,.001],bone,n=4,r2=[.044,.033,.013,.001],axis=east[j])
        if j%2:
            r.sweep('coal',q[[0,1,3]]+east[j]*.023,[.011,.017,.0015],bone,n=4)
    # Fissures are raised along actual surface samples, then split in pairs.
    indices=np.arange(1,23)
    for k in (4,23):
        phase=k+np.cumsum(r.rng.uniform(-.42,.42,len(indices)))
        j=(np.floor(phase).astype(int))%28
        p=mix(pos[indices,j],pos[indices,j+1],(phase%1)[:,None])
        p+=unit(p-path[indices])*.004
        r.sweep('melt',p,np.linspace(.0085,.002,len(p)),bone,n=5)
        m=12; offset=1 if k==4 else -1
        branch=[p[m],pos[m+2,(j[m]+offset)%28],pos[m+3,(j[m]+offset*2)%28],pos[m+4,(j[m]+offset*2)%28]]
        r.sweep('coal',branch,[.006,.005,.004,.002],bone,n=4)
    muzzle(r,i,poll,jaw,crown,pivot)


def muzzle(r,i,bone,jaw,loc,matrix):
    def pt(x,y,z):return loc+matrix@np.array([x,y,z])
    def shape(p,a):
        x,y,z=p[...,0],p[...,1],p[...,2]
        # Convex bridge, wide orbital plane and a broad oval masseter.
        cheek=np.exp(-((z-.042)/.213)**2-((y+.173)/.157)**2)
        bridge=np.exp(-(x/.092)**2)*smooth((y+.031)/.13)
        eye=np.exp(-((z-.243)/.086)**2-((y-.075)/.082)**2)
        hollow=np.exp(-((z-.367)/.159)**2-((y+.084)/.095)**2)
        ridge=np.exp(-((y+.035-.114*(z-.29))/.041)**2-((z-.407)/.264)**2)
        arch=np.exp(-((z-.242-.54*(y+.178))/.062)**2-((y+.2)/.121)**2)
        flare=np.exp(-((z-.907)/.106)**2-((y-.039)/.083)**2)
        x*=1+.147*cheek-.098*eye-.086*hollow+.109*ridge+.073*arch+.075*flare
        y+=(.017+.023*np.exp(-((z-.35)/.25)**2))*bridge-.028*eye
        surface=vec(x,y,z)
        shade=.835+.127*np.cos(a)-.143*eye-.095*hollow+.077*ridge
        return surface,metalwork.face(surface,shade)
    def jowl(p):
        # Continuous cheek skin nearly up to the corner of the mouth. Only
        # the last handspan of the muzzle separates into two bronze lips.
        y,z=p[...,1],p[...,2]
        return blend(bone,jaw,smooth((z-.175)/.34)*smooth((-.043-y)/.197)*
                     (1-smooth((z-.596)/.173)))
    skull=loft(r,'cast',[
        [-.295,.025,.05,.012],[-.259,.147,.163,-.155],[-.18,.212,.204,-.318],
        [-.085,.237,.237,-.397],[.036,.247,.255,-.419],[.152,.231,.24,-.385],
        [.244,.234,.214,-.345],[.312,.197,.188,-.303],[.438,.167,.157,-.253],
        [.58,.144,.136,-.237],[.647,.138,.121,-.204],[.702,.139,.108,-.175],
        [.766,.147,.106,-.154],[.868,.169,.117,-.154],[.938,.169,.115,-.173],
        [.986,.15,.089,-.181],[1.021,.11,.06,-.158],[1.035,.054,.011,-.115],
        [1.039,.0002,-.045,-.046]],
        jowl,n=28,density=2,warp=shape,at=loc,spin=matrix,texture=(1.25,1.48))
    def lower(p,a):
        # Recessed inner lip. Shade the actual moving jaw so that the dark
        # patina follows the rounded rim throughout the bite.
        x,y,z=p[...,0],p[...,1],p[...,2]
        lip=smooth((np.cos(a)-.53)/.42)*smooth((z-.63)/.1)*(1-smooth((z-.934)/.053))
        return vec(x,y-.012*lip,z),.865-.73*lip
    loft(r,'cast',[
        [.113,.089,-.125,-.299],[.221,.151,-.107,-.344],[.329,.151,-.092,-.303],
        [.465,.135,-.091,-.293],[.626,.115,-.089,-.264],[.715,.11,-.103,-.251],
        [.799,.111,-.122,-.279],[.871,.114,-.134,-.298],[.939,.097,-.148,-.282],
        [.977,.065,-.17,-.249],[.993,.0001,-.21,-.211]],
        jaw,n=16,density=2,warp=lower,at=loc,spin=matrix)
    def skin(a,z):
        breadth,roof,under=np.moveaxis(skull(z),-1,0)
        q,_=shape(vec(np.sin(a)*breadth,(roof+under)*.5+(roof-under)*.5*np.cos(a),z),a)
        return q
    for s in [-1,1]:
        # Open ridged ears with a separate carved, soot-darkened interior.
        earroot=pt(.126*s,.16,-.043)
        orient=matrix@rot(-21,3*s,-21*s)
        r.lathe('cast',[(0,.045,.058),(.078,.071,.052),(.155,.076,.046),(.219,.06,.038),
            (.296,.034,.022),(.347,.012,.011),(.355,.003,.004)],bone,12,loc=earroot,rotation=orient)
        r.oval('hollow',earroot+orient@np.array([0,.171,.025]),[.05,.121,.023],bone,n=12,h=7,rotation=orient)
        p=curve([[s*.127,.254,.034],[s*.149,.294,.119],[s*.136,.331,.144],[s*.08,.321,.218]],9)
        r.sweep('mane',p@matrix.T+loc,np.linspace(.031,.002,9),bone,n=6)
        eye=pt(s*.192,.073,.231)
        tilt=matrix@rot(3,s*11,4*s)
        r.oval('hollow',eye,[.041,.063,.087],bone,n=12,h=7,shade=.36,rotation=tilt)
        r.oval('chased',pt(s*.219,.078,.235),[.028,.046,.055],bone,n=12,h=7,rotation=tilt)
        r.oval('melt',pt(s*.232,.081,.244),[.018,.025,.036],bone,n=10,h=6,rotation=tilt)
        for f in [-1,1]:
            q=curve([[s*.163,.084,.131],[s*.205,.084+.048*f,.199],[s*.212,.073+.049*f,.256],
               [s*.196,.068+.036*f,.296],[s*.139,.069,.345]],10)
            r.sweep('cast' if f<0 else 'chased',q@matrix.T+loc,np.linspace(.024,.012,len(q)),bone,n=6,
                    shade=metalwork.finish(.8,.23,.46) if f<0 else 1.)
        # Model the nostril directly over the twisted surface of the muzzle.
        # A raised arch fades into the side of the nose below the dark recess.
        a=np.linspace(0,tau,23)[None,:]
        radial=np.array([0.,.55,.84,.925,1.,1.17,1.41])[:,None]
        phi=s*(.86+radial*(.315*np.sin(a)*(1+.23*np.cos(a))-.115*np.cos(a)))
        z=.922+.076*radial*np.cos(a)
        q=skin(phi,z)
        rise=np.array([.008,.007,.008,.021,.024,.012,-.016])[:,None]*(.83-.46*np.sin(a))
        rise[0]=.006
        q+=vec(np.sin(phi),np.cos(phi),.3)*rise[...,None]
        q=q@matrix.T+loc
        r.net('cast',q[2:],bone,reverse=s>0)
        r.net('hollow',q[:3],bone,.49,reverse=s>0)
    z=np.linspace(.067,.748,27)
    p=skin(.058*np.sin(z*31),z)
    r.sweep('chased',p@matrix.T+loc,np.linspace(.012,.001,27),bone,n=5)


def leg(r,front,s):
    stem=('fore' if front else 'hind')+('L' if s>0 else 'R')
    x=s*LEG_X
    if front:
        A=[x,2.121,1.059]; B=[x,1.024,1.223]; C=[x,.38,1.155]
        profile=[
            [.148,.088,.105,1.307],[.225,.109,.118,1.283],[.301,.107,.122,1.202],[.376,.136,.155,1.149],
            [.442,.126,.153,1.151],[.525,.096,.115,1.158],[.722,.086,.119,1.174],[.913,.122,.137,1.209],
            [1.016,.155,.176,1.229],[1.127,.132,.149,1.21],[1.24,.167,.194,1.177],[1.426,.227,.244,1.101],
            [1.633,.245,.298,1.061],[1.774,.29,.352,1.051],[2.04,.326,.411,1.095],[2.247,.287,.389,1.095],
            [2.426,.227,.293,1.051],[2.596,.093,.151,1.049]]
    else:
        A=[x,2.137,-1.223]; B=[x,1.006,-1.421]; C=[x,.373,-1.208]
        profile=[
            [.145,.085,.11,-1.086],[.229,.123,.122,-1.124],[.3,.11,.12,-1.167],[.38,.142,.16,-1.214],
            [.475,.113,.145,-1.249],[.561,.095,.139,-1.278],[.735,.096,.128,-1.282],[.903,.132,.183,-1.376],
            [1.003,.137,.241,-1.449],[1.083,.131,.227,-1.405],[1.23,.161,.264,-1.264],[1.367,.223,.303,-1.053],
            [1.54,.295,.378,-.985],[1.763,.35,.469,-1.101],[2.063,.354,.496,-1.202],
            [2.336,.341,.439,-1.298],[2.557,.263,.322,-1.283],[2.714,.12,.223,-1.149]]
    upper=r.bone(stem,'root',A)
    cannon=r.bone(stem+'_cannon',upper,B)
    foot=r.bone(stem+'_hoof',cannon,C)
    p=curve(profile,34)
    y,rx,rz,depth=(v[:,None] for v in p.T)
    theta=np.linspace(0,tau,17)[None,:]
    tendon=.035*np.sin(4*theta+2*y)+.031*np.sin(2*theta+4*y)
    pos=vec(x+rx*np.sin(theta)*(1+tendon),y,depth+rz*np.cos(theta)*(1+.03*np.cos(3*theta+4*y)))
    cap=smooth((y-1.79)/.58)
    thigh=smooth((y-.89)/.26)
    ankle=1-smooth((y-.286)/.196)
    weights={'body':cap,upper:thigh-cap,cannon:1-thigh-ankle,foot:ankle}
    shade=metalwork.limb(theta,y,.84+.087*np.sin(3*theta+y)+.08*np.cos(theta))
    r.net('cast',pos,weights,shade,np.stack(np.broadcast_arrays(theta/tau,-y),-1))
    # Modelled fetlock, coronary band and bevelled bronze hoof.
    toe=C[2]+.133
    r.lathe('cast',[(.012,.18,.221,.025),(.023,.201,.244,.026),(.057,.196,.24,.022),
          (.143,.17,.21,0),(.193,.154,.183,-.025),(.226,.132,.142,-.046),(.242,.086,.091,-.066)],foot,n=21,loc=(x,0,toe))
    r.lathe('patina',[(.009,.002,.002,.026),(.009,.183,.222,.026),(.019,.20,.244,.026),
             (.041,.2,.244,.026),(.048,.194,.238,.022)],foot,n=21,loc=(x,0,toe))
    r.ring('chased',[x,.178,toe-.018],.164,.195,.012,foot,n=18,sides=6)
    r.ring('chased',[x,B[1],B[2]+(.006 if front else -.024)],.154 if front else .139,.18 if front else .237,.013,cannon,n=17,sides=5)
    r.oval('chased',[x+s*.143,B[1],B[2]],[.03,.056,.055],cannon,n=9,h=6)
    # Fine projecting tendon behind the cannon.
    profile=np.array(profile)
    yv=np.linspace(.443,.98,9)
    zz=np.interp(yv,profile[:,0],profile[:,3]-profile[:,2])
    r.sweep('cast',vec(x+s*.029,yv,zz),np.linspace(.026,.02,len(zz)),cannon,n=6)
    return (stem,front,s,np.array(A),np.array(B),np.array(C))


def wheel(r,s):
    L='L' if s>0 else 'R'
    center=np.asarray([1.361*s,WHEEL,AXLE_Z])
    hub=r.bone('wheel'+L,'chariot',center)
    turn=rot(0,0,-90*s)
    # Revolved rim with separate bearing, gilt flanges and a dark tread.
    profile=[[-.111,WHEEL-.176],[-.112,WHEEL-.029],[-.094,WHEEL-.011],[-.069,WHEEL-.005],
             [.069,WHEEL-.005],[.109,WHEEL-.044],[.109,WHEEL-.169],[.082,WHEEL-.18],
             [-.086,WHEEL-.18],[-.111,WHEEL-.176]]
    r.lathe('patina',profile,hub,n=60,loc=center,rotation=turn,uvscale=(4,3))
    for d,rad,size,m in [(-.11,1.117,.018,'cast'),(.109,1.192,.022,'chased'),(.11,1.094,.018,'chased'),
                          (.111,1.146,.008,'coal'),(.045,WHEEL-.012,.009,'cast')]:
        r.ring(m,center+[d*s,0,0],rad,rad,size,hub,n=52,sides=6,rotation=turn)
    r.lathe('cast',[[-.245,.151],[-.175,.251],[.099,.265],[.173,.243],[.179,.211],[.225,.175],
            [.237,.176],[.249,.132],[.273,.112],[.334,.118],[.339,.091],[.475,.082],[.719,.004]],
            hub,n=22,rotation=turn,loc=center)
    for d,rr,size in [(.136,.267,.012),(.174,.211,.024),(.227,.163,.01),(.313,.127,.016)]:
        r.ring('gilt',center+[d*s,0,0],rr,rr,size,hub,n=24,sides=6,rotation=turn)
    # A faceted blade projects beyond the bench. Recessed side ribs catch the light.
    for off in [.0,pi*.5]:
        axis=np.array([0,cos(off),sin(off)])
        blade=np.array([center+axis*.113+[s*.378,0,0],center-axis*.113+[s*.378,0,0],
                        center+[s*.748,0,0],center+np.cross(axis,[s,0,0])*.055+[s*.39,0,0],
                        center-np.cross(axis,[s,0,0])*.055+[s*.39,0,0]])
        ff=np.array([[0,2,3],[1,3,2],[1,2,4],[0,4,2]])
        r.mesh('chased',blade[ff].reshape(-1,3),np.arange(12).reshape(-1,3),hub,.91)
    for i in range(12):
        a=i*tau/12
        v=np.array([0,cos(a),sin(a)])
        q=np.array([center+v*d for d in [.237,.308,.369,.679,.912,.991,1.076]])
        r.sweep('chased',q,[.059,.075,.055,.041,.048,.069,.068],hub,n=8,r2=[.071,.073,.054,.049,.057,.088,.092],axis=(1,0,0))
        r.sweep('patina',q[1:5]+[.041*s,0,0],.015,hub,n=5)
        r.oval('chased',center+v*1.145+[s*.119,0,0],.032,hub,7,5)
    for i in range(10):
        a=i*tau/10
        r.oval('chased',center+[s*.188,.182*cos(a),.182*sin(a)],.021,hub,7,4)


def chariot(r):
    cart=r.bone('chariot','root',[0,WHEEL,AXLE_Z])
    r.sweep('patina',[[-1.458,WHEEL,AXLE_Z],[1.458,WHEEL,AXLE_Z]],.165,cart,n=16)
    # A flared, open, U-shaped car on a proper floor. Both inner and outer
    # walls are visible when the player's camera is pulled back.
    def wall(a,v,pad=0):
        rx=.908+.159*v+.057*v*v+pad
        rz=1.105+.218*v+pad
        z=AXLE_Z-.352+np.cos(a)*rz
        y=1.376+v*(1.412-.19*np.cos(a)-.095*np.sin(2*a)**2)
        x=np.sin(a)*rx
        return vec(x,y,z)
    a=np.linspace(.472,tau-.472,61)[None,:]
    v=np.linspace(0,1,9)[:,None]
    for pad,mat in [(0,'patina'),(-.087,'cast')]:
        q=wall(a,v,pad)
        r.net(mat,q,cart,.83+.105*np.cos(a*14),np.stack(np.broadcast_arrays(4*a/tau,1-v),-1),reverse=pad<0,wrap=False)
    for y in (0,1):
        p=np.stack((wall(a[0],y),wall(a[0],y,-.087)))
        r.net('chased',p,cart,reverse=y==0,wrap=False)
    for k in (.472,tau-.472):
        q=np.stack((wall(k,v[:,0]),wall(k,v[:,0],-.087)),axis=1)
        r.net('chased',q,cart,reverse=k<pi,wrap=False)
    r.lathe('patina',[(1.27,.02,.022),(1.274,.864,1.103),(1.342,.95,1.14),
           (1.402,.951,1.143),(1.439,.78,1.029),(1.439,.03,.038)],cart,34,loc=[0,0,AXLE_Z-.327])
    for level,size in [(1,.038),(.958,.024),(.52,.035),(.492,.021),(.119,.046),(.035,.019)]:
        r.sweep('chased',wall(a[0],level,.015),size,cart,n=7)
    r.sweep('gilt',wall(a[0],.985,-.079),.014,cart,n=5)
    # Inset blind arcade with carved capitals and a flame-shaped finial in each bay.
    angles=np.linspace(.504,tau-.504,19)
    for i,theta in enumerate(angles):
        column=wall(theta,np.array([.534,.574,.604,.77,.802,.827]),.023)
        r.sweep('chased',column,[.037,.041,.024,.026,.037,.044],cart,n=7,cap=True)
        if i+1==len(angles):break
        nextangle=angles[i+1]
        t=np.linspace(0,pi,11)
        arc=wall(mix(theta,nextangle,(1-np.cos(t))*.5),.817+.097*np.sin(t),.02)
        r.sweep('chased',arc,.018,cart,n=6)
        stem=wall((theta+nextangle)*.5,np.array([.557,.608,.697,.758]),.026)
        r.sweep('cast',stem,[.012,.043,.029,.005],cart,n=6)
        q=wall((theta+nextangle)*.5,.774,.024)
        r.oval('gilt',q,.024,cart,n=7,h=4)
    # Each shaft meets a shoulder clasp. Both belong to the car's branch
    # so neither can leave a detached strip across the last horse's flank.
    for s in (-1,1):
        wheel(r,s)
        path=curve([[s*1.105,1.394,AXLE_Z],[s*1.13,1.627,-1.84],[s*1.096,1.855,-.84],
                    [s*1.04,2.071,.34],[s*.952,2.21,.799]],15)
        binds=cart
        r.sweep('patina',path,.067,binds,n=9,cap=True)
        r.sweep('chased',path+[0,.046,0],.021,binds,n=5)


def ankle_pose(stem,front,s,A,B,C,t,a,phase,gait_speed,period,duty,bob,travel,hoof,adjustment=0.):
    # The position is solved in a sagittal plane. Angles are local +X rotations:
    # extending down and forward is a negative rotation.
    def bearing(v):return atan2(v[2],-v[1])
    l1=hypot(*(B-A)[1:]);l2=hypot(*(C-B)[1:])
    end=C.copy()
    end[1]+=hoof[0];end[2]+=hoof[1]
    toe=hoof[2]
    if gait_speed>0 and travel>0:
        cycle=(phase + t/period)%1
        half=gait_speed*period*duty*.5
        if cycle<duty:
            end[2]+=travel*(half-cycle*gait_speed*period)
        else:
            u=(cycle-duty)/(1-duty)
            lift=sin(pi*u)**2
            end[1]+=travel*lift*(.38 if gait_speed<6 else .676)
            end[2]+=travel*(half*(2*easy(u)-1)-.112*sin(2*pi*u))
            toe+=travel*lift*(32 if front else 22)
    end[1]+=adjustment
    root=A.copy();root[1]+=bob
    gap=end-root
    # Reach correction drives the shoulder down a few centimetres, instead of
    # sliding a planted hoof over the marble at full extension.
    maxlen=l1+l2-.0001
    root[1]=min(root[1],end[1]+sqrt(max(.0001,maxlen**2-gap[2]**2)))
    gap=end-root
    reach=max(.0001,hypot(*gap[1:]))
    first=bearing(gap)
    project=acos(np.clip((reach*reach+l1*l1-l2*l2)/(2*reach*l1),-1.,1.))
    other=acos(np.clip((reach*reach+l2*l2-l1*l1)/(2*reach*l2),-1.,1.))
    d=1 if front else -1
    hip=degrees(bearing(B-A)-(first+d*project))
    knee=degrees(bearing(C-B)-(first-d*other))-hip
    return {stem:(hip,0,0,0,root[1]-A[1],0),stem+'_cannon':(knee,0,0),stem+'_hoof':(toe-hip-knee,0,0)}


def animate(r,legs):
    def pose(t,u,mode,wind=0.,active=0.):
        running=mode=='chariot_charge'
        walk=mode=='walk'
        cycle=tau*u
        breath=sin(cycle)
        idle=.026*breath
        rising=(1-easy(u*1.39)) if mode=='spawn' else 0
        dead=easy(u*1.32) if mode in ('death','executed') else 0
        hit=sin(u*pi)**1.58 if mode.startswith('hit') else 0.
        stun=(.89+.088*sin(cycle)) if mode=='staggered' else 0
        charge=easy((t-wind+.12)/.12)*(1-easy((t-wind-active)/.19)) if running else 0
        prep=easy(t/max(.01,wind-.18))*(1-easy((t-wind+.15)/.23)) if wind else 0
        bite=pulse(t,wind+.07,.24,.44) if mode=='bite' else 0
        scream=pulse(t,wind+.08,.3,.49) if mode=='scream' else 0
        flame=pulse(t,wind+.21,.47,.88) if mode=='furnace' else 0
        kick=pulse(t,wind+.092,.24,.31) if mode=='kick' else 0
        period=WHEEL*tau/(3*3.05) if walk else active/3 if running else 1
        speed=3.05 if walk else 15.3/.98 if running else 0
        now=t if walk else max(0.,min(t-wind,active))
        travel=1 if walk else charge
        distance=now*speed
        beat=now*tau/period
        bob=idle+.048*cos(beat*2)*travel-.12*prep-.114*hit-.52*stun-.54*rising-1.08*dead
        f={'body':(3.6*prep+8*stun-8*kick+2*travel*sin(beat),.84*breath,1.5*breath+5*hit+32*dead,
                   0,bob,-.082*prep),
           'chest':(2*breath+5*hit+7*stun-8*scream,2.8*breath,3*hit),
           'chariot':(-2.4*prep+3*stun-17*dead,0,-21*dead,0,-.216*dead,0),
           'switch':(8+5*breath+26*travel+28*stun+24*kick,4*breath,
                     8*sin(cycle*2-.3)+5*travel*sin(beat-.4)+6*hit),
           'wheelL':(degrees(distance/WHEEL),0,0),'wheelR':(degrees(distance/WHEEL),0,0)}
        for i in range(4):
            s=-1 if i%2==0 else 1
            outer=i<2
            q=sin(cycle+.83*i)
            lead=sin(beat*2+.031*i)*travel
            down=4*q+2.2*lead+8*prep+17*charge+13*flame+11*bite-10*scream+22*stun+34*dead
            sweep=s*(4.12*breath+8.7*prep+7*stun+17*dead)
            if outer:sweep+=s*(8*flame-12*bite)
            f['head'+str(i)]=(down,sweep,-s*(2.27*q+4*hit+6*stun+16*dead))
            f['poll'+str(i)]=(-3.05*q+2*lead-12*prep+17*bite+5*flame-12*scream-14*charge+5*hit,
                              5.32*q+s*8*scream,s*5*hit)
            # The horse presenting the matching seal leads the attack. Rotate
            # about that horse's cheek axis instead of the shared body axis.
            angle=(.26+abs(.62*q)+bite*(8.4 if i==3 else 5.4)
                   +flame*(7.8 if i==0 else 4.8)+scream*(8.6 if i==1 else 5.7))
            fan=HEADS[i][3]
            hinge=rot(0,fan,0)@rot(angle)@rot(0,-fan,0)
            f['jaw'+str(i)]=Rotation.from_matrix(hinge).as_euler('xyz',degrees=True)
        for limb in legs:
            stem,front,s,A,B,C=limb
            phase=(0 if s<0 else .5) + (0 if front else .5)
            if running:phase=(0 if front else .49)+(.17 if s>0 else 0)
            if front:
                paw=prep*(1 if s<0 else .25)
                # Plant the raised toe before releasing the first stride.
                if running:paw*=1-easy((t-wind+.21)/.166)
                foot=(.32*paw+.4*scream,.32*paw+.25*scream-.134*stun,22*paw+17*scream)
            else:foot=(kick*1.176,-1.168*kick-.122*stun,-39*kick)
            f.update(ankle_pose(*limb,now,beat,phase,speed,period,.44 if walk else .238,bob,travel,foot,-.084*dead))
        return f

    for name,duration,loop in [('idle',3.84,True),('walk',WHEEL*tau/3.05,True),('spawn',1.68,False),
                         ('staggered',2.41,True),('death',1.56,False),('executed',1.24,False),
                         ('hit_light',.31,False),('hit_heavy',.53,False)]:
        r.clip(name,duration,lambda t,u:pose(t,u,name),loop,speed=3.05 if name=='walk' else None)
    for name,wind,active,recovery in [('chariot_charge',1.36,.98,1.26),('bite',.72,.18,.76),
                                     ('furnace',1.18,.62,.86),('scream',.97,.25,.8),('kick',.8,.2,.85)]:
        r.clip(name,wind+active+recovery,lambda t,u:pose(t,u,name,wind,active),
               contact=wind,active=active,fps=60 if name=='chariot_charge' else 30)


def build():
    r=Sculpture('quadriga',4.8)
    materials(r)
    barrel(r)
    legs=[leg(r,front,s) for front in (True,False) for s in (-1,1)]
    for i in range(4):neck(r,i)
    chariot(r)
    tail(r)
    animate(r,legs)
    r.save()

if __name__=='__main__':build()
