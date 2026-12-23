"""Bake a reference pose using the same point data and clip samples as the GPU skin.

This is an offline art inspection aid. It does not replace in-game captures.
No source assets or runtime files are changed. All output goes to checks.
"""
import argparse
from tailor import *
from posing import Doll,body_skin,sample
from weapons import grip,palm,original_props

PORTRAITS=HERE.parent/'Portraits'/'out'

def get_clip(kind,clip):
    for p in (OUT/kind/'clips.glb',model_path(kind,'clips'),model_path(kind,'moves'),model_path(kind)):
        if not p.exists(): continue
        source=Reader(p)
        if clip in source.anims: return source
    raise KeyError(clip)

def pose(kind,clip,t):
    spec=outfit(kind)
    source=None
    d=Doll(kind,[t])
    if clip and clip!='bind':
        source=get_clip(kind,clip)
        d.read(source,clip)
        if clip=='flask':
            for key,q in spec['flaskGripPose'].items(): d.loc[key]=d.m(qmat(q))
        elif kind in NEW:
            for key,q in spec['gripPose'].items(): d.loc[key]=d.m(qmat(q))
        else:
            for key,q in manifest('toxotes')['gripPose'].items():
                if kind=='kandelaptes' and key.endswith('_l'):continue
                if key not in d.loc:d.loc[key]=d.m(qmat(q))
        d.fk()
    return d,source

def skin_normals(d,a):
    rot=np.stack([d.world[name][0] for name in d.rig.joints])
    normals=np.zeros_like(a['NORMAL'],dtype=float)
    for j,w in zip(a['JOINTS_0'].T,a['WEIGHTS_0'].T):
        normals+=mv(rot[j],a['NORMAL'])*w[:,None]
    normals[norm(normals)<1e-8]=Y
    return unit(normals)

def bind_angle(d,p):
    bone=p['bone']
    pos=d.pos[bone][0]
    r=d.world[bone][0]
    return pos+r@p['offset'],r@qmat(p.get('rotation',[0,0,0,1]))*p.get('scale',[1,1,1])

class Inspection:
    def __init__(self):
        self.writer=Writer()
        self.mats={}
        self.yaw=I
        self.offset=O

    def transfer(self,reader,mat):
        m=copy.deepcopy(mat)
        def texture(ref):
            if not ref or 'index' not in ref:return
            t=reader.doc['textures'][ref['index']]
            image=reader.doc['images'][t.get('source',t.get('extensions',{}).get('EXT_texture_webp',{}).get('source'))]
            v=reader.doc['bufferViews'][image['bufferView']]
            start=v.get('byteOffset',0)
            raw=reader.bin[start:start+v['byteLength']]
            key=hashlib.sha256(raw).hexdigest()
            ref.update(self.writer.tex(key,raw,image['mimeType']))
            if image['mimeType']=='image/webp':
                t=self.writer.doc['textures'][ref['index']]
                if 'source' in t:
                    t['extensions']={'EXT_texture_webp':{'source':t.pop('source')}}
                    self.writer.doc['extensionsUsed']=['EXT_texture_webp']
        for node in [m,m.get('pbrMetallicRoughness',{})]:
            for key,value in node.items():
                if key.endswith('Texture'):texture(value)
        if m.get('alphaMode')=='MASK':m['alphaCutoff']=.33
        key=json.dumps(m,sort_keys=True)
        if key not in self.mats:self.mats[key]=self.writer.add('materials',m)
        return self.mats[key]

    def add(self,d,reader,hide=(),tints=None,prop=None,original=False):
        for name,a,f,m in reader.meshes(rigid_nodes=prop is not None):
            if name in hide or name=='Cornea':continue
            if original and d.kind in TRIM:
                label,y=TRIM[d.kind]
                if name==label:
                    f=f[a['POSITION'][f,1].mean(1)<=y]
            if len(f)==0:continue
            if prop:
                t,r=bind_angle(d,prop)
                p=a['POSITION']@r.T+t
                n=unit(a['NORMAL']@np.linalg.inv(r))
            else:
                p=body_skin(d,a,[0])[0]
                n=skin_normals(d,a)
            c=a.get('COLOR_0',np.ones_like(p))[:,:3]
            if tints:c=c*tints.get(name,[1.,1.,1.])
            mat=self.transfer(reader,m)
            uv=a.get('TEXCOORD_0',np.zeros((len(p),2)))
            self.writer.mesh(name,mat,p@self.yaw.T+self.offset,unit(n@self.yaw.T),uv,c,f)

    def actor(self,kind,clip='idle',t=0.,yaw=0.,grade=0,*,offset=O,noarm=False,noface=False,costume=True,scale=1.,work=False):
        self.yaw=ry(yaw)*scale
        self.offset=offset
        spec=outfit(kind)
        head=PORTRAITS/kind/'face.glb'
        if not head.exists():
            head=PORTRAITS.parent/'work'/kind/'face.glb'
        face=read(head.with_suffix('.json')) if head.exists() and not noface else {}
        tints={**face.get('tints',{}),**spec.get('tints',{})}
        d,source=pose(kind,clip,t)
        self.add(d,d.rig,spec.get('hide',[])+face.get('hide',[]),tints,original=True)
        if face:self.add(d,Reader(head),tints=tints)
        dress=(HERE/'work' if work else OUT)/kind/'dress.glb'
        if work and not dress.exists():raise FileNotFoundError(dress)
        if costume and dress.exists():self.add(d,Reader(dress))
        all_props=original_props(kind)
        all_props.update({key:v for key,v in spec.items() if isinstance(v,dict) and 'bone' in v})
        for key,prop in all_props.items():
            arm=key in ('primary','secondary') or prop.get('slot')==0
            if noarm and (arm or key=='flask'):continue
            if arm and clip=='flask':continue
            if key=='flask' and clip!='flask':continue
            if 'grade' in prop:
                if grade<prop['grade'] or (not prop.get('atLeast',False) and grade!=prop['grade']): continue
            if kind=='martim' and arm and prop['bone']=='hand_r' and source:
                shift=source.tracks(clip).get(('handRSocket','translation'))
                if shift:
                    prop=prop.copy()
                    prop['offset']=sample(*shift,[t])[0]
            reader=Reader(OUT/kind/prop.get('file',key+'.glb'))
            self.add(d,reader,prop=prop)

    def save(self,filename):
        path=QA/(filename+'.glb')
        size=self.writer.save(path)
        print(path.name,self.writer.tris,'triangles,',round(size/1024**2,1),'MiB',flush=True)

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('kind',choices=list(SOURCES))
    ap.add_argument('name')
    ap.add_argument('clip',nargs='?',default='idle')
    ap.add_argument('time',nargs='?',type=float,default=0.)
    ap.add_argument('yaw',nargs='?',type=float,default=0.)
    ap.add_argument('grade',nargs='?',type=int,default=0)
    ap.add_argument('--back',action='store_true')
    ap.add_argument('--work',action='store_true',help='Use the current work dress with released weapons and clips.')
    ap.add_argument('--noarm',action='store_true')
    ap.add_argument('--noface',action='store_true')
    args=ap.parse_args()
    plate=Inspection()
    for i in range(1+args.back):
        plate.actor(args.kind,args.clip,args.time,(180 if i else 0)+args.yaw,args.grade,
                    offset=X*1.12*i,noarm=args.noarm,noface=args.noface,work=args.work)
    plate.save(args.name)
