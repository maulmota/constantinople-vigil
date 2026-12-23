"""Character-specific expression creases, eyebrows, lips and old injuries."""
import numpy as np
from tissue import newmask,texture,gauss,bell,gate,sat,PALETTES
import distinguish

# Relative to the centreline, v increases *up* the face.  Each side has its own rise.
# Separate inner crest and tail lengths keep the brows from feeling mirrored.
BROWS={
    'eudokia': [(37,169,659,675,681,664,8.55),(36,170,658,672,677,660,8.7)],
    'irene':   [(36,153,661,669,674,655,7.),(36,155,665,674,677,658,6.8)],
    'thekla':  [(36,158,667,682,686,666,8.4),(34,159,666,684,688,669,8.1)],
    'niketas': [(33,176,655,665,673,660,12.),(31,172,656,665,677,662,12.6)],
    'ragna':   [(35,165,654,668,678,664,8.2),(33,161,660,672,681,662,8.5)],
    'yusuf':   [(36,158,663,673,673,653,10.7),(35,158,658,673,675,654,10.8)]
}

def eyebrows(c):
    a,y,x=c.a,c.y,c.x
    rng=c.rng
    name=c.name
    # Paint a soft umber root underneath hundreds of coloured guard hairs.
    # The existing groom supplies the separate three-dimensional brow fibres.
    archer=name=='eudokia'
    dark,mid,light,silver=(newmask() for _ in range(4))
    pal=c.palette
    for s,(start,end,head,middle,peak,tail,thick) in zip((-1,1),BROWS[name]):
        px=[start-18,start,59,88,111,127,141,end,end+10]
        py=[head-3,head,head+.56*(middle-head),middle,peak-1,peak,peak+.29*(tail-peak),tail,tail-4]
        arc=lambda pos:np.interp(pos,px,py)
        width=lambda pos:thick*np.interp(pos,[start-10,start+10,81,115,end-14,end+6],[.3,1.,1.07,.79,.39,.08])
        delta=y-arc(a).astype('f')-.48*c.fine-.76*c.medium
        w=width(a).astype('f')
        area=gate((s*x-start+9.)/22.)*gate((end-s*x+5.)/22.)
        relief=bell(delta,.95*w+1.)*area
        if archer:
            c.dye(bell(delta,2.1*w+2.)*area,(-25,-22,-19))
            c.paint(sat(relief*.73),[58,41,31])
        else:
            c.paint(relief*(.12 if name!='ragna' else .21),pal.brows)
        c.height+=relief*.15
        c.rough+=relief*.093
        silver_rate={'thekla':.14,'yusuf':.21,'niketas':0.,'ragna':0.,'irene':0.}.get(name,.011)
        root_count=int((170 if archer else 148)*thick/9.)
        for _ in range(root_count):
            q=rng.beta(1.27,1.62)
            v=start+q*(end-start-3.)
            y0=arc(v)
            ystart=y0+np.clip(rng.normal(-.17,.66),-1.19,1.12)*width(v)
            tip=np.clip((v-start)/34.,0.,1.)
            dx=min(end+5-v,rng.uniform(9.,24.)*(.35+.65*tip))
            tilt=np.clip((v-start)/71.,0.,1.)
            rise=rng.uniform(5.,10.5)*(1.-tilt)**2+rng.normal(.37,1.7)
            yend=arc(v+dx)+.35*(ystart-y0)+rise
            if rng.random()<.11:
                # A few strays cross the grain, particularly on the older two.
                yend+=rng.normal(0.,2.25)
            bend=rng.uniform(.75,2.35)
            points=[(s*v,ystart),(s*(v+.41*dx),ystart+.61*(yend-ystart)+bend),(s*(v+dx),yend)]
            r=rng.random()
            target=silver if r<silver_rate else (light if r<silver_rate+.13 else (mid if r<.57 else dark))
            alpha=rng.uniform(.54,.98) if target is not silver else rng.uniform(.3,.75)
            w0=rng.uniform(.55,1.46)*(.8+.2*thick/9.)
            if not archer:
                w0*=.69
                alpha*=.76
            c.draw(target,points,w0,alpha,(.17,.64))
    dark,mid,light,silver=[texture(m,.22) for m in (dark,mid,light,silver)]
    c.paint(mid*.82,np.asarray(pal.brows)*1.18)
    c.paint(dark*.98,np.asarray(pal.brows)*.53)
    c.paint(light*(.53 if archer else .32),np.asarray(pal.brows)*1.23+[21.,15.,9.])
    c.paint(silver*.81,(184.,157.,130.))
    hair=sat(dark+mid+light+silver)
    c.height+=.24*hair
    c.rough+=.068*hair

def orbital(c):
    name=c.name
    strong=name=='eudokia'
    depth={'eudokia':.67,'yusuf':.76,'thekla':.41,'irene':.53,'niketas':.62,'ragna':.66}[name]
    inner,corner,bag,fan=(newmask() for _ in range(4))
    for s in [-1,1]:
        sign=1. if s==1 else -.8
        mirror=lambda pts:[(s*u,v) for u,v in pts]
        d=1.5*sign
        # Inner and outer lid folds. The real waterline, iris and blink remain on the rig.
        c.draw(inner,mirror([(47,632),(62,642+d),(90,648+d),(114,646),(139,635),(158,634+d)]),3.2,.90,(.2,.26),.43)
        c.draw(inner,mirror([(66,647),(82,651+d),(106,651+d),(126,646)]),1.35,.53,(.3,.22),.29)
        c.draw(inner,mirror([(49,618),(65,612),(88,608+d),(115,610),(132,613)]),1.8,.73,(.24,.2),.32)
        c.draw(corner,mirror([(118,614),(135,614),(155,619),(178,632+d)]),2.05,.82,(.28,.32),.38)
        c.draw(corner,mirror([(44,626),(52,631),(68,635+d),(101,638),(122,631),(144,619)]),2.15,.67,(.28,.1),.37)
        # A broken lower orbital bag and fainter edge in the malar skin.
        c.draw(bag,mirror([(47,611),(58,600+d),(78,590+d),(100,586+d),(124,587),(148,596),(160,597)]),2.6,.84,(.21,.41),.65)
        c.draw(bag,mirror([(57,596),(75,582),(98,579+d),(124,580+d),(136,584)]),1.40,.59,(.19,.38),.45)
        c.draw(bag,mirror([(61,596),(77,590+d),(98,587),(113,589),(129,590),(143,596)]),1.1,.58,(.24,.44),.36)
        c.draw(bag,mirror([(37,610),(43,593),(51,580),(64,574),(90,566+d)]),1.71,.64,(.18,.45),.63)
        for i in range(4 if s==1 else 3):
            end=177+c.rng.integers(-7,23)
            t=(i-1.1)*9.
            c.draw(fan,mirror([(128,612),(147,613-t*.39),(163,611-t*.88),(end,610+sign*2-t*1.50)]),
                   c.rng.uniform(1.34,2.14),c.rng.uniform(.63,.96),(.25,.41),.48)
    c.groove(inner,(-41*depth,-36*depth,-30*depth),depth,.51)
    c.groove(corner,(-46*depth,-35*depth,-25*depth),depth,.37)
    c.groove(bag,(-26*depth,-27*depth,-20*depth),.96*depth,.55)
    c.groove(fan,(-22*depth,-22*depth,-16*depth),.72*depth,.49)
    c.dye((c.spots(91,588,48,15)+c.spots(110,599,54,7))*depth,(-3.,-4.,-2.))
    if strong:
        c.dye(c.spots(55,629,22,18),(-8,-11,-7))
        c.dye(c.spots(112,640,37,11),(7.,2.,1.))

def tension(c):
    name=c.name
    frown,forehead,folds,mouth=(newmask() for _ in range(4))
    severity={'eudokia':1.,'yusuf':.84,'thekla':.34,'irene':.43,'niketas':.68,'ragna':.68}[name]
    # The central furrow is deeper on one side, where the frontalis lifts in opposition.
    c.draw(frown,[(-28,652),(-18,660),(-10,675),(-13,694),(-19,717)],3.1,.96,(.18,.42),.56)
    c.draw(frown,[(-18,656),(-11,663),(-5,677),(-6,699)],1.25,.64,(.19,.43),.28)
    c.draw(frown,[(25,655),(17,660),(12,668),(10,683),(14,705)],2.4,.81,(.23,.47),.59)
    c.draw(frown,[(-28,652),(-12,649),(-1,650),(11,648),(27,653)],2.2,.67,(.4,.36),.40)
    c.draw(frown,[(-17,643),(-7,642),(8,641),(21,643)],1.5,.61,(.27,.31),.28)
    c.draw(frown,[(-42,670),(-34,680),(-35,692),(-40,701)],1.75,.55,(.21,.44),.36)
    # Pressure lines do not continue through the temples.
    c.draw(forehead,[(-134,698),(-94,705),(-65,704),(-25,708),(-8,706),(27,708),(55,704),(86,706),(115,702),(135,699)],2.55,.81,(.21,.28),.81)
    c.draw(forehead,[(-98,712),(-72,714),(-33,716),(-20,714),(12,718),(25,716),(53,715)],1.5,.56,(.32,.28),.59)
    c.draw(forehead,[(-161,720),(-112,726),(-85,725),(-56,728),(-33,726),(-7,724),(11,728),(46,728),(79,731),(145,727)],2.26,.78,(.3,.26),.87)
    c.draw(forehead,[(-107,743),(-79,743),(-23,745),(-4,744),(28,748),(81,746),(132,744)],1.97,.68,(.23,.32),.71)
    c.draw(forehead,[(-78,756),(-36,755),(0,758),(42,756),(97,755)],1.57,.58,(.24,.42),.59)
    # Unequal nares and a softer fold as it reaches the corner of the mouth.
    for s in [-1,1]:
        mirror=lambda pts:[(s*u,v) for u,v in pts]
        c.draw(folds,mirror([(31,536),(40,527),(42,511),(39,503),(29,495)]),3.1,.79,(.2,.39),.67)
        c.draw(folds,mirror([(36,511),(45,502),(53,483),(65,460),(71,438),(76,410+s*5)]),3.28,.83 if s<0 else .74,(.24,.31),.72)
        c.draw(folds,mirror([(44,503),(57,488),(63,473),(67,456),(77,439)]),1.84,.58,(.21,.36),.52)
        c.draw(folds,mirror([(52,478),(59,459),(61,447),(65,435+s)]),1.39,.43,(.17,.39),.46)
        c.draw(mouth,mirror([(47,425),(57,420),(66,414),(67,402+s*6),(66,391+s*6)]),2.31,.78,(.11,.53),.38)
        c.draw(mouth,mirror([(13,481),(11,469),(12,452),(14,441)]),1.63,.60,(.28,.45),.39)
    face=severity*(.52 if name=='eudokia' else 1.)
    smile=severity*(.72 if name=='eudokia' else 1.)
    c.groove(frown,(-32*face,-31*face,-24*face),face*.95,.65)
    c.groove(forehead,(-27*face,-26*face,-22*face),face*.88,.65)
    c.groove(folds,(-27*smile,-29*smile,-23*smile),smile*1.24,.65)
    c.groove(mouth,(-28*smile,-24*smile,-19*smile),smile,.55)
    c.dye(c.spots(8,676,19,32)*severity,(-4,-3,0))

def lips(c):
    """Vermilion border, variable lip volume and broken vertical folds."""
    x,a,y=c.x,c.a,c.y
    archer=c.name=='eudokia'
    age=c.palette.age
    cupid=5.*bell(a-16.,8.)-2.6*bell(a,9.)
    center=416.1+1.35*np.sin(x/31.)-.00069*a*a+.16*c.fine
    edge=sat(1.-(a/65.)**2)
    upper=center+edge*((40. if archer else 17.)+cupid)+.54*c.medium
    lower=center-edge*((34. if archer else 26.)+2.3*bell(a-10.,18.))+.78*c.fine
    region=gate((65.-a)/9.)*gate((upper-y+4.)/8.)*gate((y-lower+5.)/9.)
    if archer:
        c.dye(region,(-11,-31,-17))
        c.dye(region*gate((y-center)/6.),(-9,-9,-7))
        c.dye(region*bell(y-center+24.,8.),(11.,6.,5.))
        c.dye(bell(y-center,4.6)*gate((73.-a)/21.),(-49.,-36.,-27.))
        c.dye(c.spots(56,414,11,9),(-28.,-24.,-16.))
        c.dye(c.spots(21,501,12,6),(-52.,-45.,-32.))
        c.dye(c.spots(16,498,9,3),(-51.,-31.,-24.))
        c.dye(c.spots(0,465,7,16),(-5.,-6.,-4.))
        c.dye(c.spots(15,453,6,16),(5.,4.,1.))
        c.dye(c.spots(0,434,38,3),(4.,4.,3.))
    else:
        c.dye(region,(2.,-2.,-1.))
    phi=1.78*c.fine+1.87*c.medium
    lip=region*sat((a-2.)/8.)
    ridge=c.field(1.19,6.2)
    c.height+=.067*region*ridge
    c.dye(lip*(ridge+phi*.18),(3.8,3.1,3.4))
    c.rough-=region*(.045+.027*ridge)
    crease=newmask()
    for side in [-1,1]:
        for xx in np.arange(3.,55.,3.1):
            u=side*(xx+c.rng.uniform(-1.,1.))
            opening=1.-(xx/62.)**2
            v=415.+side*1.2+c.rng.uniform(-1.,1.)
            c.draw(crease,[(u,v),(u+side*.5,v-7*opening),(u+side*1.72+c.rng.normal(0,.42),v-opening*c.rng.uniform(14.,26.))],
                   c.rng.uniform(.73,1.85),c.rng.uniform(.44,.95),(.21,.29),.35)
            c.draw(crease,[(u,v+2.),(u-.65*side,v+7.*opening),(u+.9*side,v+c.rng.uniform(10.,20.)*opening)],
                   c.rng.uniform(.73,1.55),c.rng.uniform(.34,.84),(.21,.39),.36)
    c.groove(crease,(-24.,-26.,-21.),.72,.43)

def scars(c):
    if c.name=='eudokia':
        # The old projected strip began at x=39 mm, y=-52 mm and ended at
        # x=60 mm, y=-17 mm. Its path is carried in the UVs of the skin itself.
        cut,edge,heal,bites=(newmask() for _ in range(4))
        c.draw(cut,[(98,460),(110,477),(127,498),(142,514),(151,538),(167,566)],3.9,.95,(.26,.24),.78)
        c.draw(cut,[(142,517),(146,523),(152,532),(157,536)],1.8,.71,(.24,.42),.46)
        c.draw(heal,[(97,463),(109,480),(127,501),(139,515),(149,538),(166,565)],6.6,.74,(.31,.39),.58)
        c.draw(edge,[(99,466),(106,478),(123,498),(139,518),(148,540),(163,563)],2.92,1.,(.21,.22),.65)
        c.draw(edge,[(119,493),(127,501),(140,519)],1.25,.93,(.13,.29),.6)
        for cx,cy in [(114,483),(134,508),(149,536)]:
            c.draw(bites,[(cx-5,cy+3),(cx,cy),(cx+4,cy-2)],1.5,.57,(.24,.42),.39)
        c.groove(cut,(-31,-25,-19),1.11,.67)
        c.groove(bites,(-14,-13,-10),.65,.53)
        k=texture(edge,.45)
        h=texture(heal,1.8)
        c.dye(h,(10.,9.,8.))
        c.dye(k,(21.,24.,22.))
        c.height+=k*.22
        c.rough-=h*.1+k*.052

def paint(c):
    c.complexion()
    orbital(c)
    tension(c)
    lips(c)
    scars(c)
    eyebrows(c)
    distinguish.finish(c)
    maps=c.finish()
    if c.name in ('thekla','irene','yusuf'):
        distinguish.periphery(c)
    return maps
