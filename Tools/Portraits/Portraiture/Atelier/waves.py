"""Niketas. Open, offset curls and a broken loop over the split brow."""
import numpy as np
from .weft import Loom,scalp,islands,unit,path,frame,fade,X,Y,Z,TAU

def position(cage,lon,v):
    p,n=cage.strand(np.asarray(lon),np.asarray(v))
    return p*10.,n

def clearance(p,radius):
    # Work inside the brass lion's bowl. Below the rolled rim the nape
    # remains free to break the silhouette, away from the two cheek guards.
    origin=np.array([0.,54.,52.6])
    d=p-origin
    r=radius[:,None]
    axes=np.array([104.5,107.,120.])-r
    direction=np.column_stack([d[:,0],np.maximum(d[:,1],0.),d[:,2]])
    distance=np.linalg.norm(direction/axes,axis=1,keepdims=True)
    compress=np.maximum(0.,1.-1./np.maximum(distance,.0001))
    compress*=fade((p[:,1:2]+14.)/37.)
    return p-direction*compress

def seeds(cage,rng):
    # The deliberate clusters match the painted forehead, left crest and
    # shorter hair at the ear. The remaining locations follow the skull.
    anchors=[(-.38,.13),(-.14,.18),(.19,.16),(.46,.24),(.75,.14),
             (-1.2,.31),(1.26,.21),(1.36,.61),(-1.6,.55),
             (-2.27,.21),(2.36,.20),(-2.48,.09),(2.63,.08),(-2.91,.074),(.87,.80)]
    a=np.asarray(anchors)
    fixed,_=position(cage,a[:,0],a[:,1])
    lon=rng.uniform(-np.pi,np.pi,5100)
    v=rng.uniform(.049,.991,len(lon))
    sample,n=position(cage,lon,v)
    scores=np.min(np.linalg.norm(sample[:,None]-fixed[None],axis=2),axis=1)
    selected=list(anchors)
    weight=.87+.13*rng.uniform(size=len(scores))+.09*np.cos(lon)
    while len(selected)<195:
        i=np.argmax(scores*weight)
        selected.append((lon[i],v[i]))
        scores=np.minimum(scores,np.linalg.norm(sample-sample[i],axis=1))
    return selected

def locks(base):
    cage=scalp(base,'niketas')
    coil=Loom(base,'niketas','Hair')
    shadow,removed=shadows(base)
    rng=np.random.default_rng(735404)
    accepted=thin=thinned=0
    for i,(lon,v) in enumerate(seeds(cage,rng)):
        p,n=position(cage,lon,v)
        u=np.array([np.cos(lon),0.,-np.sin(lon)])
        high=unit(np.cross(n,u))
        u=unit(np.cross(high,n))
        tilt=rng.uniform(-.9,.9)+.48*np.cos(3.*lon-v*7.)
        axis=u*np.cos(tilt)+high*np.sin(tilt)
        tangent=np.cross(n,axis)
        # The forehead curls form taller, open loops. More compact curls
        # low behind the ears turn into the short hair above the collar.
        near=np.exp(-np.square(abs(lon)/.96)-np.square((v-.19)/.32))
        side=np.exp(-np.square((abs(lon)-1.61)/.44)-np.square((v-.31)/.5))
        show=i<15 or (i+3)%9==0
        steps=17 if show else 13
        t=np.linspace(0.,1.,steps)
        phase=rng.uniform(-2.1,2.1)
        spin=rng.choice([-1.,1.])
        theta=t*rng.uniform(2.08,5.23)+phase+.22*np.sin(t*4.+v*13.)
        radius=rng.uniform(11.2,18.4)+1.6*near
        if i<15:radius*=1.09
        # Vary both pitch and return radius. A tucked end prevents
        # disconnected open rings in a silhouette.
        swirl=radius*(1.29-.57*t)
        rise=np.sin(np.pi*t)
        x=spin*(swirl*np.cos(theta)-.14*radius)-radius*(t-.5)*.55
        y=swirl*np.sin(theta)*(.73+.17*np.sin(lon*4.))+radius*(t-.5)*1.29
        visible=1.-.41*fade((.17-v)/.14)
        lift=(rng.uniform(15.3,23.6)+2.1*near+1.5*side+(5.8 if show else .0))*rise*visible
        h=lift+.19*radius*np.sin(theta*1.57)-4.47+.96*np.sin(t*7.+lon)
        line=p+np.stack([x,y,h],axis=1)@np.array([axis,tangent,n])
        # Keep the ears and their upper rims open, and vary the crest so
        # that its highest point sits to the side of the centre parting.
        line[:,0]*=1.-.09*fade((18.-line[:,1])/29.)*fade((abs(line[:,0])-71.)/14.)
        line[:,1]-=4.8*fade((line[:,1]-130.)/16.)*fade((26.-line[:,0])/18.)
        line[:,1]+=5.35*fade((-line[:,1]-70.)/13.)
        core=(.23+.77*rise**.70)*rng.uniform(5.84,9.80)*(1.-.38*t)
        line=clearance(line,core)
        color=np.array([.079,.041,.026])*rng.uniform(.58,1.27)
        value=color[None,:]*(.60+.44*rise+.14*np.cos(theta-1.6))[:,None]
        guide=unit(np.gradient(line,axis=0))
        raw=np.gradient(line,axis=0)
        limit=np.linalg.norm(raw,axis=1)/np.maximum(.01,np.linalg.norm(np.gradient(guide,axis=0),axis=1))
        core=np.minimum(core,.76*limit)
        _,a,b=frame(line,n)
        # Tilt the outward vector toward the surface at the highest point.
        if (a[steps//2]@n)<0:a,b=-a,-b
        wide=4 if show else 3
        across=np.linspace(-1.,1.,wide)[None,:,None]
        bow=.43*(.28-across**2)
        variation=int(i%3==0)
        st=np.stack(np.broadcast_arrays((variation+np.linspace(.018,.982,wide))/4.,
                                        (.014+.972*t[:,None])),axis=2)
        col=value[:,None,:]*(.85+.19*(1.-across**2))
        norm=unit(b[:,None]*across+a[:,None])
        ratio=0.
        for amount in (1.,.65,.37):
            arc=line[:,None]+(b[:,None]*across+a[:,None]*bow)*core[:,None,None]*amount
            if shadow.sheet(arc,norm,st,col):
                ratio=amount
                break
        if not ratio:continue
        accepted+=1
        thinned+=int(ratio<.9)
        for j in range(4 if show else 3):
            angle=rng.uniform(-1.04,1.14)+np.sin(t*6.1+phase)*.86
            offset=np.cos(angle[:,None])*a+np.sin(angle[:,None])*b
            height=(ratio*core*.51+rng.uniform(1.6,4.96)*rise)
            q=line+height[:,None]*offset
            q+=u*(.94*np.sin(theta*1.67)*rise)[:,None]
            width=(.18+.82*rise**.55)*rng.uniform(.15,.37)
            q=clearance(q,width)
            tint=value*rng.uniform(.96,2.55)
            if j>0 and not show:continue
            thin+=int(coil.fibre(q,n,width,tint[:,None]))
    # A few flyaways keep the forehead loop attached to the main part.
    guides=[
        ([(-25,60,153),(-9,71,162),(6,63,168),(11,52,169),(7,46,170),(5,40,172),
            (11,32,171),(9,28,170),(4,29,171),(1,33,170),(5,38,169),(12,43,166)],2.14),
        ([(8,70,161),(14,65,165),(13,59,166),(10,55,169),(8,49,170),(6,40,170),
            (8,35,169),(10,31,167),(9,29,166)],.57),
        ([(-54,40,132),(-52,51,140),(-43,52,150),(-38,45,153),(-39,39,155),(-45,37,152),
            (-48,40,149),(-44,44,149)],1.53),
        ([(47,44,139),(52,45,145),(58,39,140),(62,31,134),(59,26,132),
            (54,25,135),(52,29,137)],1.26)]
    for k,(guide,size) in enumerate(guides):
        line=path(guide,25)
        t=np.linspace(.0,1.,len(line))
        r=(.94-.89*fade((t-.06)/.88))*size
        tone=np.array([.069,.033,.023])
        coil.tube(line,Z,r,tone,sides=5)
        for j in range(6 if k<2 else 4):
            phase=rng.uniform(.0,TAU)
            fly=(.33+np.sin(np.pi*t)*rng.uniform(.93,2.7))
            offset=np.c_[np.sin(t*7.+phase),np.sin(t*11.+phase),1.3*np.cos(t*8.+phase)]
            q=line+offset*fly[:,None]
            thin+=int(coil.fibre(q,Z,rng.uniform(.14,.34)*(.14+.86*np.sin(t*np.pi)),tone*rng.uniform(.82,2.57)))
    over,small=parting(cage,coil,shadow)
    return coil.result(),shadow.result(),dict(curls=accepted+over,fine=thin+small,thinned=thinned,retired=removed)

def parting(cage,coil,shadow):
    """Shorter breaks across the hairline, just under the loose forelock."""
    rng=np.random.default_rng(27603)
    count=fine=0
    # Centre, flare and return angle of the left, upper and right sweeps.
    for i,(x,y,z,angle,span,direction) in enumerate([
            (-22,86,148,-.8,15,1),(-6,69,156,1.9,14,1),
            (17,88,151,.5,18,-1),(-37,61,145,-1.3,14,1),
            (-9,54,158,1.3,10,-1),(-18,59,155,1.7,12,-1),
            (24,57,154,-.7,13,-1),(39,52,146,1.45,11,1),
            (29,68,151,.8,13,-1),(54,50,134,2.4,12,1),
            (-54,58,132,2.08,11,-1),(58,38,127,-.8,10,1),
            (6,100,137,-1.39,13,1)]):
        t=np.linspace(0.,1.,16)
        turn=angle+direction*(t*4.64+.25*np.sin(t*4.))
        v=np.sin(t*np.pi)
        rad=span*(1.33-.74*t)
        n=unit(np.array([x,(y-55)*.43,(z-31)]))
        side=unit(np.cross(Y,n));up=unit(np.cross(n,side))
        delta=np.stack([rad*np.cos(turn),rad*np.sin(turn)*.79+6.*(.5-t),14.7*v-6.],axis=1)
        line=[x,y,z]+delta@np.array([side,up,n])
        width=(.38+.62*v)*rng.uniform(4.55,7.5)*(1.-.47*t)
        line=clearance(line,width)
        # Follow the projected spiral with bowed locks. Pulling the sides
        # under reduces visible strip edges at the roots.
        u=unit(np.gradient(line,axis=0))
        b=unit(np.cross(u,n))
        a=unit(np.cross(b,u))
        a0=np.linspace(-1.,1.,4)[None,:,None]
        st=np.stack(np.broadcast_arrays(np.linspace(.005,.245,4),.014+.972*t[:,None]),axis=2)
        value=np.array([.085,.043,.027])*rng.uniform(.85,1.27)
        for ratio in [1.,.82,.62,.42,.26]:
            arc=line[:,None]+(b[:,None]*a0+a[:,None]*.34*(.2-a0**2))*width[:,None,None]*ratio
            if shadow.sheet(arc,unit(a[:,None]+.7*b[:,None]*a0),st,value*(.72+.28*v[:,None,None])):
                count+=1
                break
        for j in range(4 if i in (1,3,4,5,6,7,9) else 2):
            offset=np.sin(turn*.6+rng.uniform(0,6.28))
            q=line+a*(v*rng.uniform(.63,3.5))[:,None]+b*(offset*width*rng.uniform(.21,.89))[:,None]
            fine+=int(coil.fibre(q,n,(.18+.82*v)*rng.uniform(.14,.35),value*rng.uniform(.82,2.07)))
    for angle in rng.uniform(-1.21,1.20,110):
        t=np.linspace(0.,1.,9)
        phase=rng.uniform(0.,TAU)
        a=angle+t*rng.uniform(-.13,.14)+.039*np.sin(phase+t*4.)
        v=rng.uniform(-.084,.004)+t*rng.uniform(.15,.28)
        h=.038+.13*np.sin(t*np.pi)+np.maximum(.0,cage.lift(a,v))
        p,n=cage.skull(a,cage.elevation(a,v),h)
        q=p*10.+n*(np.sin(np.pi*t)*rng.uniform(.54,1.88))[:,None]
        c=np.array([.084,.04,.027])*rng.uniform(.76,2.09)
        fine+=int(coil.fibre(q,n[0],(.23+.77*np.sin(t*np.pi))*rng.uniform(.086,.204),c))
    return count,fine

def shadows(base):
    d,f=base.surface('Niketas_Strands')
    keep=np.ones(len(d['POSITION']),bool)
    # Keep low flyaways, ear points and a few intermediate ribbons for
    # depth between the new curved strands. Preserve their exact bindings.
    removed=0
    for i,ids in enumerate(islands(d,f)):
        x,y,z=d['POSITION'][ids].mean(axis=0)*1000.-[0.,1633.,0.]
        soft=(x>=66. and y>10. and -18.<z<62.) or (x< -53. and y>47. and -9.<z<55.)
        if len(ids)==27 and i%22 and not soft and ((z>0. and (z<130. or y<49.)) or (z<=0. and i%5<3)):
            keep[ids]=False
            removed+=1
    cards=Loom(base,'niketas','Strands',keep)
    cards.basis['COLOR_0'][0][:,:3]*=.68
    return cards,removed

def hairstyle(base):
    hair,cards,details=locks(base)
    return {'Hair':hair,'Strands':cards},details
