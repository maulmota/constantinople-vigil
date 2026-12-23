"""Joint-local inventory fittings. Every fitted part follows an actual joint.

The profile packs weapon/head/body/hands/feet/charm in two bits apiece.
The Plain tier is the existing visible base outfit. Further grades either
add fittings to it, or replace an earlier ornament in the same place.
"""
import argparse
from tailor import *
from lamellar import peen

GILT='brass:deb565'
RIM='brass:e7c07b'
IRON='iron:64615c'
WROUGHT='iron:898781'
DARK='hide:443025'
CORD='rope:ae7548'
GEMS=dict(martim='a04435',toxotes='387585',kandelaptes='d18835',
          varangian='a94336',spatharios='315d9d',melodos='904756',alchemist='248178')
# Height, side radius, rear, front, apex, measured from the head joint.
CIRCLET={
    'martim':(.077,.095,-.089,.119,.146),
    'toxotes':(.077,.101,-.117,.133,.15),
    'kandelaptes':(.079,.125,-.151,.124,.161),
    'varangian':(.074,.091,-.099,.109,.149),
    'spatharios':(.079,.106,-.116,.132,.165),
    'melodos':(.078,.100,-.103,.106,.153),
    # Yusuf's lenses and strap lie between .058 and .103 m above the joint.
    'alchemist':(.118,.086,-.091,.103,.154),
}
WAISTS={
    'martim':(-.115,1.00,.165,-27.),
    'toxotes':(-.151,1.027,.126,-45.),
    'kandelaptes':(-.082,.973,.218,-21.),
    'varangian':(-.116,.965,.16,-34.),
    'spatharios':(-.124,1.02,.153,-32.),
    'melodos':(-.105,1.031,.126,-39.),
    'alchemist':(-.126,1.015,.158,-34.)
}

class Rack:
    def __init__(self,kind):
        self.kind=kind
        self.source=rig(kind)
        self.b=self.source.bind
        self.path=OUT/kind
        self.stone='gem:'+GEMS[kind]
        self.manifest=outfit(kind)
        self.parts={}
        self.count=0
        self.by_slot=np.zeros(6,dtype=int)
        self.grade_tris=np.zeros(4,dtype=int)
    @contextmanager
    def piece(self,name,slot,grade,bone,offset=O,rotation=I,scale=1.,*,atleast=True,attach=None):
        g=Forge(small=True)
        yield g
        file=self.path/(name+'.glb')
        tris,length=g.save(file)
        spec=attachment(bone,offset,rotation,scale) if attach is None else attach.copy()
        spec.pop('file',None)
        assert spec['bone'] in self.b
        self.parts[name]={**spec,'slot':slot,'grade':grade,'atLeast':atleast}
        self.by_slot[slot]+=tris
        self.grade_tris[grade:4 if atleast else grade+1]+=tris
        self.count+=1
    def save(self):
        spec={key:p for key,p in self.manifest.items() if not (isinstance(p,dict) and 'slot' in p)}
        write(self.path/'grips.json',{**spec,**self.parts})
        print(self.kind,self.count,'parts, triangles for each slot',self.by_slot.tolist(),
              'total',self.by_slot.sum(),'drawn by grade',self.grade_tris.tolist(),flush=True)

def leaf(g,origin,height,width,rotation,metal=GILT):
    # Folded lanceolate plate, used on shield rims, greaves and circlets.
    with g.frame(origin,rotation):
        q=np.array([0.,.21,.56,.86,1.])[:,None]
        w=np.array([.21,.82,1.,.43,.022])[:,None]*width
        u=np.array([-1.,-.14,.14,1.])[None,:]
        p=vec(w*u,q*height,.0032*(1.-abs(u))*np.sin(q*np.pi)+.002*q)
        g.grid(p,metal,lum=[.76,1.21,1.09,.85])

def wing(g,origin,rotation,size=1.,material=RIM):
    with g.frame(origin,rotation,size):
        for i in range(4):
            leaf(g,[-.006*i,.002*i,.002*i],.089-.009*i,.0095,rz(43.-i*14),material)
        g.pearl([0,0,.002],[.011,.013,.005],GOLD,6,4)

def iris(g,center,rot,scale=1.,gem='gem:276888'):
    with g.frame(center,rot,scale):
        g.pearl([0,0,0],[.022,.024,.008],RIM,10,5)
        g.pearl([0,0,.006],[.018,.020,.009],gem,10,5)
        g.pearl([0,0,.013],[.010,.011,.004],'enamel:dad1ba',8,4)
        g.pearl([0,0,.016],[.006,.007,.003],'enamel:242429',8,4)

def lion(g,where,scale=1.):
    # Shallow relief of a guard lion. Pierced outer mane, ears, brows and snout.
    with g.frame(where,scale=scale):
        g.pearl([0,0,0],[.027,.029,.008],'bronze:8b5b30',12,5)
        for j in range(12):
            leaf(g,O,.032,.006,rz(30*j),'brass:c59856')
        for s in (-1.,1.):
            g.pearl([.015*s,.016,.009],[.009,.011,.006],GILT,7,4)
            g.pearl([.007*s,.001,.010],[.013,.018,.009],GILT,7,5)
            g.tube([[.002*s,.005,.020],[.010*s,.010,.019],[.016*s,.006,.016]],.0029,RIM,4)
            g.pearl([.008*s,.003,.020],[.003,.002,.0015],IRON,5,3)
            g.pearl([.005*s,-.005,.021],[.0075,.006,.004],GILT,6,4)
        g.pearl([0.,-.002,.024],[.0044,.0028,.002],DARK,6,4)
        g.pearl([0.,-.012,.017],[.008,.007,.005],GOLD,6,4)

def helmet(rack):
    k=rack.kind
    h,w,back,front,apex=CIRCLET[k]
    zc=(front+back)*.5
    oval=(1.,(front-back)/2/w)
    size=.88 if k=='alchemist' else 1.
    with rack.piece('coif',1,1,'head',[0,h,zc],scale=(1,size,1)) as g:
        g.turn([(-.013,w-.010),(-.012,w),(-.009,w+.003),(.010,w+.002),(.012,w),(.010,w-.012)],
               'iron:78746b',24,oval=oval)
        for y in (-.011,.011):g.band(y,w+.003,.0034,COPPER,22,oval,bevel=.0006)
        # Side chains leave the eyes and the silhouette of the head intact.
        for sign in (-1.,1.):
            for j in range(4):
                with g.frame([sign*(w+.003),-.016-.013*j,-.003],ry(89*sign)@rx(90)@rz(48*(j%2))):
                    g.wire(0.,.009,.0019,WROUGHT,8,4,oval=(1.,1.18))
            peen(g,np.array([sign*(w+.002),0.,0.]),.007,X*sign,GOLD)
    with rack.piece('lion',1,2,'head',[0,h,zc],atleast=False) as g:
        rise=apex-h+.023
        for j in range(6):
            start=TAU*j/6.-.002
            end=TAU*(j+1)/6.+.002
            profile=[(.005,w+.005),(.018,w+.004),(rise*.4,w*.976),
                    (rise*.69,w*.83),(rise*.9,w*.55),(rise,.024),(rise+.004,0.)]
            g.turn(profile,WROUGHT,5,oval=oval,start=start,end=end)
            p=np.asarray([[rad*np.sin(start),y,rad*np.cos(start)*oval[1]] for y,rad in profile[:-1]])
            g.tube(p,.0029,'bronze:b68347',4)
        g.pearl([0,rise+.004,0],[.019,.012,.019],GILT,10,4)
        g.band(.005,w+.006,.009,GILT,24,oval)
        lion(g,[0,.005,w*oval[1]+.006],size)
    with rack.piece('crown',1,3,'head',[0,h,zc],atleast=False) as g:
        g.turn([(-.013,w+.001),(-.011,w+.006),(.002,w+.005),(.016,w+.005),
                (.019,w+.004),(.02,w-.005)],GOLD,24,oval=oval)
        g.band(.005,w+.006,.016,'enamel:783b32',24,oval=oval)
        for j in range(12):
            angle=j*TAU/12
            c=np.array([(w+.007)*np.sin(angle),.004,(w+.007)*np.cos(angle)*oval[1]])
            rot=ry(np.rad2deg(angle))
            if j in (0,6):
                disc(g,c,.018 if j==0 else .013,rot,GILT,rack.stone,pins=0,detail=False)
            else:
                g.pearl(c,[.0065,.0075,.004],rack.stone if j%2==0 else 'enamel:f5e5bb',7,4,rotation=rot)
            with g.frame(c,rot):
                h=.040 if j%3==0 else .031
                leaf(g,[0,.008,-.004],h,.012,rx(-10),RIM)
                g.pearl([0,h+.005,-.008],.0046,'enamel:f5e1aa',6,3)

def jewelry(rack):
    # Centred slightly to actor-right on the actual leather waist belt.
    x,y,z,angle=WAISTS[rack.kind]
    for i,name in enumerate(('bead','knot','eye','lamp')):
        with rack.piece(name,5,i,'pelvis',np.array([x,y,z])-rack.b['pelvis'],ry(angle),atleast=False) as g:
            p=[[.0,.020,-.015],[.0,.028,-.006],[0,.017,.005],[0,-.016,.009],[0,-.041,.014],[0,-.050,.025]]
            ribbon(g,p,.014,'hide:795238',normal=[Y,Y,Z,Z,Z,Z])
            g.pearl([0,-.023,.011],.0036,COPPER,6,4)
            with g.frame([0,-.053,.029]):
                with g.frame(rot=rx(90)):
                    g.wire(0,.009,.002,COPPER,9,4)
                if i==0:
                    g.pearl([0,-.018,.004],[.012,.014,.012],'enamel:ad5e37',9,5)
                    g.band(-.018,.013,.004,'trim:cc9c61',9)
                elif i==1:
                    t=np.linspace(0.,TAU,37)
                    g.tube(vec(.011*(np.sin(t)+1.3*np.sin(2*t)),
                               -.022+.012*(np.cos(t)-1.3*np.cos(2*t)),.005-.006*np.sin(3*t)),.0034,'rope:c7964d',5)
                    for s in (-1.,1.):
                        g.tube([[0,-.035,.003],[.005*s,-.05,.006],[.008*s,-.062,.009]],.003,CORD,4)
                elif i==2:
                    iris(g,[.0,-.029,.004],I,1.02)
                elif i==3:
                    g.turn([(-.068,0),(-.064,.01),(-.055,.018),(-.018,.021),(-.015,.016),(-.01,0)],
                            'gem:e69c37',9)
                    for j in range(5):
                        with g.frame(rot=ry(72*j)):
                            g.tube([[0,-.009,.013],[0,-.018,.023],[0,-.054,.02],[0,-.064,.011]],.0023,GOLD,4)
                    for y,rad in [(-.064,.013),(-.054,.02),(-.018,.022),(-.009,.017)]:
                        g.band(y,rad,.005,GOLD,10)

def gauntlet(rack,side):
    h=rack.b['hand_'+side]
    e=rack.b['lowerarm_'+side]
    bone='lowerarm_'+side
    k=rack.kind
    sg=1 if side=='l' else -1
    r={'martim':.046,'toxotes':.060,'kandelaptes':.045,'varangian':.051,
       'spatharios':.059,'alchemist':.046,'melodos':.064}[k]
    frame=basis(e-h,sg*X+.04*Y)
    def piece(name,grade):
        return rack.piece(name+'_'+side,3,grade,bone,h-e,frame)
    with piece('rivet',1) as g:
        g.turn([(.012,r-.010),(.017,r),(.028,r+.001),(.068,r+.006),
                (.094,r+.01),(.096,r+.006)],'hide:593621',12)
        for y,rad in [(.024,r+.002),(.088,r+.010)]:g.band(y,rad,.009,EDGE,12)
        g.studs(.068,r+.006,.0038,6,COPPER,segments=5,rings=3)
    with piece('bronze',2) as g:
        for i in range(5):
            with g.frame(rot=ry((i-2)*34)):
                g.turn([(.014,r+.001),(.019,r+.005),(.060,r+.010),(.092,r+.012),
                        (.108,r+.015),(.112,r+.010)],'bronze:b98550',3,start=-.28,end=.28)
                peen(g,np.array([0,.033,r+.007]),.004,Z,RIM)
    with piece('george',3) as g:
        g.band(.021,r+.006,.012,GILT,14)
        g.band(.107,r+.016,.013,GILT,14)
        with g.frame([0,.057,r+.011],rx(6)):
            disc(g,O,.022,metal=RIM,stone=rack.stone,pins=5,detail=False)
            for j in [-1.,1.]:
                leaf(g,[.018*j,.005,.001],.041,.007,rz(-j*17),RIM)

def boots(rack,side):
    k=rack.kind
    ankle=rack.b['foot_'+side]
    shin=rack.b['calf_'+side]
    sg=1 if side=='l' else -1
    bone='calf_'+side
    r=.064 if k in ('toxotes','melodos','varangian','alchemist','spatharios') else .055
    frame=basis(shin-ankle,Z)
    extent=.215 if k in ('alchemist','melodos','spatharios') else .264
    def piece(name,grade):
        return rack.piece(name+'_'+side,4,grade,bone,ankle-shin,frame)
    with piece('march',1) as g:
        g.turn([(.015,r-.009),(.033,r),(.067,r+.002),(.11,r+.005),(.15,.079),
                (extent-.008,.089),(extent,.089),(extent+.004,.078)],'hide:493123',14)
        for y,rad in [(.049,r+.003),(.14,.08),(extent-.011,.092)]:
            g.band(y,rad,.012,'hide:805636',12)
            peen(g,np.array([sg*rad,y,0]),.006,X*sg,COPPER)
    with piece('greaves',2) as g:
        for j in range(3):
            with g.frame(rot=ry((j-1)*37)):
                a=np.linspace(-.34,.34,6)
                y=np.asarray([.057,.069,.14,extent-.033,extent-.019])[:,None]
                rad=np.asarray([r+.007,r+.009,.083,.092,.094])[:,None]+.005*(1.-abs(a)/.34)
                p=vec(rad*np.sin(a),y+.012*np.cos(a*3)*(1 if j==1 else 0),rad*np.cos(a))
                g.grid(p,'bronze:bc8e53',lum=[.75,1.,1.05,1.13,.98,.70])
                peen(g,p[1,3],.005,Z,GILT)
                peen(g,p[-2,3],.005,Z,GILT)
        g.band(extent-.019,.096,.014,GILT,14)
    with piece('mercury',3) as g:
        g.band(.062,r+.012,.017,GILT,12)
        wing(g,[sg*(r+.01),.066,.001],ry(sg*90)@np.diag([sg,1.,1.]),1.12)
        leaf(g,[0,.120,.091],.096,.014,rx(8),RIM)

def spaulder(rack,side):
    k=rack.kind
    upper=rack.b['upperarm_'+side]
    elbow=rack.b['lowerarm_'+side]
    sg=1 if side=='l' else -1
    radius={'martim':.116,'toxotes':.103,'kandelaptes':.121,'varangian':.109,
            'spatharios':.114,'melodos':.109,'alchemist':.107}[k]
    frame=basis(elbow-upper,np.array([sg,.91,.06]))
    def piece(name,grade):
        return rack.piece(name+'_'+side,2,grade,'upperarm_'+side,O,frame)
    with piece('scales',1) as g:
        # The scale rows hang from a hide backing. Return its lower edge
        # towards the sleeve so a raised arm shows rolled leather under it.
        g.turn([(.010,radius-.026,.64),(.014,radius-.007,.78),
                (.053,radius-.003,.86),(.082,radius-.013,.84),
                (.113,radius-.012,.91),(.119,radius-.017,.74),
                (.111,radius-.040,.61)],'hide:815335',14,start=-1.51,end=1.51)
        for row in range(2):
            for j in range(7):
                with g.frame(rot=ry((j-3)*26)):
                    u,v=np.meshgrid(np.linspace(-.25,.25,5),np.array([0.,.11,.70,.91,1.]))
                    rad=radius+.011*v-.008*row+.004*np.cos(u*7)
                    a=u*(1.-.3*v**4)
                    y=.012+.052*row+.065*v+.007*np.cos(u*8)*v
                    g.grid(vec(rad*np.sin(a),y,rad*np.cos(a)),'iron:858889',
                           lum=np.array([.72,1.,.89,1.14,.64])[:,None])
                    peen(g,np.array([0,.064+.052*row,radius+.012-.008*row]),.005,Z,COPPER)
    with piece('porphyry',2) as g:
        # The collar opening is visible from behind and in a high guard.
        # A padded shoulder cap closes the hollow rim under the rolled metal.
        rim=[(-.084,.044),(-.077,.069),(-.058,radius-.014),(-.021,radius+.002),(.008,radius+.005),
             (.033,radius+.008),(.044,radius+.012),(.046,radius+.009)]
        g.turn(rim,'bronze:916143',14,start=-1.48,end=1.48)
        g.turn([(-.076,.0,.58),(-.085,.036,.80),(-.084,.044,1.),
                (-.077,.065,.73),(-.057,radius-.021,.69),(-.019,radius-.006,.64),
                (.021,radius-.002,.56)],'hide:724732',14,start=-1.48,end=1.48)
        roll=np.linspace(-1.48,1.48,15)
        g.tube(vec(.045*np.sin(roll),-.084,.045*np.cos(roll)),.0038,GOLD,5)
        for sign in (-1,1):
            a=1.48*sign
            h,r=np.asarray(rim).T
            edge=vec(np.sin(a)*r,h,np.cos(a)*r)
            inside=edge.copy()
            inside[:,0]*=.55
            inside[:,2]-=.030
            inside[:,1]=inside[:,1]*.77+.009
            g.grid(np.stack([edge,inside]),'hide:6b422d',lum=np.array([.95,.6])[:,None],
                   reverse=sign<0)
            g.tube(edge,.0037,GILT,5)
        angles=np.linspace(-1.49,1.49,16)
        for y in (.032,.045):
            g.tube(vec((radius+.012)*np.sin(angles),y,(radius+.012)*np.cos(angles)),.0034,GOLD,5)
        for j in range(7):
            with g.frame(rot=ry((j-3)*24)):
                g.pearl([0,.016,radius+.007],[.006,.010,.004],rack.stone,6,4)
    with piece('sun',3) as g:
        for j in range(7):
            with g.frame(rot=ry((j-3)*24)):
                leaf(g,[0,.032,radius+.018],.079,.018,rx(-5),RIM)
        with g.frame([0.,.031,radius+.021]):
            disc(g,O,.031,metal=GOLD,stone=rack.stone,pins=6,detail=False)

def make(kind):
    from ornaments import arm
    rack=Rack(kind)
    arm(rack)
    helmet(rack)
    for side in ('l','r'):
        spaulder(rack,side)
        gauntlet(rack,side)
        boots(rack,side)
    jewelry(rack)
    rack.save()

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('kinds',nargs='*')
    args=parser.parse_args()
    for k in args.kinds or list(SOURCES):make(k)
