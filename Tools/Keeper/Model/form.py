"""A static study, built directly in body metres. No skeleton, clips or game exports."""
from pathlib import Path
from math import sin,cos,radians,pi,tau,sqrt
import sys,json
import numpy as np
from scipy.interpolate import PchipInterpolator

BASE=Path(__file__).resolve().parent
ROOT=next(p for p in BASE.parents if (p/'Tools/Monsters/studio.py').is_file())
sys.path.insert(0,str(ROOT/'Tools/Monsters'))
import studio
from studio import vec,grid,curve,unit,rot,mix
sys.path.pop(0)
X,Y,Z=np.eye(3)
O=np.zeros(3)
O.setflags(write=False)
def v(*t):return np.array(t,float)
def frame(y,pole=Z):
    y=unit(y)
    if abs(y@pole)>.995:pole=X
    x=unit(np.cross(y,pole))
    return np.column_stack((x,y,np.cross(x,y)))
def distance(x):return np.linalg.norm(x,axis=-1)
def normal(y):return frame(y)
def profile(t,values):
    return PchipInterpolator(np.linspace(0,1,len(values)),values)(t)
def hinge(a,b,pole,d=.85,e=.827):
    l=distance(a-b)
    if not abs(d-e)<l<d+e:raise ValueError((a,b,l))
    n=(b-a)/l
    k=(d*d-e*e+l*l)/(2*l)
    return a+k*n+sqrt(d*d-k*k)*unit(pole-n*(n@pole))

HUB=v(0,7,1.6)
TIP=HUB-.402*Y
GRIP=v(-.525,3.982,1.6-sqrt(2.8**2-.525**2-2.616**2))
MOUNT=frame(TIP-GRIP)
POSES={
    'stoop':(v(-.945,1.516,.689),frame(v(-.353,.78,.477))),
    'reach':(GRIP,MOUNT),
    'oil':(v(-.92,1.14,.51),frame(v(-.10,sqrt(.95),.2))),
    'sweep':(v(-.25,1.22,.72),frame(v(0,-.4,sqrt(2.8**2-.4**2)),-Y)),
    'tamp':(v(-.25,1.65,.72),frame(v(0,-1.62,sqrt(2.8**2-1.62**2)),-Y))}
MARKS={'snuffGrip':0.,'snuffSupport':-.480,'snuffButt':-.760,'snuffRim':2.42,'snuffTip':2.8}
COLORS={
'wick':('17191F',.05,.83),'pitch':('0B0D10',.11,.68),'rope':('252530',.08,.68),
'weft':('343542',.19,.72),'burn':('362B2B',.08,.76),'selvedge':('514038',.54,.62),
'brass':('B87939',.91,.43),'rim':('F0C17C',.89,.34),'ash':('DCD4B8',.19,.72),
'iron':('423A34',.80,.56),'oil':('151823',.62,.153),'black':('040506',.18,.45),
'face':('182126',.54,.19),'salt':('5A666A',.62,.26),'soot':('15100E',.63,.58),
'bone':('AE916C',.56,.47),'leather':('332520',.11,.69),'amber':('EE772C',.32,.41,('FF7C21',1.94)),
'light':('FFF4DC',.05,.35,('FFF8CF',5.2)),'ember':('FFD392',.06,.35,('FFAE45',3.1)),
'glint':('E8F3FA',.13,.22,('FFFEE3',4.4)),'slate':('455468',.09,.47),
'arch':('6E8296',.07,.66),'shadow':('263646',.09,.65),'witness':('964432',.08,.72),
'ruby':('702311',.38,.21),'lumen':('BB4520',.1,.29,('F48C2B',3.2))}
class Clay(studio.Sculpture):
    """Static mesh sink for Sculpture.net, lathe and sweep and the standalone tool module."""
    def __init__(self,pose):
        self.pose=pose
        self.grip,self.orient=POSES[pose]
        self.parts={};self.materials={};self.textures={}
        self.pivots={'snuffer':O}
        self.tool=False
        self.tags={};self.marks={k:(self.grip+self.orient@Y*value).tolist() for k,value in MARKS.items()}
        for name,data in COLORS.items():
            self.material(name,*data[:3],glow=data[3] if len(data)>3 else None)
    def mesh(self,material,points,faces,binding=None,tint=1.,uv=None,wrap=False,reverse=False,normals=None):
        q=np.asarray(points,dtype=float).reshape(-1,3)
        if self.tool:q=q@self.orient.T+self.grip
        ix=np.array(faces,dtype=np.int32).reshape(-1,3)
        if reverse:ix=ix[:,::-1]
        a,b,c=q[ix].transpose(1,0,2)
        ix=ix[distance(np.cross(b-a,c-a))>1.e-11]
        if len(ix):
            self.parts[material].append((q,ix,binding if isinstance(binding,str) else 'body'))
    def tube(self,m,p,r,k='body',n=10,**kw):self.sweep(m,p,r,k,n=n,**kw)
    def ball(self,m,p,d,k='body',n=16,h=9,R=None):
        self.oval(m,p,[d]*3 if np.isscalar(d) else d,k,n,h,rotation=R)
    def stem(self,m,a,b,r,k='body',n=10):
        self.tube(m,[a,b],r,k,n,cap=True)
    def ringed(self,m,p,y,rx,w,k='body',n=20):
        self.ring(m,p,rx,rx,w,k,n,6,rotation=frame(y))
    def bell(self,m,p,y,section,k='body',n=20):
        self.lathe(m,section,k,n,loc=p,rotation=frame(y))
    def save_study(self):
        vals={}
        mats={}
        bounds=[]
        tris=0
        for name,items in self.parts.items():
            if not items:continue
            vs=[];fs=[];i=0
            for q,f,label in items:
                if label not in ('snuffer','lamp','witness','architecture'):bounds.append(q)
                vs.append(q);fs.append(f+i);i+=len(q);tris+=len(f)
            vals['p_'+name]=np.vstack(vs).astype('f4')
            vals['f_'+name]=np.vstack(fs).astype('i4')
            mats[name]=self.materials[name]
        b=np.concatenate(bounds)
        doc=dict(pose=self.pose,materials=mats,triangles=tris,markers=self.marks,tool=self.tags,
          body_bounds=[b.min(0).tolist(),b.max(0).tolist()],light_slit_m=self.gap)
        out=BASE/'Samples';out.mkdir(exist_ok=True)
        np.savez_compressed(out/(self.pose+'.npz'),**vals)
        (out/(self.pose+'.json')).write_text(json.dumps(doc,indent=2)+'\n')
        print(self.pose,tris,doc['body_bounds'],flush=True)
def staff(r):
    r.tool=True
    if (BASE.parent/'Snuffer/snuffer.py').is_file():
        sys.path.insert(0,str(BASE.parent/'Snuffer'))
        try:
            import snuffer
            supplied=snuffer.add(r,quick=True)
            for key,h in MARKS.items():assert distance(supplied[key]-h*Y)<1.e-6
        finally:sys.path.pop(0)
        r.tags['source']='Snuffer/snuffer.py'
    else:
        # Only a dimensioned stand-in for the separate metalwork study.
        k='snuffer'
        r.bell('iron',O,Y,[(-.76,0.),(-.716,.063),(-.67,.059),(-.61,.031),(.14,.032),(.2,.04),
                          (.25,.03),(1.98,.033),(2.04,.052),(2.071,.02)],k)
        r.bell('leather',O,Y,[(-.614,.032),(.138,.032)],k)
        for d in [-.62,-.586,.146,.204,1.54,1.962]:
            r.ringed('brass',Y*d,Y,.037,.009,k)
        for s in (-1,1):
            line=[v(s*x,y,0.) for y,x in [(1.97,.022),(2.106,.101),(2.183,.146),(2.36,.146),(2.51,.123)]]
            r.tube('iron',curve(line,14),.019,k,n=8,cap=True)
        r.bell('iron',O,Y,[(2.42,.239),(2.49,.223),(2.556,.166),(2.64,.128),(2.70,.084),(2.742,.041)],k)
        r.bell('ash',O,Y,[(2.42,.240),(2.462,.236)],k)
        r.bell('brass',O,Y,[(2.696,.084),(2.734,.053),(2.767,.025),(2.799,.007),(2.80,0)],k)
        r.tags['source']='Measured stand-in'
    r.tool=False
    r.tags['tool_basis']=r.orient.tolist()
    r.tags['length_m']=float(distance(r.grip-np.array(r.marks['snuffTip'])))
    r.tags['floor_m']=float(min(q[:,1].min() for g in r.parts.values() for q,_,_ in g))
    if r.pose=='reach':
        r.tags['snuff_error_m']=float(distance(TIP-r.marks['snuffTip']))
        assert r.tags['snuff_error_m']<1.e-9
