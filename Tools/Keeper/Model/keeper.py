"""Build the Keeper from local source. Run from the stage, or from Tools/Keeper/Model."""
from keeper_motion import animate
from fabric import *
from wick import place,coat,hood
from bearer import arm,grasp
from finish import legs,channel,cowl,support
from argparse import ArgumentParser

def cloth_weights(points,lining):
    x,y,z=points.T
    # Linear cloth compression in the kneel preserves the line of the
    # woven ribs instead of folding the sash back across itself.
    h=saturate((y-.164)/(1.55-.164))
    u=saturate((y-1.55)/1.10)
    levels={'skirt':1.-h,'waist':h-u,'breast':u}
    if lining:
        levels['lining']=levels.pop('skirt')
        return levels
    # Easing the split out to both shoulders keeps side carving continuous.
    offset=x-(-.024+.037*(saturate((y-.43)/2.275)**2))
    wing=(1.-smooth((abs(offset)-.103)/.297))*smooth((z-.014)/.117)
    front=(1.-smooth((abs(offset)-.603)/.207))*smooth((z+.18)/.382)
    parts={}
    for trap,layer in PANEL_PAIRS:
        portion=front if layer=='skirt' else wing
        parts[layer]=levels[layer]*(1.-portion)
        parts[trap+'L']=levels[layer]*portion*(offset>0)
        parts[trap+'R']=levels[layer]*portion*(offset<=0)
    return parts

def sleeve_weights(points,s):
    k='R' if s<0 else 'L'
    a,b,c=sleeve(s)
    def along(start,end):
        d=end-start
        f=(points-start)@d/(d@d)
        return f,distance(points-start-saturate(f)[:,None]*d)
    t,d=along(a,b)
    u,e=along(b,c)
    station=np.where(d<=e,t,u+1.)
    upper=.235*(1.-smooth((station+.09)/.32))
    fore=smooth((station-.863)/.267)
    return {'breast':upper,'upper'+k:1.-upper-fore,'fore'+k:fore}

def ancestry(points,region,m):
    if region in ('coat','channel'):return cloth_weights(points,region=='channel')
    if region=='face' and m in ('glint','amber'):return 'glint'
    if region in ('hood','face'):return 'head'
    if region=='neck':
        d=HEAD-CENTER
        w=smooth(((points-CENTER)@d/(d@d)-.06)/.813)
        return {'head':w,'breast':1-w}
    if region=='mantle':
        x,y,z=points.T
        u=.068*smooth((abs(x)-.59)/.27)*smooth((CENTER[1]+.104-y)/.31)
        return {'breast':1-u,'upperR':u*(x<0),'upperL':u*(x>=0)}
    if region in ('rightSleeve','leftSleeve'):return sleeve_weights(points,-1 if region=='rightSleeve' else 1)
    return region

class Figure(Clay):
    def __init__(self,quick):
        studio.Sculpture.__init__(self,'keeper',4.)
        build_joints(self)
        self.pose='stoop'
        self.dressed=True
        self.marks={}
        place(self)
        self.hip=HIP
        self.gap=.093
        self.groups={}
        fabrics(self,quick)
    def mesh(self,material,points,faces,binding=None,tint=1.,uv=None,wrap=False,reverse=False,normals=None):
        if binding=='slit':return  # replaced by a curved, animated lining
        if binding=='snuffer':
            return studio.Sculpture.mesh(self,material,points,faces,binding,tint,uv,wrap,reverse,normals)
        p=np.asarray(points,float)
        vertex=p.reshape(-1,3)
        w=ancestry(vertex,binding,material)
        slot=SLOTS[material]
        color=RGB[material]*np.asarray(tint)
        if uv is not None:
            mul={'coat':(5.5,3.2),'hood':(2.,1.2),'mantle':(2.6,1.36),'face':(1.,.91),
                 'rightSleeve':(2.,1.8),'leftSleeve':(2.,1.8)}.get(binding,(1.,1.))
            uv=np.asarray(uv)*mul
        group=self.parts[slot]
        last=len(group)
        studio.Sculpture.mesh(self,slot,p,faces,w if isinstance(w,str) else 'root',color,uv,wrap,reverse,normals)
        if len(group)==last:return
        part=group[-1]
        self.groups[(slot,last)]=binding
        if isinstance(w,str):return
        j,feather=part[4:6]
        ids=np.array([self.bones[key] for key in w])
        pack=np.maximum(0,np.column_stack(list(w.values())))
        take=np.argsort(-pack,axis=1)[:,:4]
        values=np.take_along_axis(pack,take,axis=1)
        assert np.all(abs(values.sum(1)-1.)<1.e-6),binding
        j[:]=0
        feather[:]=0
        j[:,:take.shape[1]]=np.where(values>0.,ids[take],0)
        feather[:,:take.shape[1]]=values

def shape(r):
    legs(r);coat(r);channel(r);hood(r);cowl(r)
    grasp(r,-1,GLOVE,I)
    support(r)
    for k,s in SIDES:arm(r,s,hand_bind(s)+wrist(s))
    r.height=4.

def separate_normals(r):
    # Preserve exact positions and skin weights when folded surfaces need
    # a split normal at one of their tightest corners.
    for slot,group in r.parts.items():
        for i,(a,n,u,c,j,w,f) in enumerate(group):
            corners=a[f].astype(float)
            normal=unit(np.cross(corners[:,1]-corners[:,0],corners[:,2]-corners[:,0]))
            sharp=(normal*n[f].sum(1)).sum(1)<=.001
            if sharp.any():
                extra=f[sharp].ravel()
                f=f.copy()
                f[sharp]=np.arange(len(a),len(a)+len(extra)).reshape(-1,3)
                a,u,c,j,w=[np.concatenate((x,x[extra]),axis=0) for x in (a,u,c,j,w)]
                n=np.concatenate((n,np.repeat(normal[sharp],3,axis=0)))
                group[i]=(a,n,u,c,j,w,f)
            n[distance(n)<.1]=Y

def sculpt(quick=False):
    r=Figure(quick)
    shape(r)
    sys.path.insert(0,str(BASE.parent/'Snuffer'))
    try:
        import snuffer
        marks=snuffer.add(r,quick=quick)
    finally:sys.path.pop(0)
    for key,offset in mount().items():assert distance(offset-marks[key])<1.e-9,key
    separate_normals(r)
    return r

def build(out,quick=False):
    studio.OUT=out
    r=sculpt(quick)
    animate(r)
    r.save()
    return r

if __name__=='__main__':
    cli=ArgumentParser()
    cli.add_argument('--draft',action='store_true',help='write an independent trial pair inside the stage')
    cli.add_argument('--quick',action='store_true',help='skip texture tiles while fitting the draft only')
    args=cli.parse_args()
    if args.quick and not args.draft:cli.error('--quick requires --draft')
    build(REVIEW/'Study' if args.draft else BANK,args.quick)
