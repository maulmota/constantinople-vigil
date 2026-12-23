"""Offline model construction in Y-up metres.

Revolved profiles describe turned parts and embossed work. Lofted grids are
used for forged blades and layered clothing. Rivets, stitches and setting rims
are part of the mesh and remain visible at grazing angles.
"""
from dataclasses import dataclass
from contextlib import contextmanager
import numpy as np
from rigio import *
from surfaces import material, color, tile_uv

@dataclass
class Section:
    p:np.ndarray
    n:np.ndarray
    uv:np.ndarray
    c:np.ndarray
    f:np.ndarray
    binding:object

def normals(p,f):
    a,b,c=p[f.T]
    n=np.cross(b-a,c-a)
    length=norm(n)
    f=f[length>1e-11]
    n=n[length>1e-11]
    nn=np.zeros_like(p)
    for col in f.T:
        np.add.at(nn,col,n)
    unused=norm(nn)<1e-12
    nn[unused]=Y
    return unit(nn), f

def grid_faces(ny,nx):
    m=np.arange(ny*nx).reshape(ny,nx)
    a=m[:-1,:-1].reshape(-1)
    return np.concatenate([vec(a,a+1,a+nx),vec(a+1,a+nx+1,a+nx)])

class Forge:
    def __init__(self, small=False):
        self.data=[]
        self.M=I
        self.o=O
        self.binding=None
        self.small=small
        self.wear=1.

    @contextmanager
    def frame(self, pos=O, rot=I, scale=1., bone=None, wear=1.):
        old=self.o,self.M,self.binding,self.wear
        self.o=self.o+self.M@np.asarray(pos)
        self.M=self.M@np.asarray(rot)*np.asarray(scale)
        self.wear=self.wear*wear
        if bone is not None:
            self.binding=bone
        try:
            yield self
        finally:
            self.o,self.M,self.binding,self.wear=old

    def add(self,p,uv,f,mat,lum=1.,seam=None,normal=None):
        p=np.asarray(p,float).reshape(-1,3)
        uv=np.broadcast_to(np.asarray(uv,float),(len(p),2)).copy()
        f=np.asarray(f).reshape(-1,3)
        if np.linalg.det(self.M)<0:
            f=f[:,::-1]
        xyz=p@self.M.T+self.o
        n,f=normals(xyz,f)
        if normal is not None:
            n=unit(np.asarray(normal).reshape(-1,3)@np.linalg.inv(self.M))
        if seam:
            first,last=seam
            both=n[first]+n[last]
            n[first]=n[last]=np.where((norm(both)>1e-9)[:,None],unit(both),n[first])
        colors=color(mat)[None,:]*np.asarray(lum).reshape(-1,1)*self.wear
        c=np.broadcast_to(colors,(len(p),3)).copy()
        self.data.append(Section(xyz,n,tile_uv(mat,uv,self.small),c,f,self.binding))

    def grid(self,p,mat,lum=1.,*,uv=None,reverse=False,closed=False,normal=None):
        arr=np.array(p,float)
        ny,nx=arr.shape[:2]
        f=grid_faces(ny,nx)
        if reverse:
            f=f[:,::-1]
        if uv is None:
            u,v=np.meshgrid(np.linspace(0,1,nx),np.linspace(1,0,ny))
            uv=np.stack([u,v],-1)
        seam=None
        if closed:
            idx=np.arange(ny)*nx
            seam=(idx,idx+nx-1)
        self.add(arr,uv.reshape(-1,2),f,mat,np.broadcast_to(lum,(ny,nx)),seam,normal)

    def turn(self,profile,mat,segments=14,*,oval=(1.,1.),start=0,end=TAU,reverse=False,flute=None,lum=1.,cap=False):
        """Profile vertices (height along +Y, radius[, shade]); order bottom to top."""
        spec=list(profile)
        if cap:
            if spec[0][1]>1e-6:
                spec.insert(0,(spec[0][0],0.,.72))
            if spec[-1][1]>1e-6:
                spec.append((spec[-1][0],0.,.81))
        a=np.linspace(start,end,segments+1)
        h=np.array([q[0] for q in spec])[:,None]
        radius=np.array([q[1] for q in spec])[:,None]
        value=np.array([q[2] if len(q)>2 else 1. for q in spec])[:,None]
        if flute is not None:
            radius=radius*flute(h,a)
        x,z=radius*np.sin(a)*oval[0],radius*np.cos(a)*oval[1]
        p=vec(x,h,z)
        uv=np.stack(np.broadcast_arrays(a[None,:]/TAU,1-(h-h.min())/max(np.ptp(h),1e-8)),-1)
        if start!=0 or end!=TAU:
            uv[...,0]=(a-start)/(end-start)
        self.grid(p,mat,value*lum,closed=(end-start==TAU),uv=uv,reverse=reverse)

    def flat_end(self,y,radius,mat,segments=14,*,oval=(1.,1.),bottom=False):
        """Planar closure with one welded centre and non-degenerate UVs."""
        a=np.arange(segments)*TAU/segments
        uv=np.vstack(([.5,.5],vec(np.sin(a),np.zeros_like(a),np.cos(a))[:,[0,2]]*.5+.5))
        p=vec((uv[:,0]-.5)*2.*radius*oval[0],y,(uv[:,1]-.5)*2.*radius*oval[1])
        ring=np.arange(1,segments+1)
        f=np.stack([np.zeros_like(ring),ring,np.roll(ring,-1)],axis=1)
        self.add(p,uv,f[:,::-1] if bottom else f,mat)

    def tube(self,points,radius,mat,steps=7,*,closed=False,cap=True,lum=1.):
        """Parallel transport along a path keeps filigree cross-sections untwisted."""
        p=np.asarray(points,float)
        radii=np.broadcast_to(radius,(len(p),)).copy()
        lum=np.broadcast_to(lum,(len(p),)).copy()
        if closed:
            p=np.vstack([p,p[0]])
            radii=np.r_[radii,radii[0]]
            lum=np.r_[lum,lum[0]]
        dp=unit(np.diff(p,axis=0))
        tangents=unit(np.vstack([dp[0],dp[:-1]+dp[1:],dp[-1]]))
        if closed:
            tangents[0]=tangents[-1]=unit(dp[0]+dp[-1])
        side=np.zeros_like(tangents)
        axis=np.eye(3)[np.argmin(abs(tangents[0]))]
        side[0]=unit(np.cross(tangents[0],axis))
        for i,t in enumerate(tangents[1:],1):
            side[i]=unit(side[i-1]-t*np.dot(side[i-1],t))
        if closed:
            side[-1]=side[0]
        front=np.cross(side,tangents)
        theta=np.linspace(0,TAU,steps+1)[None,:,None]
        rings=p[:,None,:]+radii[:,None,None]*(np.sin(theta)*side[:,None,:]+np.cos(theta)*front[:,None,:])
        if cap and not closed:
            rings=np.concatenate([np.broadcast_to(p[0],(1,steps+1,3)),rings,np.broadcast_to(p[-1],(1,steps+1,3))])
            lum=np.r_[lum[0]*.76,lum,lum[-1]*.76]
        self.grid(rings,mat,lum[:,None],closed=True)

    def pearl(self,origin,size,mat,segments=10,rings=6,rotation=I):
        with self.frame(origin,rotation,np.broadcast_to(size,(3,))):
            lat=np.linspace(-np.pi/2,np.pi/2,rings+1)[:,None]
            lon=np.linspace(0,TAU,segments+1)
            p=vec(np.cos(lat)*np.sin(lon),np.sin(lat),np.cos(lat)*np.cos(lon))
            self.grid(p,mat,closed=True,normal=p)

    def wire(self,y,radius,thickness,mat,segments=16,steps=6,oval=(1.,1.)):
        a=np.linspace(0,TAU,segments,endpoint=False)
        self.tube(vec(radius*np.sin(a)*oval[0],y,radius*np.cos(a)*oval[1]),thickness,mat,steps,closed=True)

    def band(self,y,radius,width,mat,segments=14,oval=(1.,1.),bevel=.0015,lum=1.):
        d=width/2
        b=min(.45*d,bevel,.22*radius)
        self.turn([(y-d,radius-b,.66),(y-d+b,radius,1.17),(y+d-b,radius,1.0),(y+d,radius-b,1.22)],
                  mat,segments,oval=oval,lum=lum)

    def studs(self,y,radius,size,count,mat,phase=0,segments=7,rings=4,depth=.55):
        for i in range(count):
            with self.frame(rot=ry(phase+i*360/count)):
                self.pearl([0,y,radius],[size,size,size*depth],mat,segments,rings)

    def braid(self,y0,y1,radius,turns,thread,mat,steps=5,oval=(1.,1.),phase=0):
        t=np.linspace(0.,1.,int(abs(turns)*14)+1)
        a=t*turns*TAU+phase
        self.tube(vec(radius*np.sin(a)*oval[0],y0+(y1-y0)*t,radius*np.cos(a)*oval[1]),thread,mat,steps)

    def grip(self,y0,y1,radius,leather="hide",thread="rope",turns=11):
        self.turn([(y0,radius*.85),(y0+.005,radius),(y1-.005,radius),(y1,radius*.85)],leather,14)
        self.braid(y0+.004,y1-.004,radius*.987,turns,.0009,thread,4)
        for y in [y0,y1]:
            self.band(y,radius+.0015,.008,"bronze")

    def collect(self):
        p=[];n=[];uv=[];c=[];f=[];start=0
        for part in self.data:
            p.append(part.p);n.append(part.n);uv.append(part.uv);c.append(part.c)
            f.append(part.f+start)
            start+=len(part.p)
        return tuple(np.concatenate(arr) for arr in (p,n,uv,c,f))

    def save(self,path,source=None):
        writer=Writer(source)
        weights=None
        joints=None
        if source is not None:
            j=[];w=[]
            for part in self.data:
                if callable(part.binding):
                    ii,ww=part.binding(part.p)
                else:
                    assert isinstance(part.binding,str),part.binding
                    ii=np.zeros((len(part.p),4),int)
                    ww=np.zeros_like(ii,float)
                    ii[:,0]=source.joints.index(part.binding)
                    ww[:,0]=1.
                j.append(ii);w.append(ww)
            joints,weights=np.concatenate(j),np.concatenate(w)
        writer.mesh(path.stem,material(writer,self.small),*self.collect(),joints,weights)
        size=writer.save(path)
        return writer.tris,size
