"""Life history and groom details keyed to the already-approved identities."""
from types import SimpleNamespace
import cv2
import numpy as np
from tissue import W,H,S,X0,U0,V0,gate,bell,sat,gauss,newmask,texture,specks
from anatomy import FIT
from groom import Scalp
from workshop import lin

def broken_stubble(c,zone,n,scale,strength,grey=.01):
    """Short, bent one-day growth with individual roots and silver outliers."""
    rng=c.rng
    probs=zone.ravel().astype('d')
    probs/=probs.sum()
    idx=rng.choice(W*H,n,replace=False,p=probs)
    row,col=np.unravel_index(idx,(H,W))
    x=X0-(U0+(col+.5)/S)
    y=V0+(row+.5)/S
    grain=-np.tanh(x/12.)*(.26+.47*gate((y-409.)/86.))
    scatter=rng.normal(0.,.42,n)
    length=scale*rng.uniform(.7,2.55,n)
    u=col+length*S*(grain+scatter)
    v=row-length*S*rng.uniform(.68,1.2,n)
    dark,pale=newmask(),newmask()
    roots=np.zeros((H,W),'f')
    roots[row,col]=rng.uniform(.37,1.,n)
    for i in range(n):
        target=pale if rng.random()<grey else dark
        cv2.line(target,(int(col[i]),int(row[i])),(round(float(u[i])),round(float(v[i]))),
                 int(rng.uniform(99,241)),1,cv2.LINE_AA)
    shade=texture(dark,.26)
    silver=texture(pale,.30)
    density=sat(zone*1.45+.23)
    hair=shade*density
    sockets=gauss(roots,1.32)
    c.paint(hair*strength,(38.,28.,25.))
    c.paint(silver*density*strength,(185.,164.,139.))
    c.dye(sockets*strength,(-137.,-112.,-93.))
    c.rough+=.046*sat(zone)
    c.height+=.14*hair-.14*sockets

def ragna(c):
    # Fair skin, tiny healed split across the bridge and wind-polished high cheeks.
    w=c.spots(133,524,73,54)
    bridge=c.spots(0,538,34,42)
    lip=c.spots(5,411,47,18)
    c.dye(w+.92*bridge,(4.,-5.5,-3.))
    c.dye(c.spots(2,637,19,48),(1.,-1.8,-1.4))
    c.dye(lip,(2.,-.5,1.))
    c.dye(c.spots(71,591,38,17),(-5.,-3.,-1.))
    c.dye(c.spots(92,567,45,12),(2.,3.,3.))
    daub=sat(.64*c.spots(16,746,148,65)+w+.5*bridge)*(.86+.28*c.macro)
    c.dye(daub*specks(c.rng,1560,1.63,.81),(-28,-31,-28))
    c.dye(daub*specks(c.rng,540,2.07,1.11),(-23,-25,-23))
    raw,healed,split=(newmask() for _ in range(3))
    c.draw(raw,[(-10,569),(-6,568),(-1,569),(5,568),(12,571)],2.22,.78,(.26,.38),.48)
    c.draw(healed,[(-8,567),(-1,566),(5,566),(10,568)],3.15,.58,(.28,.39),.58)
    c.draw(raw,[(-9,565),(-7,573)],1.4,.58,(.31,.32),.35)
    c.draw(raw,[(5,571),(5,565)],1.69,.59,(.28,.35),.41)
    c.groove(raw,(-38,-43,-26),.87,.43)
    c.dye(texture(healed,.49),(12.,7.,6.))
    # Only the outside of one brow is notched.
    c.draw(split,[(115,666),(118,672),(123,681),(124,688)],3.55,.84,(.23,.31),.31)
    c.paint(texture(split,.61)*.52,(196.,137.,102.))

def niketas(c):
    # Dark upper lip, fine shadow beneath the cheek and an interrupted lower lip.
    a,x,y=c.a,c.x,c.y
    jaw=gate((504.-y+.52*(a-124.))/32.)*gate((y-294.)/60.)*gate((231.-a)/48.)
    chin=gate((366.-y+.25*a)/27.)*gate((y-275.)/65.)*gate((190.-a)/82.)
    chin*=1.-.51*c.spots(4,344,45,19)
    side=gate((a-98.)/36.)*gate((y-351.)/51.)*gate((514.+.45*(a-149.)-y)/48.)*gate((233.-a)/43.)
    jaw=jaw*gate((a-60.)/25.)
    moustache=gate((481.-y-.24*a)/17.)*gate((y-444.+.32*a)/16.)*gate((69.-a)/14.)
    sole=c.spots(0,369,26,12)
    field=sat(.66*jaw+.59*side+.9*chin+.95*moustache+.35*sole)
    bed=sat(field*(.82+.12*c.medium+.11*c.macro))
    c.dye(bed,(-12.,-9.,-6.))
    c.dye(c.spots(3,448,29,17),(-7.,-5.,-4.))
    c.dye(c.spots(1,408,48,27),(4.,-1.,1.))
    c.dye(c.spots(77,606,49,14),(-3.,-2.2,-1.))
    broken_stubble(c,bed,3290,.94,.76)
    lip=newmask()
    c.draw(lip,[(2,407),(3,397),(2,392),(4,385),(4,378)],2.15,.78,(.19,.43),.32)
    c.groove(lip,(-24.,-26.,-23.),.76,.46)
    for px,py,sx,sy in [(-158,542,2.1,3.2),(136,493,2.5,3.8),(-42,748,2.7,2.2)]:
        c.dye(c.spot(px,py,sx,sy),(-49.,-41.,-34.))

def irene(c):
    """Fine temple smile lines, warm upper lip, preserve the cheek mark."""
    c.dye(c.spots(107,574,66,23),(3.5,.2,-.8))
    c.dye(c.spots(0,396,52,15),(7.,-3.,-.5))
    c.dye(c.spots(0,449,46,14),(0.,-7.,-3.))
    c.dye(c.spots(5,543,24,25),(2.,-2.,-2.))
    c.dye(c.spots(98,675,56,11),(-11.,-9.,-7.))
    lash,fold=(newmask() for _ in range(2))
    for s in [-1,1]:
        mirror=lambda pts:[(s*u,v) for u,v in pts]
        c.draw(lash,mirror([(62,628),(77,635),(100,638),(121,631),(144,621),(161,620)]),
               3.2,.91,(.19,.31),.26)
        c.draw(lash,mirror([(83,608),(106,609),(128,612),(143,615)]),
               1.47,.53,(.38,.49),.24)
        c.draw(fold,mirror([(107,582),(128,577+s*2),(145,571),(158,560)]),
               1.55,.58,(.24,.27),.43)
        c.draw(fold,mirror([(111,578),(134,568),(144,561),(158,557+s*3)]),
               1.31,.53,(.31,.48),.59)
    c.groove(lash,(-57.,-46.,-36.),.48,.49)
    c.groove(fold,(-12.,-11.,-8.),.68,.58)

def thekla(c):
    """Separate projected nostril pigment from the top of her nose."""
    # Convert the misplaced stamps from the old vertical projection into
    # independent pore clusters. Keep her asymmetric soot mark untouched.
    for x,y in [(-11.3,527.7),(13.8,529.)]:
        d=c.spot(x,y,6.35,6.40)
        porous=2.8*c.fine+2.6*c.medium
        missing=gate((149.-c.rgb[:,:,0])/40.)*gate((d-.025)/.32)
        for i,k in enumerate((167.,102.,73.)):
            old=c.rgb[:,:,i]
            old+=1.85*missing*(k+porous-old)
        c.height+=.029*c.fine*d
    c.dye(c.spots(20,500,12,5),(-56.,-42.,-30.))
    c.dye(c.spots(94,682,58,12),(-13.,-11.,-8.))
    c.dye(c.spots(93,623,47,25),(-6.,-5.,-3.))
    # Break the identical twin lines beside the bridge without erasing age.
    c.dye(c.spot(-13,688,7,14),(8.,6.,5.))
    c.dye(c.spot(13,687,6,12),(11.,9.,7.))
    c.dye(c.spot(-8,701,12,9),(5.,4.,3.))
    c.dye(c.spot(93,696,18,6),(-7.,-8.,-7.))

def yusuf(c):
    """Curled silver whisker roots, deeper lower-lid crescent and weathering."""
    a,x,y=c.a,c.x,c.y
    temple=gate((a-166.)/43.)*gate((y-414.)/31.)*gate((590.-y)/51.)*gate((262.-a)/26.)
    jaw=gate((a-86.)/41.)*gate((y-361.)/26.)*gate((488.+.43*(a-123.)-y)/45.)*gate((219.-a)/35.)
    upper=gate((482.-y-.25*a)/16.)*gate((y-446.+.34*a)/19.)*gate((74.-a)/16.)
    roots=sat(temple*.9+jaw+.81*upper)
    c.dye(sat(roots*(.91+.14*c.medium)),(-21.,-17.,-13.))
    broken_stubble(c,roots,2810,1.42,.89,.33)
    c.dye(c.spots(101,588,51,10),(-7.,-6.,-5.))
    c.dye(c.spots(101,580,58,7),(7.,5.,4.))
    c.dye(c.spots(105,669,67,14),(-9.,-7.,-6.))
    c.dye(c.spots(0,397,55,11),(4.,-.5,.7))
    c.dye(c.spots(0,533,31,37),(2.1,-2.,-1.5))
    for x,y,w in [(-53,525,3.1),(68,519,3.77),(-125,501,2.9),(-130,718,3.41)]:
        c.dye(c.spot(x,y,w,w*1.18),(-41.,-36.,-23.))

def whisker_value(d,f):
    """Treat connected whiskers as whole fibres to keep head-turn gradients coherent."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    v=d['POSITION']*1000.
    v[:,1]-=1633.
    graph=coo_matrix((np.ones(f.size),(f.ravel(),np.roll(f,1,axis=1).ravel())),shape=(len(v),len(v)))
    n,groups=connected_components(graph,directed=False)
    count=np.bincount(groups,minlength=n)
    x,y,z=np.stack([np.bincount(groups,weights=a,minlength=n)/count for a in v.T])
    rng=np.random.default_rng(8799)
    grey=np.array([.76,.72,.65])
    original=d['COLOR_0'][:,:3]
    trans=gate((np.abs(x)-11.)/32.)
    silver=(rng.random(n)<.14+.23*trans)*rng.uniform(.31,.72,n)
    silver*=.69+.31*gate((-55.-y)/34.)
    original+=(grey-original)*silver[groups,None]
    return dict(whisker_groups=int(n),brighter=int(np.count_nonzero(silver)))

def finish(c):
    if c.name=='ragna':
        ragna(c)
    elif c.name=='niketas':
        niketas(c)
    elif c.name=='yusuf':
        yusuf(c)
    elif c.name=='irene':
        irene(c)
    elif c.name=='thekla':
        thekla(c)

def periphery(c):
    """Continue faint pore and colour variation over the temples and ears."""
    rows=slice(520,1620)
    cols=slice(1026,3026)
    surface=c.atlas[rows,cols]
    h,w=surface.shape[:2]
    a=np.abs(np.arange(w,dtype='f')[None,:]*.5-500.)
    v=np.arange(h,dtype='f')[:,None]*.5+260.
    amount=gate((a-148.)/134.)*gate((492.-a)/42.)*gate((v-263.)/109.)*gate((804.-v)/123.)
    strength={'irene':.70,'thekla':1.,'yusuf':.80}[c.name]
    def field(width):
        a=c.rng.standard_normal((max(3,h//width),max(3,w//width)),dtype='f')
        return np.clip(cv2.resize(a,(w,h),interpolation=cv2.INTER_CUBIC),-2.8,2.8)
    medium=field(8)
    large=field(31)
    coarse=field(5)
    tone=large*2.7+medium*2.7+coarse*3.2+field(2)*4.4+field(1)*5.1
    tone-=10.*sat((large*.67+medium*.77+coarse*.48-1.31)*1.57)
    colour=field(17)
    for i,weight in enumerate((1.0,.91,.74)):
        layer=surface[:,:,i].astype('f')
        layer+=amount*strength*(tone*weight+colour*[1.5,-1.1,-.8][i])
        surface[:,:,i]=np.rint(layer).clip(0,255).astype('uint8')

EYES={
    # Signed change of half-distance, lift, asymmetry, depth, and outer corner slope.
    'irene':  (-1.22, .87, .29, .31, .032),
    'thekla': ( 1.39,-.57,-.42,-.26,-.048),
    'yusuf':  ( -.57,-1.03, .25,-.74,-.024)
}
OCCULAR={'Iris','Sclera','Cornea','Caruncle','Lower_waterline','Lash_line','Lashes'}

def identity(name,body,d):
    """Move each eye as a complete rigid unit including rim and tear duct.

    The side slope is a roll around the gaze axis, so direct gaze and iris
    curvature survive. Blend into the skull outside the moving lid band.
    """
    v=d['POSITION']*1000.
    x,y,z=v.T
    t=y-{'irene':1594.,'thekla':1523.,'yusuf':1633.}[name]
    center={'irene':32.2,'thekla':33.3,'yusuf':32.5}[name]
    a=np.abs(x)
    sign=np.sign(x)
    dx,dy,bias,dz,tilt=EYES[name]
    angle=sign*tilt
    u=x-sign*center
    du=np.cos(angle)*u-np.sin(angle)*t-u
    dt=np.sin(angle)*u+np.cos(angle)*t-t
    offset=np.column_stack((du+sign*dx,dt+dy+sign*bias,np.full_like(z,dz)))
    if body in OCCULAR and body!='Lashes':
        return offset.astype('f')
    eye=gate((a-3.)/10.)*gate((69.-a)/14.)*gate((33.-abs(t))/22.)*gate((z-79.)/28.)
    if body=='Lashes':
        eye[:886]=1.
    mm=offset*eye[:,None]
    side=np.tanh(x/12.)
    spot=lambda xx,yy,ww,hh:bell(a-xx,ww)*bell(t-yy,hh)
    forehead=spot(31.,18.,21.,9.)
    side_arch=spot(47.,18.,10.,9.)
    bridge=spot(3.,-26.,12.,20.)
    nostril=spot(15.,-42.,9.,10.)
    tip=spot(0.,-38.,15.,12.)
    corner=spot(24.,-70.,10.,10.)
    upper=spot(12.,-64.,17.,7.)
    lower=spot(9.,-74.,19.,6.)
    lip=spot(15.,-69.,20.,11.)
    chin=spot(0.,-96.,25.,14.)
    cheek=spot(45.,-34.,19.,24.)
    jowl=spot(43.,-74.,22.,23.)
    if name=='irene':
        # Oval face, a narrow upper bridge and a fuller, arched vermilion edge.
        mx=side*(-.82*bridge-.62*nostril-1.48*jowl-.83*lip+.51*cheek)
        my=.43*forehead+.74*side_arch+.64*tip+.64*nostril+.49*upper-.51*lower+.56*corner
        mz=.77*upper+.79*lower-.54*tip-.37*nostril+.56*cheek+.46*chin
    elif name=='thekla':
        # Low jowls and a downward mouth under widely separated heavy lids.
        mx=side*(.97*nostril+1.07*tip+.98*cheek+2.09*jowl-1.11*lip)
        my=-1.33*forehead-.75*side_arch-.91*tip-1.83*corner+.21*upper-.87*jowl-.59*cheek
        mz=.89*forehead+1.12*tip+.68*nostril+.77*cheek+.54*jowl-.39*chin
    else:
        # Squared broad tip, deeper set eyes, heavier lower lip above the beard.
        mx=side*(1.62*nostril+1.42*tip+.74*bridge+.33*lip)
        my=-.62*forehead+.84*nostril+.44*tip-.62*lower-.51*corner
        mz=.82*forehead+.58*cheek-.91*bridge-.63*tip+.38*nostril+.84*lower
    field=np.column_stack((mx,my,mz))
    mask=gate((z-91.)/29.)*gate((abs(t)-9.)/6.)*gate((t+117.)/18.)*gate((69.-a)/14.)
    if body=='Lashes':
        mask[:886]=0.
    mm+=field*mask[:,None]
    return mm.astype('f')

def feather(name,key,d,f,model):
    """Back-comb the opaque seam under the existing alpha-tested hair fibres."""
    offset=np.array([0.,FIT[name].eye_y,0.])
    skin=model.surface(name.title()+'_Skin')[0]['POSITION']*100.-offset
    scalp=Scalp(SimpleNamespace(name=name,local=skin))
    points=d['POSITION']*100.-offset
    rays=(points-scalp.origin)/scalp.scale
    theta=np.arctan2(rays[:,0],rays[:,2])
    elevation=np.arctan2(rays[:,1],np.hypot(rays[:,0],rays[:,2]))
    dist=(elevation-scalp.line(theta))*10.
    edge=gate((1.3-abs(theta))/.51)*gate((1.27-dist)/1.09)*gate((dist+1.75)/.85)
    # Use the existing separate Hair material. No painted hair remains after shaving.
    alpha=key=='Strands'
    if name=='ragna':
        rgb=np.array([172.,102.,58.]) if alpha else np.array([198.,123.,83.])
    elif name=='irene':
        rgb=np.array([72.,50.,37.]) if alpha else np.array([100.,70.,52.])
    else:
        return np.zeros_like(points,dtype='f')
    tint=lin(rgb)/(.74 if alpha else .62)
    amount=edge*(.56 if alpha else .71)
    existing=d['COLOR_0'][:,:3]
    existing+=amount[:,None]*(tint-existing)
    if alpha:
        # Preserve the terminal taper and drift of the fine locks.
        return np.zeros_like(points,dtype='f')
    bend=(.82+.25*np.sin(theta*37.)+.13*np.sin(theta*59.+1.4))
    sink=(1.74*edge*bend)[:,None]
    radial=rays/np.maximum(np.linalg.norm(rays,axis=1,keepdims=True),1.e-4)
    return (-sink*radial).astype('f')

def tuck_ear(d,f):
    """Move two complete temple curls behind Niketas' right ear.

    These original V8 strands cross the helix at eye height in profile.
    Group bounds are checked before moving a connected 9 by 3 strip.
    """
    offset=np.zeros_like(d['POSITION'])
    for lo,hi,delta in [(8307,8334,(7.1,4.2,-1.4)),(15921,15948,(5.2,3.4,-1.2))]:
        inside=(f>=lo)&(f<hi)
        assert np.array_equal(inside.any(axis=1),inside.all(axis=1))
        assert np.unique(f[inside]).size==27
        assert np.all(d['POSITION'][lo:hi,0]<-.064)
        offset[lo:hi]=delta
    return offset

def circlet(d,f):
    """Fold both rolled rails into a single tapered tip under the silk."""
    assert len(d['POSITION'])==1341
    old=d['POSITION']*1000.
    v=old.copy()
    plate=v[:260].reshape(4,65,3)
    rails=v[260:1040].reshape(2,65,6,3)
    assert np.allclose(rails[:,:,0],rails[:,:,-1],atol=.005)
    origins=.5*(plate[1]+plate[2])
    longitude=np.abs(np.linspace(-2.12,2.12,65))
    compress=.92*gate((longitude-1.475)/.242)
    # Gold trim must sit flush in profile. Pull rolled wires below the
    # tapered underside so there are no stray bright points at the ear.
    center=np.array([0.,1600.7,53.1])
    radial=(origins-center)/np.square([73.8,105.5,91.7])
    radial/=np.linalg.norm(radial,axis=1,keepdims=True)
    proud=.53*gate((longitude-.82)/.67)*gate((1.83-longitude)/.21)
    for i in range(4):
        plate[i]+=(origins-plate[i])*compress[:,None]
        plate[i]+=radial*proud[:,None]
    for k in range(2):
        rails[k]+=(origins[:,None,:]-rails[k])*compress[:,None,None]
        rails[k]+=(radial*(proud-.81*compress)[:,None])[:,None,:]
    return v-old

def whisker_guards(d,f,source):
    """Trace individual flyaway hairs over the existing broad beard ribbons.

    A card keeps its parent follicle on the head and follows the existing
    beard curvature. The existing beard texture, material and draw call are
    reused. Short root curves break up the hard line against the cheek.
    """
    rng=np.random.default_rng(72829)
    points=d['POSITION'].reshape(-1,3,2,3).astype('f')*1000.
    center=points.mean(axis=2)
    x,y,z=center.mean(axis=1).T
    y=y-1633.
    near_lip=(abs(x)<32.)&(z>162.)&(y>-76.)
    junction=(abs(x)>35.)&(y>-74.)&(z>98.)
    other=~(near_lip|junction)
    groups=[]
    for region,amount in ((near_lip,107),(junction,178),(other,278)):
        ids=np.flatnonzero(region)
        groups.append(rng.choice(ids,min(amount,len(ids)),replace=False))
    ids=np.concatenate(groups)
    count=len(ids)
    steps=6
    c=center[ids]
    pos0,pos1,pos2=[v[:,None,:] for v in c.transpose(1,0,2)]
    t=np.linspace(0.,1.,steps)[None,:,None]
    # A quadratic through the old middle sample, including its outward bow.
    ctrl=2.*pos1-.5*(pos0+pos2)
    p=pos0*(1.-t)**2+2.*t*(1.-t)*ctrl+t*t*pos2
    def unit(v):
        return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1.e-7)
    forward=unit(np.gradient(p,axis=1))
    normal=unit((p-[0.,1562.,91.])*[1.,.22,.73])
    across=unit(np.cross(forward,normal))
    phase=rng.uniform(-np.pi,np.pi,(count,1,1))+t*rng.uniform(5.,10.,(count,1,1))
    lift=rng.uniform(1.11,2.47,(count,1,1))
    p+=normal*(-.15+(lift+.46*np.cos(phase))*np.sin(t*2.62))
    p+=across*(rng.uniform(-1.08,1.08,(count,1,1))+.61*np.sin(phase))
    # Single-hair width with some lighter locks grouped together.
    width=rng.uniform(.22,.61,(count,1,1))*(.12+.88*np.sin(.26+t*2.87))
    xy=np.stack((p-across*width,p+across*width),axis=2)
    n=unit(np.cross(across,forward))
    n=np.repeat(n[:,:,None,:],2,axis=2)
    # Reuse intact UV regions from the parent fibres without flattening tips.
    chart=d['TEXCOORD_0'].reshape(-1,3,2,2)[ids]
    uv=chart[:,:1]*(1.-t[...,None])+chart[:,-1:]*t[...,None]
    silver=np.where(near_lip[ids],.24,.42+.38*gate((abs(x[ids])-19.)/24.))
    brightness=np.where(rng.random(count)<silver,rng.uniform(.52,.99,count),rng.uniform(.055,.21,count))
    gradient=(.41+.59*gate(t/.54))*brightness[:,None,None]
    rgb=np.repeat((gradient*np.array([1.,.96,.91]))[:,:,None,:],2,axis=2)
    # Reject an entire guard when a highly curled old card would turn it
    # inside out. Trimming only a triangle would leave an open hard edge.
    triplets=(2*np.arange(steps-1)[:,None]+[0,1,2,2,1,3]).reshape(-1,3)
    tri=xy.reshape(count,steps*2,3)[:,triplets]
    area=np.cross(tri[:,:,1]-tri[:,:,0],tri[:,:,2]-tri[:,:,0])
    expected=n.reshape(count,steps*2,3)[:,triplets[:,0]]
    valid=((unit(area)*expected).sum(axis=2)>.4).all(axis=1)
    assert valid.sum()>.82*count
    xy,n,uv,rgb=(arr[valid] for arr in [xy,n,uv,rgb])
    count=int(valid.sum())
    length=count*steps*2
    joints=np.zeros((length,4),dtype='u1')
    joints[:,0]=source.joints.index('head')
    additions=dict(POSITION=xy.reshape(length,3)*.001,NORMAL=n.reshape(length,3),TEXCOORD_0=uv.reshape(length,2),
                   COLOR_0=np.c_[rgb.reshape(length,3),np.ones(length)],JOINTS_0=joints,
                   WEIGHTS_0=np.tile([1.,0.,0.,0.],(length,1)))
    start=len(d['POSITION'])
    for key in d:
        d[key]=np.concatenate((d[key],additions[key].astype(d[key].dtype)))
    ix=start+np.arange(length).reshape(count,steps*2)
    first=ix[:,:-2:2].ravel()
    extra=(first[:,None]+np.array([0,1,2,2,1,3])[None,:]).reshape(-1,3)
    return np.concatenate([f,extra]),count
