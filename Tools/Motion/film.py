"""Film strips of the exact skinned fighter, costume and weapon.

    python film.py martim out.jpg thrust_1 --n 8 --views 180,90,20
    python film.py martim out.jpg idle@0,1.2 run_f@0:.6 --clips path/to/clips.glb

A clip can be `name`, `name@t,t,t` or `name@a:b`. One row per clip and view.
Times run left to right. The contact and the end of the active window are
always sampled for an attack. Output is a review aid and never ships.
"""
import argparse
import json
import subprocess
import sys
import tempfile
from pathlib import Path
STUDIO=Path(__file__).resolve().parent
sys.path.insert(0,str(STUDIO.parent/'Arsenal'))
from proof import *
from PIL import Image,ImageDraw,ImageFont

BLENDER='C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'

class Film(Inspection):
    """Record vertices by mesh in one fixed order, for any posed doll."""
    def __init__(self,kind,grade=0,root=None):
        super().__init__()
        self.kind=kind
        self.grade=grade
        self.parts=[]
        spec=outfit(kind)
        head=PORTRAITS/kind/'face.glb'
        if not head.exists():head=PORTRAITS.parent/'work'/kind/'face.glb'
        face=read(head.with_suffix('.json')) if head.exists() else {}
        tints={**face.get('tints',{}),**spec.get('tints',{})}
        self.collect(rig(kind),spec.get('hide',[])+face.get('hide',[]),tints,original=True)
        if face:self.collect(Reader(head),tints=tints)
        dress=OUT/kind/'dress.glb'
        if dress.exists():self.collect(Reader(dress))
        props=original_props(kind)
        if kind=='martim':props['primary']=dict(props['primary'],file=str(OUT.parent/'Fidelity/out/martim/spear.glb'))
        props.update({k:v for k,v in spec.items() if isinstance(v,dict) and 'bone' in v})
        for key,p in props.items():
            if 'grade' in p and (grade<p['grade'] or (not p.get('atLeast',False) and grade!=p['grade'])):continue
            self.collect(Reader(OUT/kind/p.get('file',key+'.glb')),prop=(key,p))

    def collect(self,reader,hide=(),tints=None,prop=None,original=False):
        for name,a,f,m in reader.meshes(rigid_nodes=prop is not None):
            if name in hide or name=='Cornea':continue
            if original and self.kind in TRIM:
                label,y=TRIM[self.kind]
                if name==label:f=f[a['POSITION'][f,1].mean(1)<=y]
            if not len(f):continue
            # The importer drops loose vertices. Keep only those a face uses.
            used,f=np.unique(f,return_inverse=True)
            f=f.reshape(-1,3)
            a={k:np.asarray(v)[used] for k,v in a.items()}
            c=a.get('COLOR_0',np.ones_like(a['POSITION']))[:,:3]
            if tints:c=c*tints.get(name,[1.,1.,1.])
            uv=a.get('TEXCOORD_0',np.zeros((len(c),2)))
            self.parts.append(dict(a=a,f=f,mat=self.transfer(reader,m),c=c,uv=uv,prop=prop,name=f'P{len(self.parts):03d}'))

    def plate(self,path):
        self.writer.doc['meshes']=[]
        for p in self.parts:
            self.writer.mesh(p['name'],p['mat'],p['a']['POSITION'],unit(p['a']['NORMAL']),p['uv'],p['c'],p['f'])
        self.writer.save(path)

    def frames(self,d,ids=None,clip='',shift=None,props=None):
        """World vertices for each requested frame of a posed doll."""
        ids=np.arange(d.n) if ids is None else np.asarray(ids)
        out=[]
        flask=clip=='flask'
        for p in self.parts:
            pos=p['a']['POSITION']
            if p['prop'] is None:
                v=body_skin(d,p['a'],ids)
            else:
                key,spec=p['prop']
                spec=(props or {}).get(key,spec)
                arm=key in ('primary','secondary') or spec.get('slot')==0
                bone=spec['bone']
                own=getattr(d,'lean',{}).get(bone[-1]) if arm else None
                R=d.world[bone][ids]@(own[ids] if own is not None else qmat(spec.get('rotation',[0,0,0,1])))
                off=np.broadcast_to(np.asarray(spec['offset'],float),(len(ids),3))
                if shift is not None and arm and bone=='hand_r':off=shift[ids]
                T=d.pos[bone][ids]+mv(d.world[bone][ids],off)
                free=getattr(d,'prop',{}).get(key if key=='flask' else 'primary' if arm and bone=='hand_r' else '')
                if free is not None:T,R=free[0][ids],free[1][ids]
                v=np.einsum('nij,vj->nvi',R*np.asarray(spec.get('scale',[1,1,1]),float),pos)+T[:,None]
                if (arm and flask and not getattr(d,'prop',None)) or (key=='flask' and not flask):v=v*0.-9.
            out.append(v*SCALE[self.kind])
        return np.concatenate(out,1).astype('f4')

def moment(source,kind,clip,times,doll=Doll):
    """Read a shipped clip at chosen times with the shared finger poses."""
    d=doll(kind,times)
    d.read(source,clip)
    spec=outfit(kind)
    poses=spec.get('flaskGripPose',{}) if clip=='flask' else spec.get('gripPose',{}) if kind in NEW else manifest('toxotes')['gripPose']
    for key,q in poses.items():
        if kind=='kandelaptes' and key.endswith('_l') and clip!='flask':continue
        if key not in d.loc or kind in NEW:d.loc[key]=d.m(qmat(q))
    d.fk()
    shift=None
    if kind=='martim':
        slide=source.tracks(clip).get(('handRSocket','translation'))
        if slide:shift=sample(*slide,times)
    return d,shift

def label(img,text,xy,size=15,fill=(255,236,170)):
    dr=ImageDraw.Draw(img)
    try:font=ImageFont.truetype('arial.ttf',size)
    except OSError:font=ImageFont.load_default()
    dr.text((xy[0]+1,xy[1]+1),text,(0,0,0),font=font)
    dr.text(xy,text,fill,font=font)

def render(film,rows,out,size=(300,400),samples=10):
    """rows: dict(name, frames (N,V,3), labels, view, [at, distance, pitch])"""
    out=Path(out)
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='vigil-film-',ignore_cleanup_errors=True) as tmp:
        tmp=Path(tmp)
        film.plate(tmp/'plate.glb')
        blocks=[];shots=[];seen={};count=0
        for i,row in enumerate(rows):
            key=id(row['frames'])
            if key not in seen:
                seen[key]=count
                blocks.append(row['frames'])
                count+=len(row['frames'])
            for j in range(len(row['frames'])):
                at=row.get('at',[0.,.98,.12])
                if callable(at):at=at(j)
                view=row['view'][j] if isinstance(row['view'],(list,tuple)) else row['view']
                shots.append(dict(frame=seen[key]+j,yaw=view,pitch=row.get('pitch',8.),at=[float(x) for x in at],
                    distance=row.get('distance',5.4),fov=row.get('fov',26.),out=str(tmp/f'{i:03d}_{j:03d}.jpg')))
        np.save(tmp/'film.npy',np.concatenate(blocks))
        shots.sort(key=lambda s:s['frame'])
        (tmp/'job.json').write_text(json.dumps(dict(plate=str(tmp/'plate.glb'),film=str(tmp/'film.npy'),
            names=[p['name'] for p in film.parts],size=list(size),samples=samples,shots=shots)),encoding='utf-8')
        # A strip is light. It does not wait for the exclusive bake queue. A busy
        # graphics driver can lose a run, so give each one a limit and a retry.
        for attempt in range(3):
            try:
                run=subprocess.run([BLENDER,'--background','--factory-startup','-t','6','--python-exit-code','7','--python',
                                    str(STUDIO/'lens.py'),'--',str(tmp/'job.json')],capture_output=True,text=True,
                                   encoding='utf-8',errors='replace',timeout=45+1.2*len(shots))
                log=run.stdout[-2500:]+run.stderr[-2500:]
                if run.returncode==0 and 'LENS' in run.stdout:break
            except subprocess.TimeoutExpired:log='Blender timed out'
        else:raise RuntimeError(log)
        wide=max(len(r['frames']) for r in rows)
        sheet=Image.new('RGB',(wide*size[0],len(rows)*size[1]),(18,19,22))
        for i,row in enumerate(rows):
            for j,t in enumerate(row['labels']):
                im=Image.open(tmp/f'{i:03d}_{j:03d}.jpg').convert('RGB')
                label(im,t,(6,4))
                if j==0:label(im,row['name'] if isinstance(row['view'],(list,tuple)) else f"{row['name']}  {row['view']:.0f} deg",(6,size[1]-22),14,(190,220,255))
                sheet.paste(im,(j*size[0],i*size[1]))
        sheet.save(out,quality=90)
    print(out,sheet.size,flush=True)

def parse(text,marks,source,n):
    name,_,when=text.partition('@')
    end=max(float(a[0][-1]) for a in source.tracks(name).values())
    m=marks.get(name,{})
    hit=m.get('contact',-1) if m.get('contact') is not None else -1
    if ':' in when:
        a,b=[float(x) for x in when.split(':')]
        times=np.linspace(a,b,n)
    elif when:
        times=np.array([float(x) for x in when.split(',')])
    elif hit>=0:
        c,e=hit,m['activeEnd']
        times=np.unique(np.round(np.r_[np.linspace(0,c,max(3,n//2)),np.linspace(c,e,max(2,n//5+1)),
                                       np.linspace(e,end,max(3,n-n//2-n//5+1))],4))
    else:
        times=np.linspace(0,end,n,endpoint=not m.get('loop',False))
    return name,times,[f'{t*1000:.0f}'+(' HIT' if abs(t-hit)<.002 else '') for t in times]

def marks_for(kind,path):
    js=Path(path).with_suffix('.json')
    if not js.exists():js=MODELS/SOURCES[kind]/js.name
    if not js.exists():return {}
    m=read(js)
    return m.get('clips',m)

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('kind')
    ap.add_argument('out')
    ap.add_argument('clip',nargs='+')
    ap.add_argument('--n',type=int,default=8)
    ap.add_argument('--views',default='180,90,15')
    ap.add_argument('--grade',type=int,default=0)
    ap.add_argument('--clips',default=None)
    ap.add_argument('--size',default='300x400')
    ap.add_argument('--distance',type=float,default=5.4)
    ap.add_argument('--at',default='0,.98,.12')
    ap.add_argument('--pitch',type=float,default=8.)
    a=ap.parse_args()
    film=Film(a.kind,a.grade)
    rows=[]
    for text in a.clip:
        name=text.partition('@')[0]
        source=Reader(a.clips) if a.clips and name in Reader(a.clips).anims else get_clip(a.kind,name)
        name,times,tags=parse(text,marks_for(a.kind,source.path),source,a.n)
        d,shift=moment(source,a.kind,name,times)
        fr=film.frames(d,None,name,shift)
        for v in a.views.split(','):
            rows.append(dict(name=name,frames=fr,labels=tags,view=float(v),distance=a.distance,pitch=a.pitch,
                             at=[float(x) for x in a.at.split(',')]))
    render(film,rows,a.out,tuple(int(x) for x in a.size.split('x')))
