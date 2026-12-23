"""Two Tanks. Rigid, reversible fittings for Yusuf's bronze siphon.

Each edge, glass gasket and raised pointer is real geometry. The hand anchor,
barrel and fire muzzle belong to the original weapon. Distances are metres.
"""
from pathlib import Path
import sys
HERE=Path(__file__).resolve().parent
PROJECT=next(p for p in HERE.parents if (p/'Tools/Arsenal/forge.py').is_file())
sys.path.insert(0,str(PROJECT/'Tools/Arsenal'))
from rigio import OUT,X,Y,Z,O,TAU,vec,unit,norm,basis,ry,rx,attachment,socket,Writer,write,digest
import numpy as np
from forge import Forge,material
from surfaces import encode
from scipy.interpolate import PchipInterpolator
sys.path.pop(0)
SOURCE=OUT/'alchemist'
DEST=HERE/'out'/'alchemist'
CHECK=HERE/'checks'
MOUNT=Y*.714
ORIENT=ry(4.)
WIDTH=.103
LEVEL=.073
COCK=np.array([0.,.032,.103])
FIRE='enamel:b63314'
AMBER='gem:f58a25'
BRINE='enamel:12626e'
TIDE='gem:3ec7c7'
NIGHT='iron:362f32'
TIN='brushed:9ca4a2'
BELL='bronze:ae6f37'
GOLD='brass:e4ad57'
RIM='brass:f1cb89'
BACK='bronze:70452b'
FORMAT={1:('fire',FIRE,AMBER,[1.,.196,.021]),-1:('brine',BRINE,TIDE,[.008,.717,.987])}

def center(s):
    return np.array([WIDTH*s,0.,LEVEL])

def arc(rows,n):
    a=np.asarray(rows)
    t=np.r_[0.,np.cumsum(norm(np.diff(a,axis=0)))]
    return PchipInterpolator(t,a)(np.linspace(0,t[-1],n))

class Pump(Forge):
    def __init__(self):
        super().__init__(True)
    def pole(self,p,q,r,m,e=10,seal=True):
        v=np.array(q)-p
        with self.frame(p,basis(v,X if abs(unit(v)[0])<.92 else Z)):
            height=norm(v)
            bevel=min(r*.24,height*.17)
            self.turn([(0.,r*.84),(bevel,r),(height-bevel,r),(height,r*.84)],m,e)
            if seal:
                self.flat_end(0.,r*.84,m,e,bottom=True)
                self.flat_end(height,r*.84,m,e)
    def pin(self,p,axis,r,m=GOLD,n=10):
        v=unit(axis)
        with self.frame(p,basis(v,X if abs(v[0])<.92 else Z)):
            self.pearl(O,[r,r*.55,r],m,n,3 if r<.004 else 4)
    def panel(self,p,q,a,b,m,n=8):
        d=unit(np.asarray(q)-p)
        with self.frame(p,basis(d,Y)):
            self.turn([(0.,a),(norm(np.asarray(q)-p),b)],m,n)
            self.flat_end(0.,a,m,n,bottom=True)
            self.flat_end(norm(np.array(q)-p),b,m,n)

def silhouette(g,base,sections,depth,color,n=10):
    """Cast glass lobes with convex cross sections and a pointed crown."""
    z,x,width,size=np.array(sections).T[...,None]
    a=np.linspace(0.,TAU,n+1)
    p=base+vec(x+width*np.sin(a),depth*size*np.cos(a),z)
    g.grid(p,color,closed=True,reverse=True)

def flame(g,pos,size,tint):
    with g.frame(pos,scale=size):
        silhouette(g,O,[[-.027,-.001,0.,0.],[-.023,0.,.013,.70],
            [-.015,0.,.019,.94],[-.006,.001,.0195,1.],[.004,.003,.014,.937],
            [.015,.001,.0107,.73],[.025,-.003,.0061,.42],[.035,-.003,.0037,.29],
            [.047,.001,0.,0.]],.010,tint,7 if size<.75 else 10)
        for s in (-1,1):
            silhouette(g,O,[[-.024,s*.004,0.,0.],[-.018,s*.012,.009,.7],
                [-.009,s*.022,.010,.83],[.003,s*.026,.007,.6],
                [.014,s*.026,.0035,.29],[.022,s*.033,0.,0.]],.009,tint,5 if size<.75 else 7)

def drop(g,pos,size,tint):
    with g.frame(pos,scale=size):
        silhouette(g,O,[[-.023,0.,0.,0.],[-.021,0.,.007,.5],[-.016,0.,.014,.882],
            [-.009,0.,.0174,1.],[-.003,0.,.018,.97],[.006,0.,.014,.76],
            [.014,0.,.009,.54],[.026,0.,.004,.34],[.034,0.,0.,0.]],.010,tint,8 if size<.75 else 12)

def vessels(g):
    # The fire charger has ten arrises and a tapered throat. The brine
    # cylinder swells at its waist and has two blue ribbed capacious ends.
    for s in (1,-1):
        _,dark,bright,_=FORMAT[s]
        n=10 if s>0 else 16
        with g.frame(center(s)):
            outer=[(-.087,.029),(-.082,.037),(-.069,.042),(-.056,.0425),
                   (.049,.0425),(.069,.037),(.079,.031),(.088,.025)]
            if s<0:
                outer=[(-.087,.030),(-.079,.038),(-.063,.039),(-.047,.041),
                       (-.028,.045),(.0,.046),(.028,.045),(.049,.041),
                       (.063,.039),(.08,.035),(.088,.024)]
            g.turn(outer,dark,n)
            for y,rad,w,m in [(-.082,.040,.012,BELL),(-.065,.044,.010,GOLD),
                                (.053,.044,.009,RIM),(.075,.036,.013,BELL)]:
                g.band(y,rad,w,m,n)
            if s>0:
                for j in range(5):
                    with g.frame(rot=ry(72*j)):
                        g.tube([[0,-.067,.042],[.0,-.018,.043],[.0,.027,.043],[0,.052,.042]],
                               [.004,.0029,.0029,.004],GOLD,5,cap=False)
            else:
                for u in [-.035,.030]:g.band(u,.0466,.006,BRINE,n)
                for j in range(4):
                    with g.frame(rot=ry(90*j+15)):
                        g.tube([[0,-.067,.039],[.007,-.042,.0435],[0,.005,.0465],
                                [-.007,.039,.044],[0,.054,.041]],.0029,GOLD,5,cap=False)
            # Front and back pressure glasses with raised cold marks.
            for sign in (-1,1):
                with g.frame([0.,sign*.080,0.],rx(90.-90.*sign)):
                    g.turn([(-.005,.033),(.002,.037),(.009,.036),(.014,.032),(.015,.028)],GOLD,n)
                    g.turn([(.001,.028),(.013,.029),(.0155,.026),(.017,.019),(.018,0.)],NIGHT,16)
                    g.band(.014,.030,.004,RIM,n)
                    with g.frame(rot=ry(90.-90.*sign)):
                        if s>0:flame(g,Y*.017,.51,bright)
                        else:drop(g,Y*.017,.664,bright)
            # Low-height rivets and a curved feed into the stopcock block.
            for y in (-.065,.053):
                for j in range(4):
                    with g.frame(rot=ry(j*90+18)):
                        g.pin([0.,y,.044],Z,.0036,NIGHT,8)
    for s in (-1,1):
        g.tube(arc([[.045*s,.072,.019],[.060*s,.073,.022],
                    [.073*s,.066,.039],[.087*s,.063,.051]],6),
               .0097,BELL,7,cap=False)
        g.tube(arc([[.013*s,-.077,.043],[.032*s,-.080,.066],
                    [.047*s,-.076,.077],[.074*s,-.065,.074]],6),.0098,BELL,7,cap=False)
        for y in (-.065,.053):
            g.pole([s*.041,y,.025],[s*.099,y,.044],.0094,BACK,7,False)
            g.pin([s*.066,y,.036],Z,.0065,GOLD)
    g.band(-.079,.055,.012,BELL,20)
    g.band(.081,.059,.011,GOLD,20)
    # Solid bridge from barrel to the selector lever. The key sits forward
    # of the collar so that its raised side clears the coat on a long fall.
    g.pole(COCK+.01*Y-.046*Z,COCK+.01*Y,.017,BELL,10,False)
    g.pole(COCK-.006*Y,COCK+.034*Y,.023,NIGHT,14)
    g.pole(COCK-.010*Y,COCK+.003*Y,.020,GOLD,14)
    for j in range(5):
        with g.frame(COCK,ry(45*j-90.)):
            g.pin([0.,-.002,.021],Z,.0036,RIM,7)

def lever(g,lit,s):
    _,dark,light,_=FORMAT[s]
    # The same link swings about the common barrel-parallel pin in both
    # positions. The lit badge rises over its reservoir when the cock opens.
    p=COCK-Y*.011
    d=np.array([s*.092,0.,.047])
    g.panel(p,p+d,.011,.008,BELL,10)
    g.panel(p-.007*Y,p+d-.007*Y,.005,.0037,RIM,8)
    g.pole(p-.007*Y,p+.010*Y,.0155,BELL,14)
    g.pin(p-.007*Y,-Y,.010,dark,14)
    g.pin(p-.011*Y,-Y,.0055,RIM)
    end=p+d
    g.pin(end,-Y,.013,GOLD,14)
    g.pole(end,end+Y*.035,.0085,GOLD,10)
    stem=end+Y*.02+Z*.032
    if s>0:
        flame(g,stem,1.16,GOLD)
        flame(lit,stem-.007*Y+Z*.002,.903,AMBER)
        flame(lit,stem+.007*Y+Z*.002,.903,AMBER)
    else:
        with g.frame(stem):
            g.wire(0.,.037,.0052,GOLD,20,6)
            g.pole(-Z*.036,-Z*.018,.0036,GOLD,8)
            g.wire(0.,.032,.0023,TIN,18,5)
        drop(lit,stem,1.,TIDE)
    # The selected reservoir gains luminous ribs and two live collars.
    # The opposite vessel always retains its mechanical profile and cold mark.
    with lit.frame(center(s)):
        for h,rad in [(-.054,.0438),(.042,.0447)]:
            lit.band(h,rad,.0095,light,16)
        for j in range(4):
            with lit.frame(rot=ry(90*j+45)):
                line=[[0.,-.057,.043],[0.,-.025,.046],[0.,.007,.047],[0.,.046,.044]]
                if s>0:line=[[x,y,.0425] for x,y,z in line]
                lit.tube(line,.0037,light,5,cap=False)
        for front in (-1,1):
            lit.wire(.095*front,.025,.0025,light,14,5)

def sight_material(w):
    # One shared tiny texture and material in both positions. UVs isolate
    # each charge to the central third of its half to tolerate minification.
    cols=np.array([FORMAT[s][3] for s in (1,-1)])
    srgb=1.055*cols**(1./2.4)-.055
    strip=encode(np.broadcast_to(srgb[np.arange(32)//16],(16,32,3)),'png')
    tex=w.tex('Vigil Siphon Pilot',strip,'image/png')
    return w.add('materials',dict(name='Vigil Siphon Signal',emissiveFactor=[1.,1.,1.],
        emissiveTexture=tex,doubleSided=True,pbrMetallicRoughness=dict(
        baseColorFactor=[1.,1.,1.,1.],metallicFactor=.12,roughnessFactor=.29)))

def export(path,g,lit=None,s=0):
    w=Writer()
    w.mesh(path.stem,material(w,True),*g.collect())
    if lit:
        p,n,uv,c,f=lit.collect()
        uv=(uv-.5)*[.15,.38]+[.25 if s>0 else .75,.5]
        w.mesh(path.stem+'_pilot',sight_material(w),p,n,uv,c,f)
    w.save(path)
    print(path.name,w.tris,'triangles',digest(path)[:12])

def build():
    # This entry point always writes an isolated additive folder. Promotion
    # and merging the new grip keys belong to the separate import step.
    assert DEST.resolve().is_relative_to(HERE.resolve()) and DEST.resolve()!=SOURCE.resolve()
    g=Pump()
    vessels(g)
    export(DEST/'two_tanks.glb',g)
    spec=dict(two_tanks=attachment('V_P_primary',MOUNT,ORIENT))
    sockets={}
    for s in (1,-1):
        key='tank_'+FORMAT[s][0]
        rig,glass=Pump(),Pump()
        lever(rig,glass,s)
        export(DEST/(key+'.glb'),rig,glass,s)
        spec[key]=attachment('V_P_two_tanks')
        sockets['tank'+FORMAT[s][0].title()]=socket('V_P_two_tanks',center(s))
    spec['sockets']=sockets
    write(DEST/'grips.json',spec)

if __name__=='__main__':build()
