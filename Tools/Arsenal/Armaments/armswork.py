"""Shared workshop for Martim, Eudokia and Thekla's additional weapon sets."""
from pathlib import Path
import sys
BASE = Path(__file__).resolve().parent
PROJECT = next(p for p in BASE.parents if (p/'Tools'/'Arsenal'/'rigio.py').is_file())
TOOLS=PROJECT/'Tools'/'Arsenal'
sys.path.insert(0,str(TOOLS))
from forge import Forge,material,grid_faces
from rigio import *
from weapons import grip,palm,handposes
from posing import Doll,body_skin,aim,mix,mix_rot,ramp,sample,timeline,smooth_keys,ARR,dots,angle,project
from choreography import pose,edit,Move
from scipy.interpolate import PchipInterpolator
from math import sin,cos,radians,pi,sqrt,asin,acos
import argparse
import toolwork

ATLAS=BASE/'Illumination' if BASE.parent==TOOLS else BASE.parent/'Illumination'
REGIONS=read(ATLAS/'atlas.json')['regions']
BUILD=TOOLS/'out' if BASE.parent==TOOLS else BASE/'out'
CHECK=BASE/'checks'
HELD={'mattock':'martim','crossbow':'toxotes','codex':'kandelaptes'}
KIT={weapon:base+'_'+weapon for weapon,base in HELD.items()}
def folder(set_name):return BUILD/KIT[set_name]
def prop_bone(name):return 'V_P_'+name
def vec3(*p):return np.array(p,float)
def grid(n,m):return np.meshgrid(np.linspace(0.,1.,n+1),np.linspace(0.,1.,m+1))
def path(q,n=16):
    p=np.array(q)
    length=np.r_[0.,np.cumsum(norm(np.diff(p,axis=0)))]
    return PchipInterpolator(length,p)(np.linspace(0,length[-1],n))

GOLD='brass:e1b154'
STEEL='brushed:797e84'
GUN='iron:505261'
OX='bronze:998069'
RIM='edge:dacdb3'
WAX='hide:503226'
RED='enamel:872e28'
BLUE='enamel:154479'
GREEN='enamel:205451'
AQUA='gem:4bbdbe'

def illumination(w):
    def tex(key):return w.tex('Vigil Illumination '+key,(ATLAS/(key+'.png')).read_bytes(),'image/png')
    orm=tex('orm')
    p=dict(baseColorFactor=[1,1,1,1],metallicFactor=1.,roughnessFactor=1.,
           baseColorTexture=tex('albedo'),metallicRoughnessTexture=orm)
    opts=dict(name='Vigil Illumination',pbrMetallicRoughness=p,normalTexture={**tex('normal'),'scale':.70},
              occlusionTexture=orm,doubleSided=True,emissiveFactor=[.65,.65,.65],emissiveTexture=tex('emissive'))
    return w.add('materials',opts)

class Fitting(Forge):
    def __init__(self,small=False,workshop=False):
        super().__init__(small)
        self.inlays=[]
        self.workshop=workshop
    def add(self,p,uv,f,mat,lum=1.,seam=None,normal=None):
        if self.workshop and mat.split(':')[0] in toolwork.ISLAND:
            key=mat.split(':')[0]
            tint='iron:ffffff' if key in ('olive_wood','hammered_steel') else mat
            super().add(p,uv,f,tint,lum,seam,normal)
            if key in ('wood','olive_wood'):uv=np.asarray(uv)[...,::-1]
            self.data[-1].uv=toolwork.coords(key,uv)
            return
        if mat not in REGIONS:return super().add(p,uv,f,mat,lum,seam,normal)
        super().add(p,uv,f,'iron:ffffff',lum,seam,normal)
        patch=self.data.pop()
        u0,v0,u1,v1=REGIONS[mat]['uv']
        if mat=='olive_wood':uv=np.asarray(uv)[...,::-1]
        patch.uv=np.array([u0,v0])+np.clip(np.broadcast_to(uv,(len(patch.p),2)),0,1)*[u1-u0,v1-v0]
        self.inlays.append(patch)
    def save(self,location):
        w=Writer()
        if self.data:
            mat=toolwork.finish(w) if self.workshop else material(w,self.small)
            w.mesh(location.stem,mat,*self.collect())
        if self.inlays:
            solids=self.data
            self.data=self.inlays
            try:w.mesh(location.stem+'_illumination',illumination(w),*self.collect())
            finally:self.data=solids
        assert w.tris>0
        n=w.save(location)
        return w.tris,n

    def nail(self,at,axis,rad=.006,m=GOLD,n=8):
        # A rolled lower rim, a narrow turned shoulder, and a dome. The
        # analytic normals meet continuously at the crown and across U=0.
        a=unit(axis)
        with self.frame(at,basis(a,Y if abs(a[1])<.92 else Z),scale=rad):
            n=max(n,10 if rad<.0053 else 12 if rad<.0065 else 14 if rad<.011 else 18 if rad<.017 else 22)
            if self.small:n=max(10,n-4)
            u=np.arange(n)*TAU/n
            contour=np.array([[-.27,.61,-.81,.45],[-.052,.955,-.42,.73],
                              [.028,.996,0.,1.13],[.211,.953,.539,.93],
                              [.444,.713,.87,1.08],[.573,.363,.976,1.01]])
            y,r,t,lit=contour.T[...,None]
            x,z=np.sin(u),np.cos(u)
            p=vec(r*x,y,r*z).reshape(-1,3)
            p=np.vstack([p,[0,.61,0]])
            k=np.sqrt(1.-t*t)
            normal=np.vstack([vec(k*x,t,k*z).reshape(-1,3),Y])
            seam=np.arange(n*len(y)).reshape(-1,n)
            ids=np.concatenate([seam,seam[:,:1]],axis=1).reshape(-1)
            rim=seam[-1]
            fan=np.stack([rim,np.roll(rim,-1),np.full(n,len(p)-1)],axis=-1)
            f=np.vstack([ids[grid_faces(len(y),n+1)],fan])
            uv=.5+p[:,[0,2]]*.475
            self.add(p,uv,f,m,np.r_[np.repeat(lit,n),1.045],normal=normal)
    def turn(self,profile,mat,segments=14,*,oval=(1.,1.),cap=False,**options):
        # Caps have planar UVs and independent normals at the rolled edge.
        rows=list(profile)
        if cap:
            for row,bottom in ((rows[0],True),(rows[-1],False)):
                if row[1]>1.e-6:
                    self.flat_end(row[0],row[1],mat,segments,oval=oval,bottom=bottom)
        if rows[0][1]==0. and rows[1][0]==rows[0][0]:
            rows.pop(0)
            self.flat_end(rows[0][0],rows[0][1],mat,segments,oval=oval,bottom=True)
        super().turn(rows,mat,segments,oval=oval,**options)
        # A radial flange can share its height with the previous ring.
        # Parameterize the final folded return by its actual surface length.
        if self.workshop and rows[-2][0]==rows[-1][0]:
            xyz=np.array([row[:2] for row in rows])
            t=np.r_[0.,np.cumsum(norm(np.diff(xyz,axis=0)))]
            u,v=np.meshgrid(np.linspace(0.,1.,segments+1),1.-t/t[-1])
            self.data[-1].uv=toolwork.coords(mat,np.column_stack([u.ravel(),v.ravel()]))
    def block(self,center,size,m,rot=I,chamfer=.0017):
        # Clipped corners produce a hard, planar glint on every axis.
        with self.frame(center,rot):
            x,y,z=np.array(size)*.5
            d=min(chamfer,.42*min(x,y,z))
            pts=np.array([[x-d,z],[x,z-d],[x,d-z],[x-d,-z],[d-x,-z],[-x,d-z],
                          [-x,z-d],[d-x,z],[x-d,z]])
            if self.workshop:
                # Exact orthogonal projection per side instead of stretching a
                # narrow strip of texture around the entire circumference.
                ring=np.array([[1.-d/x,1.-d/z],[1.,1.],[1.,1.],[1.-d/x,1.-d/z]])
                a=ring[:,None,:]*pts[None,:,:]
                q=vec(a[:,:,0],np.array([-y,d-y,y-d,y])[:,None],a[:,:,1])
                values=np.array([.73,1.033,.964,1.204])[:,None]
                for i in range(8):
                    side=q[:,i:i+2]
                    edge=unit(side[1,1]-side[1,0])
                    flat=np.cross(edge,Y)
                    n=unit(flat+np.array([-.734,0,0,.734])[:,None]*Y)
                    n=np.broadcast_to(n[:,None,:],side.shape)
                    sx=side@edge
                    sy=side[:,:,1]
                    # Shape-preserving islands. Large faces use most of the
                    # sheet, and tiny bevels borrow an appropriately small cut.
                    u,v=(sx,sy) if np.ptp(sx)>=np.ptp(sy) else (sy,sx)
                    scale=max(np.ptp(u),2*np.ptp(v),.036)
                    uv=np.stack([.5+(u-u.mean())/scale,.5-2.*(v-v.mean())/scale],-1)
                    self.grid(side,m,values,uv=uv,normal=n)
                for j,k in ((0,-1),(-1,1)):
                    cap=np.vstack([q[j,:-1],[0,y*k,0]])
                    order=np.arange(8)
                    f=np.stack([order,np.roll(order,-1),np.full(8,8)],axis=1)
                    a,b=cap[:,0],cap[:,2]
                    if z>x:a,b=b,a
                    uv=.5+np.stack([a,b*2.],-1)/max(np.ptp(a),2*np.ptp(b),.036)
                    self.add(cap,uv,f if k>0 else f[:,::-1],m,.974 if k<0 else 1.043)
                return
            v=np.array([.77,1.,.97,.74])
            g=np.array([1.-d/min(x,z),1.,1.,1.-d/min(x,z)])[:,None]
            self.grid(vec(pts[:,0]*g,np.array([-y,d-y,y-d,y])[:,None],pts[:,1]*g),m,v[:,None],closed=True)
            for s in (-1,1):
                p=vec(pts[:,0]*g[0,0],s*y,pts[:,1]*g[0,0])
                self.grid(np.stack((p,np.tile([0,s*y,0],(len(p),1)))),m,reverse=s<0)
    def rod(self,a,b,r,m,n=10):
        a,b=np.asarray(a,float),np.asarray(b,float)
        d=b-a
        with self.frame(a,basis(d,X if abs(unit(d)[0])<.93 else Z)):
            self.turn([(0,r),(norm(d),r)],m,n)
            self.flat_end(0.,r,m,n,bottom=True)
            self.flat_end(norm(d),r,m,n)
    def label(self,q,material,shading=1.,reverse=False,flip=False):
        v,u=q.shape[:2]
        a,b=grid(u-1,v-1)
        uv=np.stack((1.-a if flip else a,1.-b),-1)
        self.grid(q,material,shading,uv=uv,reverse=reverse)

class Bundle:
    def __init__(self,set_name,hand,orientation=I):
        self.name=set_name
        self.kind=k=HELD[set_name]
        self.folder=folder(set_name)
        self.parts={}
        self.spec=dict(primary=attachment('hand_'+hand,grip(k,hand),palm(k,hand)@orientation.T),
                     gripPose=dict(handposes()),sockets={})
        self.spec['sockets']={f'hand{s.upper()}':socket('hand_'+s,grip(k,s)) for s in ('r','l')}
        self.parts['primary']=Fitting(workshop=True)
    def component(self,key,offset=O,frame=I,parent='primary',*,small=True,**opt):
        assert key not in self.parts,key
        self.spec[key]=attachment(prop_bone(parent),offset,frame,**opt)
        self.parts[key]=Fitting(small)
        return self.parts[key]
    def tier(self,n,parent='primary'):
        return self.component('arm_'+str(n),parent=parent,slot=0,grade=n,atLeast=True)
    def anchor(self,name,offset,parent='primary'):
        self.spec['sockets'][name]=socket(prop_bone(parent),offset)
    def save(self):
        total=0
        for key,item in self.parts.items():
            count,n=item.save(self.folder/(key+'.glb'))
            total+=count
            print(f' {key:14} {count:6} tris {n//1024:6} KiB')
        write(self.folder/'grips.json',self.spec)
        print(self.name,len(self.parts),'prop joints',total,'triangles')

def equipment(set_name):
    src=__import__('fit_'+set_name)
    bundle=src.forge()
    bundle.save()
    return bundle

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('sets',nargs='*')
    opts=ap.parse_args()
    for weapon in opts.sets or HELD:equipment(weapon)
