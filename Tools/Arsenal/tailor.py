"""Pattern cutting for Vigil. Measurements are in the source rigs' bind space."""
from forge import *
from posing import ramp, mix

GOLD='brass:d2a252'
COPPER='bronze:a26e43'
STEEL='iron:949da0'
THREAD='trim:e4bd71'
BELT='hide:583627'
EDGE='hide:946144'
SOOT='hide:372921'
IVORY='silk:e4d7bb'
OX='cloth:8d2925'
WINE='cloth:692f3d'
BLUE='cloth:203e6a'
GREEN='cloth:24524f'

# Elliptical section height, breadth radius, rear and front limits.
# These are the surface measurements of the clothes, not the anatomy.
TORSO={
'kandelaptes':[
    (.900,.189,-.137,.172),(.94,.182,-.130,.153),(.960,.170,-.123,.146),
    (.976,.169,-.122,.142),(1.00,.178,-.130,.155),(1.02,.174,-.134,.157),
    (1.048,.178,-.136,.162),(1.101,.190,-.140,.171),(1.162,.201,-.147,.184),
    (1.20,.201,-.148,.187),(1.25,.201,-.146,.179),(1.29,.207,-.133,.168),
    (1.32,.212,-.119,.146),(1.345,.212,-.104,.135),(1.368,.200,-.087,.123),
    (1.381,.153,-.066,.117),(1.394,.102,-.033,.112),(1.400,.076,-.017,.111),
    (1.392,.053,.003,.091)],
'martim':[
    (.965,.187,-.134,.154),(.99,.177,-.131,.150),(1.017,.168,-.122,.144),
    (1.045,.171,-.128,.148),(1.06,.183,-.132,.157),(1.085,.181,-.132,.154),
    (1.12,.184,-.138,.154),(1.21,.193,-.141,.162),(1.28,.208,-.141,.169),
    (1.32,.212,-.139,.168),(1.35,.218,-.130,.165),(1.38,.222,-.126,.154),
    (1.41,.226,-.116,.142),(1.443,.218,-.099,.127),(1.465,.209,-.089,.118),
    (1.48,.166,-.070,.108),(1.49,.104,-.046,.099),(1.493,.071,-.036,.091),
    (1.479,.050,-.021,.071)],
'toxotes':[
    (.970,.157,-.119,.142),(.999,.148,-.113,.132),(1.026,.144,-.105,.127),
    (1.053,.144,-.104,.126),(1.07,.149,-.109,.131),(1.092,.152,-.109,.140),
    (1.112,.151,-.107,.134),(1.174,.16,-.115,.145),(1.218,.173,-.123,.163),
    (1.26,.182,-.127,.174),(1.29,.182,-.128,.178),(1.324,.182,-.124,.164),
    (1.352,.185,-.112,.148),(1.384,.190,-.098,.136),(1.40,.188,-.095,.123),
    (1.421,.177,-.081,.114),(1.437,.161,-.068,.103),(1.449,.121,-.048,.096),
    (1.457,.067,-.031,.083),(1.45,.042,-.012,.068)]
}
# Rendering the inventory and the player uses the same mesh and skin weights.
HIDE={
    'varangian':['Twill','Pinafore','Hem','Binding','Bronze','Embroidery'],
    'spatharios':['Homespun','Linen','Brocade','CopperThin'],
    'alchemist':['Homespun','Linen','Brocade','CopperThin'],
    'melodos':['Indigo','Embroidery','Bronze']
}
# Preserve the original cobbler's shoes on all the fighting rigs.
TRIM={'spatharios':('Cobbler',.37),'alchemist':('Cobbler',.37),'melodos':('Hide',.4)}

def expand(lines,allowance):
    return np.asarray(lines)+[0.,allowance,-allowance,allowance]

def cross_section(lines,y,extra=0):
    a=np.array(lines).T
    assert np.all(np.diff(a[0])>0)
    return (np.stack([y,*[np.interp(y,a[0],row) for row in a[1:]]],-1)
            +np.asarray(extra)[...,None]*[0.,1.,-1.,1.])

def group_weights(source,weights):
    values=np.stack(np.broadcast_arrays(*weights.values()),-1)
    n=len(values)
    assert np.min(values)>-1e-6
    keys=np.array([source.joints.index(k) for k in weights])
    w=np.zeros((n,4));j=np.zeros((n,4),int)
    order=np.argsort(-values,axis=-1,kind='stable')[:,:4]
    w[:,:order.shape[1]]=np.maximum(0.,values[np.arange(n)[:,None],order])
    j[:,:order.shape[1]]=keys[order]
    assert w.sum(-1).min()>0.
    w/=w.sum(-1)[:,None]
    j[w==0.]=0
    return j,w

def cloth_wave(a,y,phase=0):
    return (.49*np.sin(9*a+y*4+phase)+.27*np.sin(14*a-7*y+.65)+
            .18*np.cos(21*a+y*1.5+phase)+.10*np.cos(31*a-6*y))

def roundbox(a,power=1.):
    return np.sign(a)*np.power(abs(a),power) if power!=1. else a

def ellipse(profile,a,*,pleat=0,phase=0,power=1.,offset=0):
    y,w,b,f=np.moveaxis(np.asarray(profile),-1,0)
    r=pleat*cloth_wave(a,y,phase)+offset
    x=(w+r)*roundbox(np.sin(a),power)
    z=(b+f)*.5+((f-b)*.5+r)*roundbox(np.cos(a),power)
    return vec(x,y,z)

def banded_panels(g,p,fabric,lum=1.,*,repeat=1,vertical=1,reverse=False,flipuv=False):
    """Join the normals on the shared selvedges of adjacent cloth panels."""
    ny,nx=p.shape[:2]
    f=grid_faces(ny,nx)
    if reverse: f=f[:,::-1]
    n,_=normals(np.asarray(p).reshape(-1,3),f)
    n=n.reshape(ny,nx,3)
    if np.max(norm(p[:,0]-p[:,-1]))<1e-7:
        n[:,0]=n[:,-1]=unit(n[:,0]+n[:,-1])
    lum=np.broadcast_to(lum,(ny,nx))
    ix=np.rint(np.linspace(0,nx-1,repeat+1)).astype(int)
    iy=np.rint(np.linspace(0,ny-1,vertical+1)).astype(int)
    for y0,y1 in zip(iy,iy[1:]):
        for x0,x1 in zip(ix,ix[1:]):
            sel=np.s_[y0:y1+1,x0:x1+1]
            u,v=np.meshgrid(np.linspace(0,1,x1-x0+1),np.linspace(1,0,y1-y0+1))
            uv=np.stack([u,v] if not flipuv else [v,u],-1)
            g.grid(p[sel],fabric,lum[sel],uv=uv,normal=n[sel],reverse=reverse)

def disc(g,center,radius,rot=I,metal=GOLD,stone='gem:753833',*,pins=8,detail=True):
    """A shallow cast disc fibula, with a twisted rim and eight nailheads."""
    with g.frame(center,rot@rx(90),radius):
        g.turn([(-.18,.16),(-.11,.91),(-.05,1.),(.037,1.),(.09,.92),
                (.084,.82),(.04,.80),(.014,.71),(.065,.49),(.105,.32),(.105,0)],
               metal,24 if detail else 14)
        g.turn([(.06,.70),(.079,.69),(.09,.42),(.08,.37)],'bronze:785338',24 if detail else 14)
        g.pearl([0,.10,0],[.31,.18,.31],stone,12 if detail else 8,5)
        if pins:
            g.studs(.087,.565,.098,pins,metal,segments=5,rings=3)
        if detail:
            a=np.linspace(0,TAU,65)
            g.tube(vec(.837*np.sin(a),.085+.02*np.sin(a*16),.837*np.cos(a)),.033,'brass:e6c383',4,cap=False)

def ribbon(g,path,width,material,*,normal=Z,light=1.,depth=.003,pipe=None):
    pts=np.asarray(path)
    tangent=unit(np.gradient(pts,axis=0))
    side=unit(np.cross(tangent,np.asarray(normal)))
    front=np.cross(side,tangent)
    w=np.broadcast_to(width,(len(pts),))
    u=np.array([-1.,-.82,0.,.82,1.])
    xyz=(pts[:,None]+.5*w[:,None,None]*side[:,None]*u[None,:,None]+
         depth*front[:,None]*(1-u*u)[None,:,None])
    g.grid(xyz,material,lum=np.broadcast_to(light,(len(pts),))[:,None]*[.68,1.,1.09,1.,.73])
    if pipe is not None:
        for edge in (xyz[:,0],xyz[:,-1]):
            g.tube(edge,.0019,pipe,5)

class Tailor(Forge):
    def __init__(self,kind):
        super().__init__()
        self.kind=kind
        self.base=SOURCES[kind]
        self.rig=rig(kind)
        self.b=self.rig.bind
        self.body=np.array(TORSO[self.base])
        self.waist={'kandelaptes':.960,'toxotes':1.037,'martim':1.017}[self.base]
        self.shoulder=self.b['upperarm_l'][1]
        self.binding=self.chest
        self.cloth={'varangian':OX,'melodos':WINE,'alchemist':GREEN,'spatharios':BLUE,'martim':'cloth:795033'}[kind]
        self.tints={}

    def chest(self,p):
        x,y,z=p.T
        # These thresholds follow the donor spine weights above the waist.
        h=y-self.waist
        a=ramp(h,-.028,.064); b=ramp(h,.051,.125); c=ramp(h,.115,.20)
        cap=.32*ramp(y,self.shoulder-.095,self.shoulder+.015)*ramp(abs(x),.102,.208)
        return group_weights(self.rig,{'pelvis':1-a,'spine_01':a*(1-b),'spine_02':a*b*(1-c),
                    'spine_03':a*b*c*(1-cap),'clavicle_l':cap*(x>0),'clavicle_r':cap*(x<=0)})

    def skirt(self,p):
        x,y,z=p.T
        # Keep the centre gores continuous across both knees. Replacing direct
        # thigh/calf blending avoids a cleft when a fighter takes a long step.
        move=ramp(y,self.waist-.025,self.waist-.256)
        weights={'pelvis':1-move}
        angle=(np.arctan2(x,z-.016)/TAU*8.)%8
        for i in range(8):
            weights['fold_'+str(i)]=np.maximum(1.-np.abs((angle-i+4)%8-4),0.)*move
        return group_weights(self.rig,weights)

    def mantle(self,p):
        x,y,z=p.T
        h=ramp(y,self.waist-.08,self.shoulder-.12)
        clav=.22*ramp(abs(x),.12,.216)*ramp(y,self.shoulder-.11,self.shoulder)
        fall=.48*ramp(y,self.waist-.05,self.waist-.36)
        left=ramp(x,-.178,.178)
        # A rear panel is hung on a weighted pair of neighbouring fold
        # bones, so it can trail the stride without being driven by a shin.
        weights={'spine_03':h*(1-clav),'clavicle_l':clav*(x>0),'clavicle_r':clav*(x<=0),
                'pelvis':(1-h)*(1-fall),'fold_4':fall*.56,'fold_3':fall*.44*left,'fold_5':fall*.44*(1-left)}
        return group_weights(self.rig,weights)

    def panel(self,profile,fabric,*,pleat=0,phase=0,segments=48,repeat=3,vertical=1,
              start=-np.pi,end=np.pi,shade=1.,power=1.,deform=None,reverse=False):
        section=np.asarray(profile)
        y=section[:,0,None]
        a=np.linspace(start,end,segments+1)[None,:]
        p=ellipse(section[:,None,:],a,pleat=pleat,phase=phase,power=power)
        if deform is not None:
            p=deform(p,a,y)
        lum=np.broadcast_to(np.atleast_1d(shade).reshape(-1,1),(len(y),1))*(1.+5.5*pleat*cloth_wave(a,y,phase))
        banded_panels(self,p,fabric,lum,repeat=repeat,vertical=vertical,reverse=reverse)
        return p

    def torso(self,material=None,pleat=.009,mail=False):
        shade=np.ones(len(self.body))
        shade[[0,2,3,5,6,-4,-2,-1]]=[.59,.51,.63,.94,.86,.89,.78,.44]
        self.panel(self.body[:-2],material or self.cloth,segments=72,repeat=4 if mail else 3,vertical=2 if mail else 1,
                   shade=shade[:-2],pleat=pleat)
        # Sew the facing into the last shirt row. An independent raised band
        # would intersect the links on a shoulder roll.
        if mail:
            # Gradually flatten the mail corrugations before the turned
            # wool edge. The inner return disappears into the neck.
            a=np.linspace(-np.pi,np.pi,73)[None,:]
            collar=np.array([self.body[-3],(1.399,.085,-.024,.117),
                              (1.402,.074,-.019,.119),(1.402,.064,-.015,.115),
                              (1.398,.052,-.008,.105),(1.383,.035,.011,.078)])
            p=ellipse(collar[:,None,:],a,pleat=pleat*np.array([1.,.58,.32,.12,.05,0.])[:,None])
            banded_panels(self,p,self.cloth,np.array([.77,.99,1.21,1.15,.86,.41])[:,None],repeat=4)
            return
        self.panel(self.body[-3:],self.cloth,segments=72,shade=(.83,1.20,.66),repeat=4,pleat=pleat)

    def belt(self,height=.059,material=BELT,buckle=GOLD,*,extra=.013,fall=.006):
        h=self.waist
        y=h+np.array([-.50,-.46,-.35,.04,.40,.49,.5])*height
        allowances=np.array([-.006,-.001,.001,.002,.002,0.,-.005])
        lines=np.array([cross_section(self.body[:-1],v,extra+a) for v,a in zip(y,allowances)])
        # The leather belt is attached at the hips, without upper chest twist.
        with self.frame(bone='pelvis'):
            p=self.panel(lines,material,shade=(.55,1.08,.99,.91,1.,1.17,.62),repeat=5,
                         deform=lambda p,a,y:p+vec(0.,-fall*np.cos(a)+.003*np.sin(a),0.))
            for row in [p[1],p[-2]]:
                self.tube(row[:-1],.0014,EDGE,4,closed=True)
            z=p[3,24,2]+.004
            w=.044
            with self.frame([.012,h-fall,z]):
                pts=[[-w,-.020,0],[-w+.007,-.026,.002],[w-.007,-.026,0],[w,-.020,-.003],
                    [w,.019,-.003],[w-.007,.025,0],[-w+.009,.025,.002],[-w,.019,0]]
                self.tube(pts,.0043,buckle,7,closed=True)
                self.tube([[-w,0,.002],[.020,0,.006],[w-.002,0,.004]],.0031,buckle,6)
            for a in np.arange(-.52,-2.8,-.38):
                self.pearl(ellipse(lines[3],a)+vec(.001*np.sin(a),-fall*np.cos(a),.001*np.cos(a)),.0039,buckle,6,4)
        self.beltlines=lines

    def skirts(self,section,fabric,trim,hemwidth=.036,pleat=.019,segments=72):
        lines=np.asarray(section)
        start=lines[0,0]+hemwidth
        body=np.vstack([cross_section(lines,start),lines[lines[:,0]>start+1e-4]])
        shade=np.linspace(.95,.72,len(body))
        shade[:3]=[.89,.98,.91]
        def deform(p,a,y):
            return p+vec(0.,(.010*np.sin(4*a+.54)+.005*np.sin(9*a))*
                      ramp(y,self.waist-.13,lines[0,0]),.0)
        with self.frame(bone=self.skirt):
            self.panel(body,fabric,segments=segments,pleat=pleat,repeat=4,shade=shade,deform=deform)
            y=lines[0,0]+np.array([0.,.003,hemwidth-.002,hemwidth])
            band=cross_section(lines,y)
            edge=self.panel(band,trim,segments=segments,pleat=pleat,repeat=10,shade=(.75,1.,1.05,.73),deform=deform)
            self.tube(edge[0,:-1],.0029,fabric,5,closed=True)
            self.tube(edge[-1,:-1],.0019,trim,4,closed=True)
            self.skirtlines=lines

    def sleeves(self,side,material,*,cuff='cloth:9b6841',mail=False,volume=1.,long=False,cap=None,lining=None):
        u,e,h=[self.b[k+'_'+side] for k in ('upperarm','lowerarm','hand')]
        a,b=unit(e-u),unit(h-e)
        # Blend sleeve rings along the bent elbow. The upper sleeve flows
        # from the shoulder, then the gathered cuff follows the forearm.
        shoulder=basis(a,Z)
        elbow=basis(unit(a+b),Z)
        wrist=basis(b,Z)
        def path(t,rad,shade=1.):
            center=mix(u,e,t) if t<=1. else mix(e,h,t-1)
            if t<.75: frame=shoulder
            elif t<1.: frame=basis(mix(a,elbow[:,1],(t-.75)*4),Z)
            elif t<1.23: frame=basis(mix(elbow[:,1],b,(t-1)/.23),Z)
            else: frame=wrist
            theta=np.linspace(-np.pi,np.pi,25)
            wave=.55*np.sin(5*theta+t*4)+.23*np.sin(9*theta-t*2)+.14*np.cos(12*theta+t*2)
            radius=rad*volume+.0047*wave
            points=vec(radius*np.sin(theta),.004*np.sin(3*theta+t*6),radius*np.cos(theta))@frame.T+center
            return points,shade*(1.+.083*wave)
        def sleeve_skin(p):
            shoulder_mix=.14*ramp((p-u)@a,.068,-.021)
            f=ramp((p-e)@unit(a+b),-.069,.083)
            return group_weights(self.rig,{'upperarm_'+side:1-f-shoulder_mix,
                              'clavicle_'+side:shoulder_mix,'lowerarm_'+side:f})
        rings=[
            (-.25,.020,.51),(-.21,.055,.77),(-.09,.078,.88),(.03,.088,.95),(.16,.089,1.),
            (.32,.086,1.),(.44,.079,.96),(.50,.074,.83),(.54,.076,1.),(.66,.071,.91),
            (.76,.068,.88),(.83,.073,.97),(.89,.067,.85),(.95,.064,.81),(1.00,.062,.94),
            (1.084,.063,.82),(1.14,.064,1.),(1.184,.060,.89)]
        if long:
            rings+=[(1.27,.064,.95),(1.36,.063,.96),(1.47,.061,.96),(1.61,.056,1.),
                    (1.68,.055,.91),(1.73,.056,1.),(1.80,.050,.91),(1.86,.046,.92)]
        with self.frame(bone=sleeve_skin):
            pos,lum=zip(*(path(*r) for r in rings))
            self.grid(np.stack([np.broadcast_to(pos[0].mean(0),pos[0].shape),pos[0]]),cap or material,
                      lum=.57,closed=True)
            start=8 if cap else 0
            if cap:
                banded_panels(self,np.asarray(pos[:start+1]),cap,np.array(lum[:start+1]),repeat=2)
                self.tube(pos[start][:-1],.0042,cap,5,closed=True)
            end=len(pos)-4 if lining else len(pos)-1
            banded_panels(self,np.asarray(pos[start:end+1]),material,np.array(lum[start:end+1]),repeat=2)
            if lining:
                banded_panels(self,np.asarray(pos[end:]),lining,np.array(lum[end:]),repeat=3)
                self.tube(pos[end][:-1],.0024,cuff,5,closed=True)
            cuff_y=rings[-1][0]
            cuff_r=rings[-1][1]
            spec=[(-.062,.003,.75),(-.04,.008,1.12),(.000,.007,.90),(.03,.006,1.),
                  (.058,.005,1.11),(.066,-.002,.8),(.05,-.014,.4)]
            pos,lum=zip(*(path(cuff_y+dt,cuff_r+dr,br) for dt,dr,br in spec))
            banded_panels(self,np.array(pos),cuff,np.array(lum),repeat=4)
            for r in [1,4]:
                self.tube(pos[r][:-1],.0021,cuff,4,closed=True)

    def greaves(self,side,*,leggings=False,high=False,leather=SOOT,trim=EDGE):
        p,k,a=[self.b[j+'_'+side] for j in ('thigh','calf','foot')]
        bone='calf_'+side
        length=norm(k-a)
        if leggings:
            with self.frame(a,basis(k-a,Z),bone=bone):
                self.turn([(.018,.045),(.060,.054),(.13,.057),(.18,.071),(.25,.081),(.31,.08),(.36,.068),
                         (.389,.061),(length,.054),(length+.018,.045),(length+.03,.018)],'quilt:4a3c32',20)
            with self.frame(k,basis(p-k,Z),bone='thigh_'+side):
                self.turn([(-.05,0),(-.03,.046),(0,.055),(.043,.053),(.079,.044),(.107,.037),
                        (.132,.022),(.158,.010),(.163,0)],'quilt:564436',20)
        y0=.025
        extent=length-(.040 if high else .065)
        with self.frame(a,basis(k-a,Z),bone=bone):
            self.turn([(y0,.05,.62),(.045,.056),(.065,.055),(.104,.059),(.124,.066),
                    (.171,.073),(.22,.081),(.266,.085),(.30,.085),(extent-.017,.078),
                    (extent-.006,.079),(extent,.074),(extent-.001,.062)],leather,18)
            for y,rad in ((.056,.059),(.11,.065),(extent-.015,.081)):
                self.band(y,rad,.017,trim,16)
            if not high:
                t=np.linspace(.0,1.,52)
                y=.078+(extent-.10)*t
                radius=np.interp(y,[.078,.104,.124,.171,.22,.266,.30,extent],[.06,.064,.069,.076,.085,.089,.089,.080])
                for sign in (1,-1):
                    angle=t*TAU*3*sign
                    p=vec(radius*np.sin(angle),y,radius*np.cos(angle))
                    self.tube(p,.0044,trim,5)
            else:
                self.band(extent-.029,.083,.019,trim,18)
                for k in (-1.,1.):
                    self.tube([[k*.027,.086,.053],[k*.035,.19,.071],[k*.038,.27,.077],[k*.035,extent-.03,.073]],
                              .0036,trim,5)

    def bracer(self,side,*,leather=BELT,metal=COPPER):
        e,h=[self.b[j+'_'+side] for j in ('lowerarm','hand')]
        with self.frame(h,basis(e-h,Z),bone='lowerarm_'+side):
            self.turn([(.022,.035),(.024,.042),(.034,.044),(.124,.057),(.149,.062),(.164,.063),
                       (.169,.061),(.169,.05)],leather,16)
            for y,rad in [(.034,.045),(.149,.064)]:
                self.band(y,rad,.012,metal,16)
            for a in (-.60,.60):
                with self.frame(rot=ry(90*a)):
                    self.tube([[0,.03,.044],[0,.122,.058],[0,.148,.063]],.0023,EDGE,5)
                    self.pearl([0,.125,.059],.004,GOLD,5,4)

    def finish(self):
        if self.kind in TRIM:
            name,threshold=TRIM[self.kind]
            script='// Preserve shoes and remove the replaced upper accessories.\n'
            script+=f'export function discard(name,x,y,z) {{ return name === "{name}" && y > {threshold}; }}\n'
            save_bytes(OUT/self.kind/'filter.mjs',script.encode())
        result=self.save(OUT/self.kind/'dress.glb',self.rig)
        update_outfit(self.kind,dict(hide=HIDE.get(self.kind,[]),tints=self.tints))
        print(self.kind,result,flush=True)
