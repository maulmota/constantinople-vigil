"""The Pilgrim, a cedar practice pell on a lead-weighted stone foot.
Lengths are in metres, +Y up and +Z facing the player. No external art files.
"""
import sys
from pathlib import Path
from math import sin,cos,pi,tau,sqrt,exp
import numpy as np

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(next(p/'Tools'/'Monsters' for p in HERE.parents if (p/'Tools/Monsters/studio.py').is_file())))
import studio
from studio import Sculpture,rot,unit,vec,grid,linear,curve,smooth
from finishes import finishes,TEARS
import drill

WOOD='Oiled cedar';HIDE='Oxhide';CORD='Laid rope';STRAW='Cut wheaten straw';CLOTH='Linen'
BRONZE='Aged bronze';GOLD='Bright brass';IRON='Blackened iron';STONE='Banded stone';SUN='Pilgrim sun'
BROWN=linear('813e23');PALE=linear('bb7850');RED=linear('a32e24');DARK=linear('492a21')
TEAL=linear('2b5360');IVORY=linear('e0c08a')
rng=np.random.default_rng(719)
front=rot(90)

def skeleton(s):
    s.bone('spring','root',[0,.187,0])
    s.bone('saddle','spring',[0,.88,0])
    s.bone('board','saddle',[0,1.27,.145])
    s.bone('hood','saddle',[0,1.506,0])
    s.bone('crest','hood',[0,1.747,-.012])
    for side in ['R','L']:
        s.bone('arm'+side,'saddle',[(1 if side=='L' else -1)*.274,1.354,-.004])
        s.bone('tag'+side,'saddle',[(1 if side=='L' else -1)*.109,.86,.133])
    s.bone('fringe','saddle',[0,.864,.14])
    s.bone('tie','saddle',[.093,1.494,-.085])
    s.socket('head','hood',[0,.169,.073])
    s.socket('chest','board',[0,0,.052])
    s.socket('strike','board',[0,0,.137])
    s.socket('footR','root',[-.19,0,0])
    s.socket('footL','root',[.19,0,0])
    s.socket('handR','armR',[-.067,-.344,.084])
    s.socket('handL','armL',[.067,-.344,.084])

def loop(s,m,b,center,rx,rz,r,n=36,shade=1.,rotmat=None,sides=6):
    s.ring(m,center,rx,rz,r,b,n,sides,shade,rotmat)

def rivet(s,p,axis,r,b,m=GOLD):
    axis=unit(np.array(axis,dtype=float))
    p=np.array(p)
    s.sweep(m,[p-r*.25*axis,p+r*.17*axis,p+r*.43*axis,p+r*.49*axis],
            [r,r*.95,r*.73,r*.35],b,1.,n=8,cap=True,uvscale=(.12,1))

def wrap(s,b,center,rx,rz,thick,turns,step=None,shade=1.,R=None,n=30):
    if step is None:step=1.96*thick
    t=np.linspace(0,turns*tau,round(n*turns)+1)
    p=vec(np.sin(t)*(rx+.0007*np.sin(7*t)),(t/tau-turns*.5)*step+.0013*np.sin(2*t+.6),np.cos(t)*rz)
    if R is not None:p=p@R.T
    s.sweep(CORD,p+center,thick*(1+.033*np.sin(5*t)),b,shade,n=7,uvscale=(.23,3.65),cap=True)

def knot(s,b,center,angle=0.,radius=.006):
    c=np.array(center)
    for amp in [-1,1]:
        t=np.linspace(-2.7,2.8,17)
        p=vec(amp*(.018+.016*np.cos(t)),.012*np.sin(t),.009*np.sin(2*t+.35*amp))@rot(z=angle).T
        s.sweep(CORD,c+p,radius,b,n=6,uvscale=(.21,5),cap=True)
    for dx in [-.005,.005]:
        s.sweep(CORD,c+np.array([[dx,-.021,-.003],[dx,0,.012],[dx,.019,-.002]]),radius,b,.83,n=7)
    for side in [-1,1]:
        p=curve([[side*.024,-.002,-.005],[side*.031,-.018,.012],[side*.027,-.043,.012],[side*.042,-.068+.012*side,.016]],7)
        s.sweep(CORD,c+p,radius*.85,b,.94,n=7,cap=True)
        for j in range(4):
            pos=c+p[-1]+rng.normal(size=3)*.002
            s.sweep(CORD,[pos,pos+np.array([rng.uniform(-.009,.009),rng.uniform(-.017,-.006),.003])],
                    [.00145,.0004],b,.95,n=4)

def body_of_post(s):
    # Three courses of stone and a slim bronze retaining lip. Eight iron dogs
    # key the lead-filled core to the paving, leaving the cedar hinge independent.
    s.lathe(STONE,[(0,.004),(.00001,.347),(.007,.386),(.023,.4),(.075,.4),(.088,.394),
        (.108,.357),(.134,.345),(.142,.32),(.146,.13)],'root',n=16,uvscale=(2.8,2.5))
    s.lathe(IRON,[(.034,.397),(.036,.403),(.063,.403),(.067,.398)],'root',n=16,uvscale=(2,1.2))
    for y in [.038,.061]:loop(s,BRONZE,'root',[0,y,0],.400,.400,.0028,n=16)
    s.lathe(IRON,[(.128,.211),(.14,.236),(.15,.236),(.156,.219),(.164,.165),
            (.175,.145),(.218,.13),(.237,.12),(.239,.079)],'root',n=24)
    s.lathe(BRONZE,[(.18,.144),(.19,.145),(.203,.143),(.211,.131)],'root',n=24)
    for i in range(8):
        a=(i+.5)*tau/8;radial=np.array([sin(a),0,cos(a)])
        rivet(s,.194*radial+[0,.16,0],[0,1,0],.014,'root',GOLD if i%2 else BRONZE)
        rivet(s,.398*radial+[0,.051,0],radial,.010,'root',BRONZE)
        # Tapered forged holdfasts with peened tips.
        path=[radial*r+[0,y,0] for r,y in ((.122,.215),(.17,.164),(.249,.15),(.323,.144))]
        s.sweep(IRON,path,[.036,.027,.024,.018],'root',.84,6,r2=[.015,.015,.009,.008],
                axis=[cos(a),0,-sin(a)],cap=True)
        rivet(s,path[-1],[0,1,0],.009,'root',BRONZE)
    # A single shaved octagonal cedar spar with small tool marks below the hide.
    s.lathe(WOOD,[(.18,.084),(.248,.092),(.326,.092),(.408,.088),(.616,.083),(.86,.086),(1.01,.079)],
            'spring',n=10,uvscale=(.98,1.12))
    for a,b in [(.229,.272),(.655,.69)]:
        s.lathe(IRON,[(a-.003,.085),(a,.097),(b,.097),(b+.006,.084)],'spring',n=10)
        for i in range(5):
            t=(i+.5)*tau/5
            rivet(s,[sin(t)*.093,.5*(a+b),cos(t)*.093],[sin(t),0,cos(t)],.008,'spring',BRONZE)
    wrap(s,'spring',[0,.327,0],.093,.093,.0094,4.42,shade=.78)
    knot(s,'spring',[.019,.339,.103],13)
    wrap(s,'spring',[0,.621,0],.087,.087,.0087,3.42,shade=.9)
    for i in range(15):
        t=rng.uniform(-1.47,1.47);y=rng.uniform(.38,.53);l=rng.uniform(.011,.048)
        rr=.0855
        p=np.array([[rr*sin(t+k*.022),y+l*k,rr*cos(t+k*.022)] for k in [0.,.43,1.]])
        s.sweep(HIDE,p,[.0003,.0014,.0001],'spring',DARK,3)

def profile(s,m,rows,b,shade,res=36,rough=.005,scale=1.):
    # Nonuniform packed volumes, slightly pinched near each tie.
    r=np.asarray(rows)
    a=np.linspace(0,tau,res+1)[None,:];y=r[:,0,None]
    bump=rough*(.38*np.sin(3*a+.8)+.28*np.sin(5*a+2.4)+.3*np.sin(11*a+5*y)+.2*np.cos(17*a-6*y))
    x=(r[:,1,None]+bump)*np.sin(a);z=(r[:,2,None]+.7*bump)*np.cos(a)
    if r.shape[1]>3:z+=r[:,3,None]
    uv=np.stack(np.broadcast_arrays(a/tau,1-y*scale),-1)
    s.net(m,vec(x,y,z),b,shade,uv)

def crossrail(s):
    b='saddle'
    s.sweep(WOOD,[[-.362,1.346,-.006],[-.3,1.356,-.006],[0,1.364,-.006],[.3,1.356,-.006],[.362,1.346,-.006]],
            [.048,.067,.074,.067,.048],b,.89,10,cap=True,uvscale=(.55,1.27))
    s.lathe(WOOD,[(.816,.073),(.835,.089),(1.05,.096),(1.32,.092),(1.548,.068),(1.594,.063)],b,n=10)
    profile(s,STRAW,[(.764,.091,.084),(.804,.14,.119),(.872,.14,.128),(1.26,.193,.157),
        (1.37,.208,.151),(1.445,.154,.113),(1.49,.099,.085)],b,.84,40,.009,1.7)
    profile(s,HIDE,[(.827,.147,.128),(.875,.149,.132),(.945,.154,.135),(1.014,.167,.14),
        (1.145,.19,.158),(1.272,.219,.167),(1.37,.23,.161),(1.403,.219,.155),
        (1.457,.158,.118),(1.47,.129,.105)],b,BROWN,48,.006,1.5)
    # A dark red, coarsely stitched leather breast harness, mirrored on the back.
    for side in [-1,1]:
        p=curve([[side*.118,.9,-.091],[side*.15,1.103,-.108],[side*.149,1.344,-.131],
           [side*.15,1.446,-.094],[side*.148,1.473,.001],[side*.154,1.445,.088],
           [side*.159,1.359,.131],[side*.135,1.242,.152],[side*.122,.952,.095],[side*.106,.888,.089]],28)
        s.sweep(HIDE,p,.034,b,RED,n=8,r2=.0095,axis=[1,0,0],uvscale=(.26,1.3))
        for edge in [-1,1]:
            rim=p.copy();rim[:,0]+=edge*.029
            s.sweep(HIDE,rim,.004,b,PALE,n=5)
        for j in [1,4,6,8,11,13,18,20,24]:
            axis=unit(p[j]-[side*.143,1.287,0])
            if p[j,1]<1.35:axis=unit(np.array([side*.21,0,np.sign(p[j,2])]))
            rivet(s,p[j]+axis*.0085,axis,.006,b)
    # Back brace, tanned welts, and working cross-lace.
    p=curve([[0,.841,-.137],[0,.98,-.149],[0,1.29,-.174],[0,1.391,-.161],[0,1.461,-.113]],15)
    s.sweep(HIDE,p,.046,b,DARK,8,r2=.009,axis=[1,0,0],uvscale=(.4,2.1))
    for k in range(12):
        for side in [-1,1]:
            a=p[k]+[side*.032,0,-.006];d=p[k+1]+[-side*.032,0,-.006]
            s.sweep(CORD,[a,(a+d)/2+[0,0,-.003*side-.003],d],.0026,b,.81,n=5)
    wrap(s,b,[0,1.488,0],.102,.091,.0084,3.04,shade=.91)
    knot(s,b,[.047,1.485,.09],-9,.0054)
    # Padded waist collar and sun-stamped buckle.
    profile(s,HIDE,[(.811,.149,.135),(.819,.158,.142),(.872,.157,.14),(.88,.148,.134)],b,DARK)
    for y in [.82,.87]:
        loop(s,HIDE,b,[0,y,0],.155,.142,.004,36,PALE)
    wrap(s,b,[0,.897,0],.151,.136,.0063,2.2,shade=.91)
    s.oval(BRONZE,[0,.846,.145],[.046,.034,.009],b,16,6)
    loop(s,GOLD,b,[0,.846,.15],.037,.028,.0035,n=20,rotmat=front)
    rivet(s,[0,.846,.156],[0,0,1],.012,b)
    for side in [-1,1]:
        for j in [.47,.76,1.06]:
            t=j*side
            rivet(s,[.158*sin(t),.846,.142*cos(t)],[sin(t),0,cos(t)],.005,b,BRONZE)


def tassels(s):
    # The faded apron is a salvaged, split training pennon. Separate skirt
    # controls keep the loose tails swinging after the post has sprung back.
    for j in range(-3,4):
        b='fringe' if j==0 else 'tagL' if j>0 else 'tagR'
        angle=j*.561
        n=10;h=10
        u,v=grid(n,h)
        length=[.346,.308,.249,.208][abs(j)]
        a=angle+(u-.5)*.594
        y=.844-v*(length-.037*np.abs(2*u-1)**1.3+.005*np.cos(13*u+j)*v)
        fold=.009*np.sin(7*u+j)*np.sqrt(v)+.004*np.cos(31*v+2*j)*v
        x=(.153+.064*v+fold)*np.sin(a)
        z=(.137+.043*v+fold)*np.cos(a)
        color=TEAL if j%2 else RED
        P=vec(x,y,z)
        s.net(CLOTH,P,b,color,np.stack((u*.23,1-v*.7),-1),True,False)
        for edge in [0,-1]:
            s.sweep(CLOTH,P[:,edge,:],.003,b,IVORY if not j%2 else PALE,n=5)
        for row in [-1,-2]:
            p=P[row]+np.array([sin(angle),0,cos(angle)])*.0016
            s.sweep(CLOTH,p,.0039 if row==-1 else .0018,b,IVORY,n=5)
        for k in range(7):
            start=P[-1,1+k,:]
            end=start+[rng.uniform(-.005,.005),rng.uniform(-.019,-.008),.002]
            s.sweep(CLOTH,[start,end],[.002,.0008],b,color,n=4)
    # Back ties move on their own pivot in the draft.
    for j in [-1,1]:
        u,v=grid(6,14)
        x=.093+.033*j+.026*np.sin(4*v+j)+(u-.5)*.044
        y=1.492-v*(.265+.067*j-.017*np.sin(6*u))
        z=-.096-.11*smooth(v*4)-.022*np.sin(4*v+j)-.005*np.sin(5*u)
        s.net(CLOTH,vec(x,y,z),'tie',RED,np.stack((u*.24,v),-1),wrap=False)

def spray(s,b,base,axis,count,rx,rz,length,tint=.93):
    axis=unit(np.asarray(axis,float));base=np.asarray(base)
    e1=unit(np.cross(axis,[0,0,1]))
    e2=unit(np.cross(axis,e1))
    for j in range(count):
        t=rng.uniform(0,tau);rr=np.sqrt(rng.uniform(.13,1))
        off=(e1*rx*sin(t)+e2*rz*cos(t))*rr
        f=unit(axis+off*rng.uniform(.4,2.4)+rng.uniform(-.08,.08,3))
        end=base+off+length*f*rng.uniform(.41,1.)
        r=rng.uniform(.0013,.0031)
        shade=tint*rng.uniform(.54,1.24)
        s.sweep(STRAW,[base+off-axis*.022,base+off,end+off*.034],[r*.87,r,r*rng.uniform(.4,.71)],b,shade,n=4,cap=False)

def arms(s):
    for sign,suffix in [(-1,'R'),(1,'L')]:
        b='arm'+suffix
        c=np.array([sign*.274,1.354,-.004])
        axis=unit(np.array([sign*.18,-1,.27]))
        rotation=rot(x=-15,z=sign*10.2)
        def cuff(material,profile,shade,n=20):
            # Local profile increases upward from the gathered fist.
            s.lathe(material,profile,b,n,shade,c,rotation,(.68,2.14))
        cuff(STRAW,[(-.394,.017),(-.386,.044),(-.363,.056),(-.314,.054),(-.247,.074),
            (-.141,.078),(-.062,.092),(.015,.092),(.067,.066),(.078,.013)],.91,n=23)
        cuff(HIDE,[(-.352,.033),(-.352,.059),(-.344,.068),(-.289,.067),(-.272,.069),
            (-.21,.076),(-.159,.079),(-.144,.076)],BROWN,n=20)
        cuff(CLOTH,[(-.154,.073),(-.146,.089),(-.128,.092),(-.088,.099),(-.027,.104),
            (.013,.105),(.053,.092),(.079,.072),(.095,.031),(.098,.002)],RED,n=24)
        cuff(HIDE,[(-.071,.104),(-.065,.11),(-.012,.112),(.004,.105)],DARK)
        for y,r in ((-.344,.067),(-.261,.074),(-.148,.089),(-.073,.109),(-.009,.111)):
            loop(s,HIDE,b,c+rotation@[0,y,0],r,r,.004,n=22,shade=PALE,rotmat=rotation)
        for j in range(5):
            t=(j-2)*.563
            axis_r=rotation@np.array([sin(t),0,cos(t)])
            rivet(s,c+rotation@[.11*sin(t),-.037,.11*cos(t)],axis_r,.007,b,BRONZE)
        for y,r,count in [(-.304,.068,3.23),(-.197,.079,2.79),(-.112,.096,2.36)]:
            wrap(s,b,c+rotation@[0,y,0],r,r,.0066,count,shade=.91,R=rotation,n=22)
        pos=c+rotation@[sign*.026,-.29,.073]
        knot(s,b,pos,sign*19,.0042)
        spray(s,b,c+axis*.365,axis,51,.05,.053,.069)
        # A few broken shafts standing proud of the leather shoulder seam.
        spray(s,b,c+np.array([sign*.027,.063,0]),[sign*.38,.89,.14],26,.051,.046,.067,.88)

def hood(s,b):
    # One continuous panel. The UV cut follows the laced seam on the back.
    section=np.array([(1.487,.043,.049),(1.503,.075,.068),(1.54,.091,.087),
       (1.575,.11,.099),(1.64,.116,.109),(1.685,.118,.109),(1.71,.111,.106),
       (1.741,.087,.078),(1.753,.061,.057),(1.761,.018,.019)])
    def surface(x,y,d=0.):
        a=x/.11
        rx,rz=(np.interp(y,section[:,0],section[:,i]) for i in (1,2))
        bump=.0042*(.38*np.sin(3*a+.8)+.28*np.sin(5*a+2.4)+.3*np.sin(11*a+5*y)+.2*np.cos(17*a-6*y))
        for cx,cy,t,length,width in TEARS:
            u=(x-cx)*cos(t)+(y-cy)*sin(t)
            v=(x-cx)*sin(t)-(y-cy)*cos(t)
            d=d-1.62*width*np.exp(-(u/length)**2-(v/(width*2.65))**2)
        return vec((rx+bump+d)*np.sin(a),y,(rz+.7*bump+d)*np.cos(a))
    a=np.unique(np.r_[np.linspace(-pi,pi,45),np.linspace(-.65,.65,32)])[None,:]
    y=np.unique(np.r_[section[:,0],np.linspace(1.553,1.649,22)])[:,None]
    uv=np.stack(np.broadcast_arrays(a/tau+.5,(1.761-y)/.274),-1)
    s.net('Madder on linen',surface(.11*a,y),b,1.,uv)
    # Small tufts and warp ends are anchored to the same depressions used by
    # the paint mask. A private seed keeps the neighbouring straw unchanged.
    local=np.random.default_rng(805)
    for x,y,t,length,width in TEARS:
        for i in range(12):
            along=local.uniform(-.78,.78)*length
            side=(1 if i%2 else -1)*width*(.94-abs(along)/length)
            base_x=x+along*cos(t)+side*sin(t);base_y=y+along*sin(t)-side*cos(t)
            path=np.array([surface(base_x,base_y,-.00185),surface(base_x,base_y,.0014),
                           surface(base_x+local.uniform(-.003,.003),base_y-.002,.0047),
                           surface(base_x+local.uniform(-.004,.004),base_y-local.uniform(.002,.012),local.uniform(.003,.008))])
            s.sweep(CORD,path,[.0009,.00078,.00055,.00013],b,local.uniform(.52,.97),n=4)

def helm(s):
    b='hood'
    hood(s,b)
    # Folded seam at the back of the linen face. The ties pull it tightly
    # around the jaw and leave a little straw flaring under the cap.
    wrap(s,b,[0,1.522,0],.085,.082,.0052,2.3,n=26)
    seam=curve([[0,1.513,-.081],[.006,1.55,-.096],[-.005,1.63,-.114],[0,1.7,-.116]],13)
    s.sweep(CLOTH,seam,.004,b,PALE,n=6)
    for i in range(9):
        p=seam[i+1]
        s.sweep(CORD,[p+[-.013,0,-.001],p+[.011,.008,-.004]],.0021,b,.82,n=4)
    for side in [-1,1]:
        # Bronze cheek plates with an embossed line and a strap attachment.
        row=np.linspace(0,1,7)[:,None];u=np.linspace(0,1,7)[None,:]
        a=side*(.778+u*.809+.145*row)
        y=1.665-.119*row+.033*row*np.abs(u*2-1)
        rr=.122-.016*row**2+.005*np.sin(pi*u)
        P=vec(rr*np.sin(a),y,rr*np.cos(a))
        s.net(BRONZE,P,b,.91,reverse=side>0,wrap=False)
        for edge in [0,-1]:s.sweep(GOLD,P[:,edge],.0026,b,.8,n=5)
        s.sweep(BRONZE,P[-1],.004,b,n=6)
        for px in [P[1,3],P[5,3]]:
            rivet(s,px,[side*.82,0,.47],.006,b)
    # Repaired kettle cap. The front rim is thick
    # enough to take a grazing blow. Its ribs sit proud of the hammered skin.
    s.lathe(BRONZE,[(1.66,.115),(1.666,.127),(1.687,.129),(1.704,.126),(1.727,.112),
       (1.751,.089),(1.764,.064),(1.771,.026),(1.774,.004)],b,n=40,uvscale=(1.1,2.2))
    s.lathe(HIDE,[(1.655,.115),(1.66,.127),(1.679,.132),(1.682,.128)],b,n=40,shade=RED)
    for y,rr in [(1.659,.128),(1.683,.131)]:loop(s,BRONZE,b,[0,y,0],rr,rr,.0047,n=40)
    for i in range(16):
        a=tau*i/16;rad=np.array([sin(a),0,cos(a)])
        rivet(s,rad*.13+[0,1.671,0],rad,.005,b)
        if i%2==0:
            p=np.array([rad*rr+[0,y,0] for y,rr in [(1.68,.13),(1.703,.128),(1.728,.114),
                (1.752,.091),(1.765,.066),(1.774,.025)]])
            s.sweep(BRONZE,p,.004,b,.95,n=5)
    # Central brow lozenge and short pale sheaf.
    for d,r,m in [(.132,.022,BRONZE),(.137,.014,GOLD)]:
        s.oval(m,[0,1.679,d],[r,.026 if m==BRONZE else .018,.005],b,12,6)
    s.lathe(BRONZE,[(1.763,.044),(1.772,.041),(1.778,.026),(1.786,.022)],'crest',n=20)
    spray(s,'crest',[0,1.781,0],[.15,.94,-.39],38,.021,.021,.042)
    wrap(s,'crest',[0,1.786,0],.022,.022,.0024,2.14,n=14)
    for side in [-1,1]:
        spray(s,b,[side*.083,1.667,-.065],[side*.58,-.69,-.52],22,.018,.015,.101,.81)


def shield(s):
    # Sewn rawhide drum stretched over a turned cedar frame, a shallow central
    # depression records previous hits. The face can compress separately.
    b='board';mid=[0,1.27,0]
    s.lathe(WOOD,[(.133,.115),(.158,.162),(.17,.178),(.20,.190),(.221,.196),
       (.233,.186),(.241,.178)],b,48,.97,mid,front,(1.4,1.15))
    s.lathe(HIDE,[(.169,.174),(.178,.189),(.197,.197),(.23,.197),(.249,.186),
       (.252,.179),(.251,.175)],b,48,DARK,mid,front,(1.8,2.3))
    for z,r,h in [(.188,.194,.005),(.223,.197,.0055),(.248,.184,.0059)]:
        loop(s,BRONZE,b,[0,1.27,z],r,r,h,56,rotmat=front)
    # Punched outer nails, broad brass rosettes on the cardinal points.
    for i in range(28):
        a=tau*i/28;d=np.array([sin(a),cos(a),0])
        pos=np.array([0,1.27,.24])+d*.188
        rivet(s,pos,unit(d*.54+[0,0,.86]),.0085 if i%7==0 else .0046,b,GOLD)
    u,r=grid(80,23)
    a=u*tau
    radius=.1825*r
    ripple=.00076*np.sin(15*a+6*r)*r+.00058*np.sin(28*a-4*r)*r*r
    z=.251+.040*(1-r**2)**.70-.009*np.exp(-r*r/.037)+ripple
    x=radius*np.sin(a);y=radius*np.cos(a)
    uv=np.stack((.5+.498*r*np.sin(a),.5-.498*r*np.cos(a)),axis=-1)
    s.net(SUN,vec(x,y+1.27,z),b,uv=uv)
    # Recessed seam and individual saddle stitches, laid just proud of the hide.
    for i in range(62):
        a=tau*i/62
        r=.1724
        p=np.array([[r*sin(t),1.27+r*cos(t),.259+.0024*(1-abs(t-a)*29)]
             for t in [a-.033,a,a+.033]])
        s.sweep(CORD,p,.0015,b,.83,n=5,cap=True)
    for k in range(4):
        a=tau*k/4+pi/4
        rivet(s,[.146*sin(a),1.27+.146*cos(a),.272],[.17*sin(a),.17*cos(a),1],.0057,b,GOLD)

def animate(s):
    # Two damped modes. The leather pad yields first, the spar pivots in its
    # socket and the suspended limbs and tags overshoot. The stone never moves.
    def idle(t,f):
        h=tau*f
        return {'fringe':(1.1*sin(h)+.49*sin(3*h),.56*sin(2*h),.63*sin(h)),
          'tagR':(.85*sin(h+.32),1.4*sin(2*h),.68*sin(h-.76)),
          'tagL':(-.94*sin(h-.23),1.5*sin(2*h-.24),.76*sin(h+.43)),
          'tie':(2.2*sin(2*h),2.6*sin(h),-2.2*sin(h+.33)),
          'crest':(1.36*sin(3*h+.6),0,1.42*sin(h))}
    s.clip('idle',4.45,idle,loop=True,fps=24)
    directions={'f':(0,-1),'b':(0,1),'r':(1,0),'l':(-1,0)}
    for name,duration,travel in [('hit_light',11/60,.046),('hit_heavy',20/60,.105),
            ('staggered',192/60,.143),('executed',20/60,.168)]:
        for suffix,(dx,dz) in directions.items():
            def recoil(t,f):
                # The initial force is a short half-wave. Its effect arrives
                # later at the head, arm bindings and the hanging cloth.
                def spring(delay,cycles=1.14,friction=2.95):
                    k=min(1,max(0,(f-delay)/(1-delay)))
                    if name=='staggered':
                        k=min(1.,max(0,t-delay*.46)/.755)
                    return sin(tau*k*cycles)*exp(-k*friction)*1.811*(1-smooth((k-.69)/.31))
                hit=spring(0)
                head=spring(.067,1.31,2.46)
                arm=spring(.094,1.15,2.05)
                loose=spring(.156,1.14,1.94)
                compress=spring(0,1.44,4.82)
                pitch=dz*travel*49.*hit
                roll=-dx*travel*49.*hit
                hanging=0.
                if name=='staggered':
                    # The hinge settles against its forward stop and returns
                    # as the training timer expires.
                    hanging=smooth((t-.18)/.29)*(1-smooth((t-2.73)/.44))
                    pitch-=3.1*hanging
                    head-=.29*hanging
                swing=travel/.1
                p={'spring':(.84*pitch,0,.84*roll),
                   'saddle':(.27*pitch,dx*4.5*swing*hit,.27*roll),
                   'board':(dz*2.3*swing*compress,dx*5.9*swing*hit,-1.35*swing*hit,0.,0.,-.018*swing*max(0,compress)),
                   'hood':(dz*9.*swing*head-14*hanging,dx*6.*swing*head,-dx*8.8*swing*head),
                   'crest':(dz*17*swing*loose,0,-dx*12*swing*loose),
                   'fringe':(-dz*16*swing*loose,2*swing*arm,dx*12*swing*loose),
                   'tie':(-dz*11*swing*loose,dx*12*swing*loose,9.*swing*arm)}
                for sign,side in [(-1,'R'),(1,'L')]:
                    p['arm'+side]=(-dz*9*swing*arm-3*hanging,
                      sign*4*swing*head,dx*10*swing*arm+sign*5*swing*arm)
                    p['tag'+side]=(-dz*(12+sign)*swing*loose,sign*6*swing*arm,dx*9*swing*loose)
                return p
            s.clip(name+'_'+suffix,duration,recoil,fps=60)
    def held(t,f):
        return {'spring':(-2.62,0,0),'saddle':(-.84,0,0),'hood':(-14-3.6*smooth(f),0,0)}
    s.clip('pin',8/60,held,fps=60)

def build():
    s=Sculpture('practice_post',1.82)
    skeleton(s)
    finishes(s)
    body_of_post(s);crossrail(s);tassels(s);arms(s);helm(s);shield(s);animate(s)
    drill.add(s)
    studio.OUT=HERE/'Models'
    s.save()
    drill.park(studio.OUT/s.name/'model.glb')
    return s

if __name__=='__main__':build()


