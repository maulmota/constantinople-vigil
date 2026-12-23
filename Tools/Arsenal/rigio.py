"""Small self-contained Vigil GLB I/O and model-space helpers.

Source GLBs in Actors/Decoded have already had meshopt compression removed.
No Blender add-ons or game runtime dependencies required.
"""

import copy
import hashlib
import json
import struct
from pathlib import Path
from functools import lru_cache
import numpy as np
from scipy.spatial.transform import Rotation

HERE = Path(__file__).resolve().parent
THREE = HERE.parents[2] / "Threejs"
MODELS = THREE / "public/models"
DECODED = HERE.parent / "Actors/Decoded"
OUT = HERE / "out"
QA = HERE / "checks"
SOURCES = dict(martim="martim", toxotes="toxotes", kandelaptes="kandelaptes",
               varangian="kandelaptes", spatharios="martim", melodos="toxotes", alchemist="martim")
NEW = tuple(SOURCES)[3:]
SCALE = dict(martim=1., toxotes=1., kandelaptes=1., varangian=1.10, spatharios=1.01, melodos=.97, alchemist=1.)
X, Y, Z = np.eye(3)
O = np.zeros(3)
I = np.eye(3)
TAU = np.pi*2

def norm(v):
    return np.linalg.norm(v, axis=-1)

def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(norm(v)[...,None], 1e-12)

def tr(m):
    return np.swapaxes(m, -1, -2)

def mv(m, x):
    return np.einsum("...ij,...j->...i", m, x)

def vec(x,y,z):
    return np.stack(np.broadcast_arrays(x,y,z), -1)

def mat(x,y,z):
    return np.stack(np.broadcast_arrays(x,y,z), -1)

def basis(y,z):
    y = unit(y)
    x = unit(np.cross(y,z))
    return mat(x,y,np.cross(x,y))

def r(axis, deg):
    return Rotation.from_rotvec(np.asarray(axis) * np.deg2rad(deg)[...,None]).as_matrix()

def rx(deg): return r(X,deg)
def ry(deg): return r(Y,deg)
def rz(deg): return r(Z,deg)

def qmat(q):
    return Rotation.from_quat(q).as_matrix()

def quat(m):
    return Rotation.from_matrix(m).as_quat()

def qtrack(m):
    q = quat(m)
    if len(q)>1:
        q[1:] *= np.cumprod(np.where((q[1:]*q[:-1]).sum(-1)<0, -1.,1.))[:,None]
    return q

def read(path):
    return json.loads(Path(path).read_text(encoding="utf-8-sig"))

def write(path, doc):
    save_bytes(path,(json.dumps(doc,indent=2,ensure_ascii=False,allow_nan=False)+"\n").encode("utf-8"))

def save_bytes(path, raw):
    path.parent.mkdir(parents=True,exist_ok=True)
    if path.exists() and path.read_bytes()==raw:
        return
    temp = path.with_suffix(path.suffix + ".new")
    temp.write_bytes(raw)
    temp.replace(path)

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def model_path(kind, file="model"):
    base = SOURCES[kind]
    if base=="martim":
        file = {"model":"martim","clips":"martim_clips","lod1":"martim_lod1"}.get(file,file)
    return DECODED/base/(file+".glb")

def manifest(kind):
    return read(MODELS/SOURCES[kind]/"model.json")

def outfit(kind):
    p = OUT/kind/"grips.json"
    return read(p) if p.exists() else {}

def update_outfit(kind, data):
    merged = outfit(kind)
    merged.update(data)
    write(OUT/kind/"grips.json",merged)

def attachment(bone, offset=O, rotation=I, scale=(1.,1.,1.), **more):
    return dict(bone=bone,offset=np.asarray(offset).round(8).tolist(),
                rotation=quat(rotation).round(8).tolist(),scale=np.broadcast_to(scale,(3,)).tolist(),**more)

def socket(bone, offset):
    return dict(bone=bone,offset=np.asarray(offset).round(8).tolist())

_TYPES = {5120:"i1",5121:"u1",5122:"<i2",5123:"<u2",5125:"<u4",5126:"<f4"}
_COMPS = {1:"SCALAR",2:"VEC2",3:"VEC3",4:"VEC4",16:"MAT4"}

class Reader:
    def __init__(self,path):
        self.path = Path(path)
        raw = self.path.read_bytes()
        magic, version, length, size, tag = struct.unpack_from("<4s4I",raw)
        assert magic==b"glTF" and version==2 and length==len(raw)
        self.doc = d = json.loads(raw[20:20+size])
        self.bin = memoryview(raw)[28+size:]
        self.nodes = d["nodes"]
        self.names = [n.get("name",f"node{i}") for i,n in enumerate(self.nodes)]
        self.parent = {self.names[j]:self.names[i] for i,n in enumerate(self.nodes) for j in n.get("children",[])}
        self.anims = {a["name"]:a for a in d.get("animations",[])}
        self.joints = []
        self.bind = {}
        self.local = {}
        if "skins" in d:
            skin = d["skins"][0]
            self.joints = [self.names[i] for i in skin["joints"]]
            for idx in skin["joints"]:
                node = self.nodes[idx]
                assert "matrix" not in node and "rotation" not in node and "scale" not in node
                name = self.names[idx]
                self.local[name] = t = np.array(node.get("translation",[0,0,0]),float)
                self.bind[name] = t + self.bind.get(self.parent.get(name),O)
            ibm = self.array(skin["inverseBindMatrices"]).reshape(-1,4,4)
            assert np.allclose(ibm[:,3,:3],-np.asarray(list(self.bind.values())),atol=1e-4)

    def array(self,i):
        a = self.doc["accessors"][i]
        v = self.doc["bufferViews"][a["bufferView"]]
        dtype = np.dtype(_TYPES[a["componentType"]])
        n = {v:k for k,v in _COMPS.items()}[a["type"]]
        size = dtype.itemsize
        offset = v.get("byteOffset",0)+a.get("byteOffset",0)
        raw = np.ndarray((a["count"],n),dtype=dtype,buffer=self.bin,offset=offset,
                         strides=(v.get("byteStride",size*n),size))
        if n==1:
            raw = raw[:,0]
        if a.get("normalized"):
            raw = np.maximum(-1.,raw.astype(float)/np.iinfo(dtype).max)
        return raw

    def meshes(self,*,rigid_nodes=False):
        for node in self.nodes:
            if "mesh" not in node:
                continue
            for p in self.doc["meshes"][node["mesh"]]["primitives"]:
                attrs = {k:self.array(i) for k,i in p["attributes"].items()}
                if rigid_nodes and any(k in node for k in ('translation','rotation','scale','matrix')):
                    # The original bow instances a shared unit cord twice.
                    # Resolve each node before applying its hand transform.
                    if 'matrix' in node:
                        local=np.asarray(node['matrix']).reshape(4,4).T
                        rot=local[:3,:3]
                        origin=local[:3,3]
                    else:
                        rot=qmat(node.get('rotation',[0.,0.,0.,1.]))*node.get('scale',[1.,1.,1.])
                        origin=node.get('translation',O)
                    attrs['POSITION']=attrs['POSITION']@rot.T+origin
                    attrs['NORMAL']=unit(attrs['NORMAL']@np.linalg.inv(rot))
                f = self.array(p["indices"]).reshape(-1,3)
                mat = self.doc["materials"][p["material"]]
                yield mat["name"],attrs,f,mat

    def tracks(self,key):
        anim = self.anims[key]
        out = {}
        for channel in anim["channels"]:
            sampler = anim["samplers"][channel["sampler"]]
            assert sampler.get("interpolation","LINEAR")=="LINEAR"
            t = channel["target"]
            out[self.names[t["node"]], t["path"]] = (self.array(sampler["input"]),self.array(sampler["output"]))
        return out

@lru_cache(None)
def rig(kind):
    return Reader(model_path(kind))

class Writer:
    def __init__(self,source=None, *, animation=False):
        self.doc = d = dict(asset=dict(version="2.0",generator="Vigil · Armoury"),
                            scene=0,scenes=[dict(nodes=[])],nodes=[],accessors=[],bufferViews=[])
        self.bin = bytearray()
        self.textures = {}
        self.cache = {}
        self.tris = 0
        self.joints = []
        if source is not None:
            self.joints = source.joints
            self.doc["nodes"] = copy.deepcopy([source.nodes[i] for i in source.doc["skins"][0]["joints"]])
            assert all(d["nodes"][i]["name"]==name for i,name in enumerate(self.joints))
            assert source.doc["skins"][0]["joints"]==list(range(len(self.joints)))
            d["scenes"][0]["nodes"].append(self.joints.index("Root"))
            if not animation:
                ibm = source.array(source.doc["skins"][0]["inverseBindMatrices"])
                d["skins"] = [dict(name="VigilRig",skeleton=self.joints.index("Root"),
                                  joints=list(range(len(self.joints))),inverseBindMatrices=self.acc(ibm))]

    def add(self,k,item):
        a = self.doc.setdefault(k,[])
        a.append(item)
        return len(a)-1

    def view(self,data):
        i = self.add("bufferViews",dict(buffer=0,byteOffset=len(self.bin),byteLength=len(data)))
        self.bin.extend(data)
        self.bin.extend(bytes(-len(self.bin)%4))
        return i

    def acc(self,v,fmt="f4",normalized=False,cache=False):
        a = np.ascontiguousarray(v,dtype=fmt)
        assert np.all(np.isfinite(a))
        data = a.tobytes()
        if cache:
            key = (fmt,normalized,a.shape,data)
            if key in self.cache:
                return self.cache[key]
        n = 1 if a.ndim==1 else a.shape[1]
        item = dict(bufferView=self.view(data),componentType={np.dtype(t):k for k,t in _TYPES.items()}[a.dtype],
                    type=_COMPS[n], count=len(a))
        if normalized:
            item["normalized"] = True
        if n in (1,3):
            item.update(min=np.atleast_1d(a.min(axis=0)).tolist(),max=np.atleast_1d(a.max(axis=0)).tolist())
        i = self.add("accessors",item)
        if cache:
            self.cache[key] = i
        return i

    def tex(self,name,raw,mime):
        if name not in self.textures:
            idx = self.add("images",dict(name=name,mimeType=mime,bufferView=self.view(raw)))
            self.textures[name] = self.add("textures",dict(source=idx))
        return dict(index=self.textures[name])

    def mesh(self,name,mat,p,n,uv,c,f,joints=None,weights=None):
        assert len(p)>0 and len(f)>0
        assert f.min()>=0 and f.max()<len(p)
        assert np.allclose(norm(n),1,atol=2e-4)
        a = dict(POSITION=self.acc(p),NORMAL=self.acc(n),TEXCOORD_0=self.acc(uv),
                 COLOR_0=self.acc(np.rint(np.clip(c,0.,1.)*65535),"u2",True))
        if joints is not None:
            assert weights.min()>=0 and np.allclose(weights.sum(axis=1),1.,atol=1e-4)
            a.update(JOINTS_0=self.acc(joints,"u1"),WEIGHTS_0=self.acc(weights))
        pr = dict(attributes=a,indices=self.acc(f.ravel(),"u2" if len(p)<65536 else "u4"),material=mat)
        i = self.add("meshes",dict(name=name,primitives=[pr]))
        node = dict(name=name,mesh=i)
        if joints is not None:
            node["skin"] = 0
        self.doc["scenes"][0]["nodes"].append(self.add("nodes",node))
        self.tris+=len(f)

    def add_clip(self,name,t,local,translations):
        channels, samplers = [], []
        def track(k,value,path):
            a = np.asarray(value)
            tm = t
            if np.max(np.abs(a-a[:1]))<1e-7:
                tm,a = t[:1],a[:1]
            channels.append(dict(sampler=len(samplers),target=dict(node=self.joints.index(k),path=path)))
            samplers.append(dict(input=self.acc(tm,cache=True),output=self.acc(a,cache=True)))
        for bone,rot in local.items():
            if np.max(abs(rot-I))>1e-6:
                track(bone,qtrack(rot),"rotation")
        for bone,trans in translations.items():
            track(bone,trans,"translation")
        self.add("animations",dict(name=name,channels=channels,samplers=samplers))

    def save(self,path):
        self.doc["buffers"]=[dict(byteLength=len(self.bin))]
        s=json.dumps(self.doc,ensure_ascii=False,separators=(",",":"),allow_nan=False).encode()
        s+=b" "*(-len(s)%4)
        raw=struct.pack("<4s4I",b"glTF",2,28+len(s)+len(self.bin),len(s),0x4e4f534a)+s+struct.pack("<I4s",len(self.bin),b"BIN\0")+self.bin
        save_bytes(path,raw)
        return len(raw)
