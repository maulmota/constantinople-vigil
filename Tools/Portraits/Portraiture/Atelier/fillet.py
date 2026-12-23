"""Irene. Swept silver temples, soft middle part and the pinned ivory cloth."""
import numpy as np
from scipy.interpolate import CubicSpline
from scipy.ndimage import map_coordinates
from Portraiture.portraits import update_shape
from .weft import Loom,scalp,islands,unit,fade,TAU
DARK=np.array([.041,.028,.024])
WHITE=np.array([.39,.335,.272])
SILK=np.array([.884,.793,.631])
GILT=np.array([.672,.359,.072])
PI=np.pi

def edge(lon):
    return .196+.603*np.cos(lon)+.024*np.sin(lon*3.+.44)

class Wrap:
    def __init__(self,base):
        # Follow the existing cloth, including its asymmetry and rolled edge.
        old,_=base.surface('Irene_Silk')
        self.uv=old['TEXCOORD_0'][:2387]
        self.t=np.r_[0.,.009,.024,np.linspace(.041,.9998,28)]
        self.pose=old['POSITION'][:2387].reshape(31,77,3)*1e3-[0.,1594.,0.]
        self.scale=np.array([73.8,105.5,91.7])

    def at(self,lon,phi):
        phi,lon=np.broadcast_arrays(phi,lon)
        t=(phi-edge(lon))/(.5*PI-edge(lon))
        coords=[np.interp(t,self.t,np.arange(len(self.t))),((lon+PI)%TAU)*76./TAU]
        p=np.stack([map_coordinates(self.pose[:,:,k],coords,order=1) for k in range(3)],axis=-1)
        n=unit(np.stack([np.sin(lon)*np.cos(phi),np.sin(phi),np.cos(lon)*np.cos(phi)],axis=-1)/self.scale)
        return p,n

def brushed(cage,a,phi,lift):
    v=np.clip((phi-cage.line(a))/(.5*PI-cage.line(a)),-.13,.97)
    # Where the hair travels underneath the fillet it is pressed flat.
    gain=1.-.82*fade((phi-edge(a)+.105)/.175)
    p,n=cage.skull(a,phi,np.maximum(cage.lift(a,v),0.)+lift*gain*.1)
    return p*10.,n

def part(hair):
    original={k:a[0] for k,a in hair.basis.items()}
    u,v=original['TEXCOORD_0'].T
    fall=np.exp(-np.square(u/.035))*(1.-fade((v-.51)/.46))
    fall[2134:]=0.
    # Lower just the centerline of the foundation into the scalp. Offset
    # locks below meet over this part, broken by fine growth along the edge.
    margin=(1.-fade((v-.06)/.179))*fade((abs(u)-.43)/.19)*fade((1.22-abs(u))/.33)
    margin[2134:]=0.
    correction=update_shape(original,hair.index[0],-original['NORMAL']*(fall*5.8+margin*2.04)[:,None])
    for k,v in original.items():hair.basis[k][0]=v
    return correction

def bezel(base,gold):
    jewel=Loom(base,'irene','Amethyst')
    p=jewel.basis['POSITION'][0]
    origin=(p.min(axis=0)+p.max(axis=0))*.5
    # The human front plate shows a polished cabochon a little over
    # five percent of the kerchief width. Keep the centred socket fixed.
    p[:]=origin+(p-origin)*1.208
    g=gold.basis['POSITION'][0]
    g[1040:1341]=origin+(g[1040:1341]-origin)*1.208
    jewel.basis['COLOR_0'][0][:,:3]=[.117,.0098,.141]
    c=gold.basis['COLOR_0'][0]
    c[1040:1215,:3]*=[.412,.278,.206]
    c[:260,:3]*=[.88,.79,.65]
    # A slightly wider metal band runs beneath the same rolled rails.
    bar=g[:260].reshape(4,65,3)
    axis=bar[-1]-bar[0]
    bar[:2]-=.085*axis
    bar[2:]+=.085*axis
    g[260:650].reshape(65,6,3)[:]-=.085*axis[:,None]
    g[650:1040].reshape(65,6,3)[:]+=.085*axis[:,None]
    return jewel.result()

def drape(base):
    silk,_=base.surface('Irene_Silk')
    cloth=Loom(base,'irene','Silk',np.arange(len(silk['POSITION']))<2849)
    gold=Loom(base,'irene','Gold')
    jewel=bezel(base,gold)
    wrap=Wrap(base)
    u,v=wrap.uv.T
    va=(u*(TAU/11.))%TAU
    vp=v/2.4-edge(va)
    tone=np.ones(len(u))
    # These pleats pull from either temple. The longer of the two upper
    # folds turns under the shorter one a little to the left of the bun.
    cuts=[
        (1.79,3.53,[.190,.221,.256,.151,.081,.040],.17,4.22),
        (2.89,4.59,[.055,.099,.224,.249,.196,.163],.162,4.07),
        (1.24,3.78,[.281,.430,.553,.509,.348,.245,.136,.083],.285,5.08),
        (2.65,5.01,[.789,.712,.538,.468,.366,.282,.279],.322,5.53),
        (1.84,4.47,[.688,.932,1.121,1.025,.871,.686,.495,.380],.278,3.81)]
    for i,(start,end,guide,width,height) in enumerate(cuts):
        t=np.linspace(0.,1.,53 if i<2 else 73)
        a=start+(end-start)*t
        foot=CubicSpline(np.linspace(start,end,len(guide)),guide,bc_type='natural')
        rise=np.sin(t*PI)
        width=width*(.44+.66*rise)
        base=foot(a)+.009*np.sin(10.*a+i)*rise
        arc=np.array([0.,.045,.13,.26,.48,.72,.96,1.13])[:,None]
        h=np.array([-.28,.20,.81,1.,.88,.59,.18,-.18])[:,None]
        # Pin the ends beneath the surrounding fabric. Stronger contrasts
        # at the return of each fold retain the diagonal at combat distance.
        pinch=fade(t/.17)*fade((1.-t)/.17)
        phi=edge(a)+base+arc*width
        lon=np.broadcast_to(a,phi.shape)
        p,n=wrap.at(lon,phi)
        relief=h*height*(.88+.12*np.sin(a*9.+i))*pinch-1.7*(1.-pinch)
        p+=n*relief[...,None]
        nn=unit(np.cross(np.gradient(p,axis=1),np.gradient(p,axis=0)))
        uv=np.stack([lon*11./TAU,phi*2.4],axis=-1)
        light=np.array([.48,.50,.75,.94,1.03,1.,.96,.86])[:,None]
        c=light[:,:,None]*SILK*(.89+.11*pinch[:,None])
        cloth.sheet(p,nn,uv,c,strict=True)
        hit=fade((va-start)/.24)*fade((end-va)/.24)
        centre=vp-foot(va)-.009*np.sin(va*10.+i)*hit
        tone*=1.-(.32 if i<4 else .245)*np.exp(-np.square((centre+.015)/.066))*hit
        if i==2:
            # A thin tucked continuation of the headband on the long fold.
            test=fade((t-.125)/.19)*fade((.97-t)/.11)
            q=.093+np.array([.0,.007,.059,.065])[:,None]
            phi=edge(a)+base+q
            lon=np.broadcast_to(a,phi.shape)
            g,m=wrap.at(lon,phi)
            dr=np.array([.33,.80,.80,.33])[:,None]
            g+=m*((dr+height*.98)*test-2.51*(1.-test))[:,:,None]
            gn=unit(np.cross(np.gradient(g,axis=1),np.gradient(g,axis=0)))
            uv=np.stack([lon*7./TAU,phi*5.],axis=-1)
            gold.sheet(g,gn,uv,GILT*(.84+.10*test[:,None]),strict=True)
    cloth.basis['COLOR_0'][0][:2387,:3]*=tone[:,None]
    return cloth.result(),gold.result(),jewel,len(cuts)

def cards(base):
    d,f=base.surface('Irene_Strands')
    keep=np.zeros(len(d['POSITION']),bool)
    for ids in islands(d,f):
        if len(ids)==39 or (len(ids)==18 and d['POSITION'][ids,2].mean()<.035):keep[ids]=True
    return Loom(base,'irene','Strands',keep)

def dividers(cage,sign,k,t,rng):
    high=k<8
    if high:
        origin=.018+rng.uniform(.002,.033)
        first=cage.line(np.asarray(origin*sign))-.018+.027*k
        a=origin+t*2.41
        guide=[first,first+.093,first+.071,.465+.023*k,.361+.025*k,
               .299+.022*k,.181+.022*k,-.02+.02*k]
        points=[0.,.235,.51,.869,1.171,1.455,1.9,2.49]
    else:
        origin=.17+.091*(k-8)+rng.uniform(-.027,.026)
        first=cage.line(np.asarray(origin*sign))-.023
        a=origin+(2.8-origin)*t
        fraction=(k-8)/12.
        guide=[first,first+.069+.031*(1.-fraction),
                .55-.423*fraction,.28-.156*fraction,.115-.18*fraction,
                -.04-.17*fraction,-.289-.112*fraction]
        points=[origin,origin+.16,1.40+.05*fraction,1.717,2.055,2.358,2.809]
    phi=CubicSpline(points,guide,bc_type='natural')(a)
    phi+=np.sin(8.31*a+.17*k+sign)*(.043 if high else .05)*fade(t/.18)*(1.-fade((t-.7)/.2))
    phi+=np.sin(15.*a+.22*k-.8*sign)*.016
    a+=np.sin(t*14.+k*.35)*.019*fade(t/.12)
    return a*sign,phi

def temple(cage,hair,card):
    rng=hair.rng
    done=silver=fine=0
    for side in (-1.,1.):
        for k in range(20):
            t=np.linspace(0.,1.,31 if k<8 else 25)
            theta,phi=dividers(cage,side,k,t,rng)
            rise=np.sin(PI*t)
            root=fade(t/.085)
            lift=(3.8+.80*np.sin(theta*8.1+k*.4)+rng.uniform(-.78,1.61))*root-1.8*(1.-root)
            p,n=brushed(cage,theta,phi,lift)
            # Bends follow the head instead of looking at the camera.
            axis=unit(np.gradient(p,axis=0))
            b=unit(np.cross(axis,n))
            z=unit(np.cross(b,axis))
            width=rng.uniform(4.08,7.84)*(.11+.89*fade(t/.143))*(.72+.48*rise)
            taper=(.39+.61*fade(t/.229))
            c=DARK*rng.uniform(.91,1.87)
            cols=np.linspace(-1.,1.,3)[None,:,None]
            uv=np.stack(np.broadcast_arrays((k%2+np.linspace(.018,.982,3))/4.,
                                            .015+.97*t[:,None]),axis=-1)
            for ratio in (1.,.73,.51,.31):
                arc=p[:,None]+(b[:,None]*cols+z[:,None]*.43*(.22-cols**2))*width[:,None,None]*ratio
                if card.sheet(arc,unit(z[:,None]+b[:,None]*.59*cols),uv,c):
                    done+=1
                    break
            for j in range(5 if k<9 else 3):
                drift=.38*np.sin(9.11*t+rng.uniform(.1,TAU))+rng.uniform(-.63,.63)
                a=width*drift*taper
                h=rng.uniform(.03,2.31)+.62*np.sin(12.97*t+k*.7+j*.3)-.53*drift**2
                q=p+b*a[:,None]+z*(h*root)[:,None]
                grey=(k in [8,9,11,13,15] and j<2 and (side<0. or j==0)) or (k==4 and j==2)
                tint=WHITE*rng.uniform(.64,1.27) if grey else c*rng.uniform(.87,2.22)
                wid=(.22+.78*fade(t/.125))*rng.uniform(.105,.232)
                if hair.fibre(q,z[0],wid,tint):
                    fine+=1
                    silver+=int(grey)
    # Tiny roots, irregular rather than a cut row beneath the fillet.
    for sign in (-1.,1.):
        for angle in rng.uniform(.019,1.19,65):
            t=np.linspace(.0,1.,9)
            q=angle+rng.uniform(.041,.165)*t+.013*np.sin(t*6.+angle*8.)
            phi=cage.line(angle*sign)+rng.uniform(-.074,.018)+t*rng.uniform(.085,.162)
            phi+=np.sin(PI*t)*.029
            p,n=brushed(cage,q*sign,phi,.34+np.sin(PI*t)*rng.uniform(.84,2.14))
            w=rng.uniform(.079,.229)*(.20+.8*np.sin(PI*t))
            fine+=int(hair.fibre(p,n[0],w,DARK*rng.uniform(.54,2.1)))
    for sign in (-1.,1.):
        for k in range(16):
            t=np.linspace(0.,1.,16)
            begin=rng.uniform(-.008,.014)
            a=begin+t*.73
            start=.536+k*.018+rng.uniform(-.009,.009)
            phi=start+.117*fade(t/.34)-.121*t**1.43+.018*np.sin(9.*t+.18*k)
            p,n=brushed(cage,a*sign,phi,-.12+7.4*fade((t+.02)/.17))
            w=rng.uniform(.135,.255)*(.37+.63*np.sin(PI*t))
            fine+=int(hair.fibre(p,n[0],w,DARK*rng.uniform(1.,4.55)))
    # Thread distinct light sweeps between the temple and the ear. These
    # finish under the cloth rather than stopping in front of the ear.
    for sign in (-1.,1.):
        for k,(start,end,height,arc) in enumerate([
                (.34,1.55,[.601,.644,.540,.510,.410,.420],7.72),
                (.58,1.71,[.473,.442,.368,.406,.264,.213],8.25),
                (.76,1.64,[.341,.284,.297,.249,.254,.180],7.86),
                (.87,1.73,[.177,.156,.183,.109,.148,.168],6.63),
                (1.01,1.87,[.087,.057,.083,.114,.097,.015],4.81),
                (1.09,1.76,[-.035,-.090,-.031,.046,.072,.094],3.73),
                (1.12,1.67,[-.049,-.122,-.118,-.039,.053,.093],2.74)]):
            count=14 if k<3 else 9
            for j in range(count):
                phase=rng.uniform(.0,TAU)
                t=np.linspace(.0,1.,17)
                a=np.linspace(start+rng.uniform(-.077,.065),end+rng.uniform(-.02,.12),len(t))
                phi=CubicSpline(np.linspace(0,1,len(height)),height)(t)
                phi+=rng.uniform(-.037,.034)+.017*np.sin(6.5*t+phase)+.008*np.sin(14.*t+phase)
                v=fade((t+.09)/.29)*fade((1.-t)/.23)
                h=-.77+(arc+rng.uniform(-1.12,1.46)+.68*np.cos(5.87*t+phase))*v
                p,n=brushed(cage,a*sign,phi,h)
                grey=(k<3 and j%3 and sign<0.) or j%5==1
                tint=WHITE*rng.uniform(.74,1.41) if grey else DARK*rng.uniform(.92,3.61)
                w=rng.uniform(.144,.259)*(.25+.75*fade(t/.24))
                if hair.fibre(p,n[0],w,tint):
                    fine+=1
                    silver+=int(grey)
    return dict(divisions=done,silver=silver,fine=fine)

def gather(hair):
    # Mixed-direction turns tuck beneath the chignon, softening its core.
    rng=hair.rng
    done=0
    rad=np.array([44.8,35.4,31.4])
    for i in range(93):
        t=np.linspace(.0,1.,16)
        lon=rng.uniform(.0,TAU)+t*rng.uniform(1.97,3.66)
        phi=-.33+t*rng.uniform(1.46,2.36)+.21*np.sin(lon)
        u=np.c_[np.cos(lon)*np.cos(phi),np.sin(lon)*np.cos(phi),-np.sin(phi)]
        height=rng.uniform(2.87,6.29)*np.sin(PI*t)**.76+np.sin(7.*t+lon)*1.5
        p=[-1.2,-44.7,-34.1]+u*(rad+height[:,None])
        tint=rng.uniform(.73,2.7)*DARK
        w=(.35+.65*np.sin(t*PI))*rng.uniform(.106,.312)
        done+=int(hair.fibre(p,unit(u[0]/rad),w,tint))
    return done

def press(surface):
    # Compress the outermost gathered pleats with their matching substrate
    # at the measured lower back of the coif. Leave the forehead untouched.
    d,f=surface
    p=d['POSITION']*1000.-[0.,1594.,42.5]
    x,y,z=p.T
    fit=fade((y-12.)/27.)*fade((82.-y)/26.)*fade((-z+12.)/57.)
    correction=-p*np.array([.049,0.,.049])*fit[:,None]
    return update_shape(d,f,correction)

def hairstyle(base):
    hair=Loom(base,'irene','Hair')
    card=cards(base)
    shape=part(hair)
    passes=temple(scalp(base,'irene'),hair,card)
    bun=gather(hair)
    silk,gold,jewel,pleats=drape(base)
    cuff=[press(silk),press(gold)]
    return {'Hair':hair.result(),'Strands':card.result(),'Silk':silk,'Gold':gold,'Amethyst':jewel},dict(
        part=shape,pleats=pleats,chignon=bun,coif=cuff,**passes)
