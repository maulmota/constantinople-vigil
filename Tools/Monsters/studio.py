"""Vigil monster workshop. Geometry, local skinned motion, material maps and binary glTF.

Place all vertices and bones in metres, +Y up, +Z forward. Bones have identity
bind rotations. Pose functions add rotation in degrees and offsets in metres.
Nothing in this module is linked into the packaged game.
"""
import io
import json
import struct
from pathlib import Path
from math import pi, tau, sin, cos, sqrt, atan2, exp
import numpy as np
from PIL import Image
from scipy.spatial.transform import Rotation
from scipy.interpolate import PchipInterpolator

ROOT = Path(__file__).resolve().parent
OUT = ROOT / 'Models'


def linear(hexcode):
    if not isinstance(hexcode, str):
        return np.array(hexcode, float)
    c = np.frombuffer(bytes.fromhex(hexcode.removeprefix('#')), 'u1') / 255.
    return np.where(c > .04045, ((c+.055)/1.055)**2.4, c/12.92)


def mix(a, b, t):
    return np.asarray(a) * (1-t) + np.asarray(b) * t


def saturate(x):
    return np.clip(x, 0, 1)


def smooth(x):
    x = saturate(x)
    return x*x*(3-2*x)


def easy(x):
    x = min(1., max(0., x))
    return x*x*(3-2*x)


def pulse(t, peak, rise, fall):
    return easy(1+(t-peak)/rise) if t < peak else easy(1-(t-peak)/fall)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1.e-12)


def vec(x, y, z):
    return np.stack(np.broadcast_arrays(x, y, z), axis=-1)


def rot(x=0., y=0., z=0.):
    return Rotation.from_euler('xyz', [x,y,z], degrees=True).as_matrix()


def grid(n, h):
    return np.meshgrid(np.linspace(0, 1, n+1), np.linspace(0, 1, h+1))


def blend(a,b,t):
    return {a:1-saturate(t), b:saturate(t)}


def curve(points, n):
    p = np.asarray(points)
    return PchipInterpolator(np.linspace(0., 1., len(p)), p, axis=0)(np.linspace(0., 1., n))


def noise(rng, size, scale):
    """Periodic smooth value noise. No source pixels or lighting are baked in."""
    table = rng.normal(size=(scale,scale)).astype('f4')
    from scipy.ndimage import map_coordinates
    uv = np.indices((size,size),dtype='f4') * (scale/size)
    return map_coordinates(table,uv,order=3,mode='grid-wrap')


def inclusions(rng,size):
    """Tabular crystals with clipped corners and irregular long axes."""
    stones=np.zeros((size,size),dtype='f4')
    for count,base,pale in ((185,3.91,.75),(1070,1.96,.86),(3300,.94,.61)):
        for _ in range(count):
            px,py=rng.uniform(0,size,2)
            angle=rng.uniform(0,pi)
            length=rng.uniform(.52,1.55)*base
            width=length*rng.uniform(.24,.74)
            half=int(length+2)
            ii=np.arange(-half,half+1)
            x=ii[None,:]-(px%1);y=ii[:,None]-(py%1)
            u=(x*cos(angle)+y*sin(angle))/length
            v=(y*cos(angle)-x*sin(angle))/width
            bevel=rng.uniform(.12,.78)
            slab=np.maximum(abs(v+.137*u),abs(u-.14*v))
            slab=np.maximum(slab,np.maximum(u+v,-.9*u-v)/(2.-bevel))
            mask=saturate(.54+(1-slab)*width)*pale*rng.uniform(.46,1.08)
            index=np.ix_((ii+int(py))%size,(ii+int(px))%size)
            stones[index]=np.maximum(stones[index],mask)
    return stones


def surface(style):
    """Tileable procedural mineral grain, pitting, weathering, veins and patina."""
    size = 512
    rng = np.random.default_rng(1187)
    x,y = np.meshgrid(np.arange(size,dtype='f4')/size,np.arange(size,dtype='f4')/size)
    a,b,c,d,e = [noise(rng,size,f) for f in (4,10,32,77,173)]
    fine = rng.normal(size=(size,size)).astype('f4')
    rock = .45*a+.23*b+.12*c+.08*d+.06*e+.04*fine
    rough = np.full_like(rock,.8)
    if style in ('porphyry','cleavage','cameo'):
        # The colour is in the texture, not the whole material tint. Pale
        # crystal faces can stay light even against the purple groundmass.
        g=inclusions(rng,size)
        rich=saturate(.18+.23*b+.21*e+.08*d)
        grain=.052*rock+.022*e+.014*fine-.081*saturate(c-d-1.25)
        matrix=grain[...,None]+[.376,.197,.359]+rich[...,None]*[.102,.047,-.071]
        crystal=(.913+.058*e+.033*fine)[...,None]*[1.,.952,.933]
        if style=='cleavage':
            matrix+=(.093+.046*d+.055*fine)[...,None]
            rough=.92+.073*c+.058*d+.062*e
            height=.31*c+.31*d+.26*e+.22*fine+.19*g
        else:
            # A lap-polished surface has quiet normals and clean, moving
            # specular highlights. Tiny defects are limited to inclusions.
            if style=='cameo':
                # Select a quieter piece of stone for the face and hands.
                g*=.34
                matrix=matrix*.78+[.114,.082,.088]
            rough=.76+.052*c+.036*e+.017*fine-.096*g
            height=.095*c+.054*d+.039*e+.019*fine+.042*g
        albedo=mix(matrix,crystal,g[...,None])
    elif style=='marble':
        q = np.sin(tau*(x*2-y+.18*a+.064*b+.022*c+.009*d))
        veins = np.exp(-abs(q)*18)*saturate(.46+.5*c)
        honey = np.exp(-abs(q)*3)*.08
        albedo = (.905+.056*rock+.02*d+.011*fine-.22*veins)[...,None]-honey[...,None]*[.3,.6,.85]
        rough = .86+.06*d-.06*a+.025*fine
        height = .09*b+.07*c+.065*d+.028*e+.023*fine+.04*veins
    elif style in ('gold','bronze','iron'):
        scratch = np.minimum(1,np.exp(-np.abs(c+.24*d+.035*e)*50)*saturate(a-.6))
        pits = saturate(e*.8+fine*.36+.45*rock-1.25)
        metal = .83+.12*a+.07*b+.075*c+.07*d+.045*e+.036*fine-.32*pits-.27*scratch
        patina = saturate(.26+.25*a+.31*b+.17*c+.09*d+.16*e- .42)
        ox = .93 if style=='bronze' else (.6 if style=='iron' else .3)
        albedo = metal[...,None]*[1,1,1]+(ox*patina)[...,None]*[-.64,.04,.45]
        rough = .73+.12*a+.1*d+.06*e+.04*fine+.22*pits+.15*patina
        height = .18*b+.12*c+.18*d+.14*e+.06*fine-.43*pits+.21*scratch
    elif style=='glass':
        albedo = (.885+.08*c+.05*d+.02*fine)[...,None]*[1,1,1]
        rough = .65+.09*c+.025*d
        height = .38*b+.31*c+.09*d+.022*e
    else:
        raise ValueError(style)
    # Tangent space. The actor importer flips green once for UE.
    dx = np.roll(height,-1,axis=1)-np.roll(height,1,axis=1)
    dy = np.roll(height,-1,axis=0)-np.roll(height,1,axis=0)
    normal = .5+.5*unit(vec(-dx,dy,np.ones_like(dx)))
    orm = vec(np.minimum(.98,.95+.08*height),rough,np.ones_like(dx))
    return tuple(np.uint8(np.round(255*saturate(y))) for y in (albedo,orm,normal))


class Sculpture:
    def __init__(self, name, height):
        self.name, self.height = name, height
        self.bones, self.pivots, self.parents, self.sockets = {}, {}, {}, {}
        self.parts, self.materials, self.textures = {}, {}, {}
        self.actions = []
        self.rng=np.random.default_rng(162)
        self.bone('root',None,[0,0,0])

    def bone(self,name,parent,point):
        assert name not in self.bones and (not parent or parent in self.bones)
        self.bones[name] = len(self.bones)
        self.parents[name] = parent
        self.pivots[name] = np.asarray(point,float)
        return name

    def socket(self,name,bone,offset=(0,0,0)):
        self.sockets[name] = dict(bone=bone,offset=list(offset))

    def material(self,name,rgb,metal=0.,rough=.6,style=None,glow=None,double=False):
        params = dict(name=name, pbrMetallicRoughness=dict(baseColorFactor=[*linear(rgb).tolist(),1],
                      metallicFactor=metal,roughnessFactor=rough), doubleSided=double)
        if style:
            if style not in self.textures:
                self.textures[style] = surface(style)
            baseindex = 3*list(self.textures).index(style)
            p = params['pbrMetallicRoughness']
            p.update(baseColorTexture=dict(index=baseindex),metallicRoughnessTexture=dict(index=baseindex+1))
            params['normalTexture'] = dict(index=baseindex+2,scale={'porphyry':.16,'marble':.25,'gold':.28}.get(style,.45))
            params['occlusionTexture'] = dict(index=baseindex+1,strength=.6)
        if glow is not None:
            rgb,force = glow
            params['emissiveFactor'] = linear(rgb).tolist()
            params['extensions'] = {'KHR_materials_emissive_strength':{'emissiveStrength':force}}
        self.materials[name] = params
        self.parts[name] = []
        return name

    def mesh(self,material,points,faces,binding,tint=1.,uv=None,wrap=False,reverse=False,normals=None):
        points = np.asarray(points,dtype='f4')
        shape = points.shape[:-1]
        p = points.reshape(-1,3)
        f = np.asarray(faces,dtype=np.int32).reshape(-1,3)
        if reverse: f = f[:,::-1]
        face_n = np.cross(p[f[:,1]]-p[f[:,0]],p[f[:,2]]-p[f[:,0]])
        ok = np.linalg.norm(face_n,axis=1) > 1e-11
        f = f[ok]; face_n = face_n[ok]
        if not len(f): return
        if normals is None:
            normals = np.zeros_like(p)
            for i in range(3): np.add.at(normals,f[:,i],face_n)
            if wrap:
                g = normals.reshape(*shape,3)
                g[:,0] = g[:,-1] = g[:,0]+g[:,-1]
            normals = unit(normals)
        else:
            normals = np.asarray(normals).reshape(-1,3)
        c = np.asarray(tint)
        if c.ndim and (c.shape==shape or c.shape==shape[:1]+(1,) or
                       (c.ndim==len(shape) and c.shape[-1] != 3)): c=c[...,None]
        col = np.broadcast_to(c,tuple(shape)+(3,)).reshape(-1,3)
        if uv is None: uv = np.stack((p[:,0]+.45*p[:,2],p[:,1]-.31*p[:,2]),axis=-1)
        else: uv = np.broadcast_to(uv,tuple(shape)+(2,)).reshape(-1,2)
        if isinstance(binding,str): binding = {binding: 1.}
        assert 1 <= len(binding) <= 4
        joints = np.zeros((len(p),4),dtype=np.uint8)
        weights = np.zeros((len(p),4),dtype=np.float32)
        for i,(joint,value) in enumerate(binding.items()):
            joints[:,i] = self.bones[joint]
            weights[:,i] = np.broadcast_to(value,shape).ravel()
        assert np.all(np.abs(weights.sum(axis=1)-1)<1.e-5), binding.keys()
        self.parts[material].append((p,normals,uv,np.clip(col,0,1),joints,weights,f))

    def net(self,material,p,binding,shade=1.,uv=None,reverse=False,wrap=True):
        rows,cols = p.shape[:2]
        a = np.arange(rows*cols).reshape(rows,cols)[:-1,:-1].ravel()
        tris = np.stack((a,a+1,a+cols+1,a,a+cols+1,a+cols),axis=1)
        if uv is None:
            x,y=grid(cols-1,rows-1)
            uv = np.stack((x,1-y),axis=-1)
        self.mesh(material,p,tris,binding,shade,uv,wrap,reverse)

    def oval(self,m,loc,r,b,n=12,h=8,shade=1.,rotation=None):
        u,v=grid(n,h)
        rise = (v-.5)*pi
        rings = np.cos(rise)
        p=vec(rings*np.sin(tau*u),np.sin(rise),rings*np.cos(tau*u))*r
        if rotation is not None:p=p@rotation.T
        self.net(m,p+loc,b,shade,uv=np.stack((u,1-v),-1))

    def sweep(self,m,path,r,b,shade=1.,n=8,r2=None,axis=None,uvscale=(.3,1.0),cap=False):
        """Parallel-transported round or elliptical section along an open or closed curve."""
        path=np.asarray(path,dtype=float)
        closed = len(path)>3 and np.linalg.norm(path[0]-path[-1])<1.e-8
        tangent = np.gradient(path,axis=0)
        if closed: tangent[0]=tangent[-1]=path[1]-path[-2]
        tangent = unit(tangent)
        east=np.zeros_like(path)
        if axis is None: axis=np.eye(3)[np.argmin(np.abs(tangent[0]))]
        v=np.asarray(axis,float)
        for i,t in enumerate(tangent):
            d = v - t*np.dot(t,v)
            if np.linalg.norm(d)<1e-6:
                v = np.eye(3)[np.argmin(np.abs(t))]
                d = v-t*np.dot(t,v)
            east[i]=v=unit(d)
        if closed: east[-1]=east[0]
        front = np.cross(east,tangent)
        if r2 is None:r2=r
        r=np.broadcast_to(r,(len(path),))
        r2=np.broadcast_to(r2,(len(path),))
        theta = np.linspace(0,tau,n+1)[None,:]
        offsets = np.sin(theta)[...,None]*(east*r[:,None])[:,None]+np.cos(theta)[...,None]*(front*r2[:,None])[:,None]
        p = path[:,None]+offsets
        arc=np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
        uv=np.stack(np.broadcast_arrays(theta*uvscale[0]/tau,1-arc[:,None]*uvscale[1]),-1)
        self.net(m,p,b,shade,uv)
        if cap:
            for index in (0,-1):
                q = np.concatenate((p[index,:-1],path[index,None]))
                f = np.stack((np.arange(n),np.arange(1,n+1)%n,np.full(n,n)),axis=1)
                if index == 0:f=f[:,::-1]
                bones = b if isinstance(b,str) else {k:np.broadcast_to(w,(len(path),1))[index,0] for k,w in b.items()}
                self.mesh(m,q,f,bones,float(np.asarray(shade).mean()))

    def ring(self,m,center,rx,rz,r,b,n=32,sides=6,shade=1.,rotation=None):
        a=np.linspace(0,tau,n+1)
        p=vec(np.sin(a)*rx,np.zeros_like(a),np.cos(a)*rz)
        if rotation is not None:p=p@rotation.T
        self.sweep(m,p+center,r,b,shade,sides)

    def lathe(self,m,profile,b,n=24,shade=1.,loc=(0,0,0),rotation=None,uvscale=(1,1)):
        """Profile rows [y, rx, rz?, z_offset?, x_offset?] in climbing order."""
        p=np.asarray(profile,float)
        a=np.linspace(0,tau,n+1)[None,:]
        x=np.sin(a)*p[:,1,None]; z=np.cos(a)*p[:,1 if p.shape[1]<3 else 2,None]
        if p.shape[1]>=4:z+=p[:,3,None]
        if p.shape[1]>=5:x+=p[:,4,None]
        pos=vec(x,p[:,0,None],z)
        if rotation is not None:pos=pos@rotation.T
        self.net(m,pos+loc,b,shade,np.stack(np.broadcast_arrays(a*uvscale[0]/tau,1-p[:,0,None]*uvscale[1]),-1))

    def clip(self,name,duration,pose,loop=False,contact=None,active=None,speed=None,fps=30):
        times = np.linspace(0,duration,round(duration*fps)+1)
        frames = [pose(float(t),float(t/duration)) for t in times]
        mark = dict(duration=round(duration,6),loop=loop)
        if contact is not None:
            mark.update(contact=round(contact,6),activeEnd=round(contact+active,6))
        if speed is not None:
            mark.update(speed=speed,travel=[0,round(duration*speed,6)])
        tracks = []
        for name_b in self.bones:
            values = [frame.get(name_b, (0,0,0)) for frame in frames]
            xyz = np.asarray([v[:3] for v in values])
            if np.max(np.abs(xyz))>1.e-6:
                q = Rotation.from_euler('xyz',xyz,degrees=True).as_quat()
                for i in range(1,len(q)):
                    if q[i]@q[i-1]<0:q[i]*=-1
                tracks.append((name_b,'rotation',q))
            offsets = np.asarray([v[3:6] if len(v)>=6 else (0.,0.,0.) for v in values])
            if np.max(np.abs(offsets))>1.e-6:
                local = self.pivots[name_b]-self.pivots.get(self.parents[name_b],0)
                tracks.append((name_b,'translation',offsets+local))
            if any(len(v)>6 for v in values):
                scales = np.asarray([v[6:9] if len(v)>6 else (1.,1.,1.) for v in values])
                tracks.append((name_b,'scale',scales))
        assert tracks, name
        assert all(all(k in self.bones for k in f) for f in frames), name
        self.actions.append((name,mark,times,tracks))

    def save(self):
        root = OUT/self.name
        root.mkdir(exist_ok=True,parents=True)
        blob = bytearray()
        model = dict(asset={'version':'2.0','generator':'Vigil / Unremembered'},scene=0,
                     scenes=[{'nodes':[0,len(self.bones)]}],nodes=[],skins=[],meshes=[],animations=[],
                     accessors=[],bufferViews=[],materials=[],textures=[],images=[],
                     extensionsUsed=['KHR_materials_emissive_strength'])
        def view(data):
            i=len(model['bufferViews'])
            model['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=len(data)))
            blob.extend(data);blob.extend(b'\0'*(-len(blob)%4))
            return i
        def attr(x,dtype='<f4',bounds=False):
            a = np.ascontiguousarray(x,dtype=dtype).reshape(len(x),-1)
            assert np.isfinite(a).all()
            info = dict(bufferView=view(a.tobytes()),componentType={'<f4':5126,'u1':5121,'<u2':5123,'<u4':5125}[dtype],
                        count=len(a),type={1:'SCALAR',2:'VEC2',3:'VEC3',4:'VEC4',16:'MAT4'}[a.shape[1]])
            if bounds:info.update(min=a.min(axis=0).tolist(),max=a.max(axis=0).tolist())
            model['accessors'].append(info)
            return len(model['accessors'])-1
        for style,maps in self.textures.items():
            for suffix,arr in zip(('albedo','orm','normal'),maps):
                data=io.BytesIO()
                Image.fromarray(arr).save(data,format='PNG',compress_level=3)
                model['textures'].append(dict(source=len(model['images'])))
                model['images'].append(dict(name=style+'_'+suffix,bufferView=view(data.getvalue()),mimeType='image/png'))
        for key in self.bones:
            q = self.pivots[key]-self.pivots.get(self.parents[key],0)
            b = dict(name=key,translation=q.tolist())
            child = [index for name,index in self.bones.items() if self.parents[name]==key]
            if child:b['children']=child
            model['nodes'].append(b)
        model['nodes'].append(dict(name=self.name,mesh=0,skin=0))
        inverse = np.tile(np.eye(4),(len(self.bones),1,1))
        inverse[:,3,:3] = -np.asarray(list(self.pivots.values()))
        model['skins'].append(dict(name=self.name+'_rig',joints=list(self.bones.values()),
                              skeleton=0,inverseBindMatrices=attr(inverse)))
        tris = 0
        pieces=[]
        for m,group in self.parts.items():
            if not group:continue
            indices=[]
            total=0
            for a in group:
                indices.append(a[-1]+total);total+=len(a[0])
            f=np.concatenate(indices)
            live,idx=np.unique(f.ravel(),return_inverse=True)
            attrs=[np.concatenate(v)[live] for v in list(zip(*group))[:-1]]
            pos,nor,uv,col,ids,weights=attrs
            nor[np.linalg.norm(nor,axis=1)<.8]=[0,1,0]
            data = dict(POSITION=attr(pos,bounds=True),NORMAL=attr(unit(nor)),TEXCOORD_0=attr(uv),
                        COLOR_0=attr(col),JOINTS_0=attr(ids,'u1'),WEIGHTS_0=attr(weights))
            pieces.append(dict(attributes=data,indices=attr(idx,'<u2' if len(live)<65536 else '<u4'),material=len(model['materials'])))
            model['materials'].append(self.materials[m])
            tris += len(f)
        model['meshes'].append(dict(name=self.name+'_body',primitives=pieces))
        marks={}
        for label,mark,times,tracks in self.actions:
            marks[label]=mark
            a=dict(name=label,channels=[],samplers=[])
            timeattr=attr(times,bounds=True)
            for bone,path,data in tracks:
                a['channels'].append(dict(sampler=len(a['samplers']),target=dict(node=self.bones[bone],path=path)))
                a['samplers'].append(dict(input=timeattr,output=attr(data),interpolation='LINEAR'))
            model['animations'].append(a)
        model['buffers']=[dict(byteLength=len(blob))]
        desc=json.dumps(model,separators=(',',':')).encode()
        desc+=b' '*(-len(desc)%4)
        packet=struct.pack('<4sIIII',b'glTF',2,28+len(blob)+len(desc),len(desc),0x4e4f534a)+desc+struct.pack('<II',len(blob),0x004e4942)+blob
        tmp=root/'model.glb.tmp'
        tmp.write_bytes(packet);tmp.replace(root/'model.glb')
        manifest=dict(model='model.glb',height=self.height,clips=marks,sockets=self.sockets,triangles=tris)
        (root/'model.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf8')
        print(self.name,tris,'triangles,',len(self.bones),'joints,',len(marks),'clips,',len(pieces),'materials,',round(len(packet)/2**20,2),'MiB')
