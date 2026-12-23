"""Read back every emitted spear and body key. Optionally check fabrics with --cloth."""
from spear import *
from scipy.spatial import ConvexHull
from posing import body_skin
sys.addaudithook(private_io)
tempfile.tempdir=str(ROOT)

MOVES=Reader(TARGET/'moves.glb')
CLIPS=read(TARGET/'moves.json')['clips']
SPEC=read(TARGET/'grips.json')
FORM=((1.,1.,1.),(.974,1.065,1.),(.885,1.,.935))
MARKS=((-4.52,3.91,1.80),(-3.51,1.76,2.88),(-1.88,.57,3.06),(.12,-.99,-3.))
PARTY=(-5.15,3.15,1.80)
HEAD=np.array([0.,1.69,0.])
PAGES={'fighters':(525.,1170.,110.,922.),'customise':(680.,1883.,110.,922.),
       'mirror':(700.,1883.,110.,922.),'refit':(33.,734.,110.,858.),'practice':(33.,734.,110.,858.)}
LEVELS=['spear','arm_1','arm_2','arm_3']
FIBRES=('Vigil Armoury','Homespun','Linen','Brocade','Hose','Cobbler','CopperThin','Skin')

def mesh():
    # A projective extremum of a solid lies on its convex hull. Retain the
    # cumulative ranks here, including the ascendant's cross guard and knot.
    all_vertices=[]
    for i,k in enumerate(LEVELS):
        spec=SPEC['primary' if not i else k]
        assert spec['bone']=='hand_r'
        assert norm(np.asarray(spec['offset'])-HAND)<1.e-7
        assert norm(qmat(spec['rotation'])@Y-AXIS)<1.e-7
        m=Reader(TARGET/(k+'.glb'))
        old=Reader(model_path(ID,k) if not i else OUT/ID/(k+'.glb'))
        for (name,v,faces,mat),(old_name,prev,old_faces,base) in zip(m.meshes(),old.meshes(),strict=True):
            assert name==old_name and np.array_equal(faces,old_faces)
            assert np.array_equal(v['TEXCOORD_0'],prev['TEXCOORD_0'])
            p=v['POSITION']
            assert np.all(np.isfinite(p))
            assert np.max(abs(p[:,(0,2)]-prev['POSITION'][:,(0,2)]))<1.e-6
            off=p[:,1]-prev['POSITION'][:,1]
            if name!='Watch shaft':
                assert np.max(abs(off-np.where(prev['POSITION'][:,1]>.0,EXTEND,0.)))<1.e-6
            all_vertices.append(p)
    p=np.unique(np.concatenate(all_vertices),axis=0)
    assert np.max(abs(np.asarray([p[:,1].min(),p[:,1].max()])-[HEEL,TIP]))<1.e-6
    assert norm(p-Y*TIP).min()<.0004
    return p[ConvexHull(p).vertices],len(p)

def sample_spear(key,t):
    d=Doll(ID,t).read(MOVES,key)
    shift=sample(*MOVES.tracks(key)[PROP,'translation'],t)
    grip=d.socket('hand_r',HAND)
    axis=mv(d.world['hand_r'],AXIS)
    centre=d.socket('hand_r',shift)
    rear,front=centre+HEEL*axis,centre+TIP*axis
    slip=(shift-HAND)@AXIS
    assert np.max(norm(centre-grip-axis*slip[:,None]))<1.e-6
    assert np.min(TIP+slip)>.64 and np.max(HEEL+slip)<-.38
    assert np.min(np.minimum(rear[:,1],front[:,1]))>.15
    # Shield movement must match the original left arm in world space.
    source=key.removesuffix('_close') if key in TIGHT else key
    reference=clip(source,t)
    return d,axis,centre,rear,front,slip,reference

def shield_line(d,b,a):
    # Conservative radius of the original shield plus a shallow curved face.
    c=d.socket('hand_l',SOCKETS['shield']['offset'])
    n=mv(d.world['hand_l']@qmat(original_props(ID)['secondary']['rotation']),Z)
    q=b[:,None,:]+a[:,None,:]*np.linspace(0.,LENGTH,261)[None,:,None]-c[:,None,:]
    plane=(q*n[:,None]).sum(-1)
    radius=norm(q-plane[:,:,None]*n[:,None])
    height=np.maximum(np.maximum(plane-.045,-plane),0.)
    dr=np.maximum(0.,radius-.425)
    return float(np.sqrt(height**2+dr**2).min())

def cloth_line(d,b,a):
    # Source vertex test only. The native packet checker also tests edges,
    # runtime steering and the extended player arc against the cloak.
    result={}
    for mdl in [Reader(OUT/ID/'dress.glb'),HERO]:
        for n,attrs,f,_ in mdl.meshes():
            if n not in FIBRES:continue
            best=np.inf
            for i in range(0,len(d.t),16):
                slots=np.arange(i,min(i+16,len(d.t)))
                q=body_skin(d,attrs,slots)-b[slots,None]
                u=np.clip(np.sum(q*a[slots,None],axis=-1),0,LENGTH)
                best=min(best,norm(q-u[:,:,None]*a[slots,None]).min())
            result[n]=round(float(best)*1000.,4)
    assert min(result.values())>=16.,result
    return result

def action_test(key,record,fabric):
    # Unmodified channels must retain their exact original time arrays and
    # samples. This covers feet, hips, finger curl and action-specific folds.
    source=key.removesuffix('_close') if key in TIGHT else key
    old=get_clip(ID,source).tracks(source)
    current=MOVES.tracks(key)
    copied=0
    for (bone,path),track in old.items():
        if bone not in HERO.joints or (bone in changes(key) and path=='rotation'):continue
        assert all(np.array_equal(a,b) for a,b in zip(track,current[bone,path])),(key,bone,path)
        copied+=1
    mark=BASE['clips'][key.removesuffix('_close')] if key!='idle' else read(OUT/ID/'clips.json')['clips']['idle']
    assert record==mark
    t=np.linspace(0.,mark['duration'],1+int(np.ceil(mark['duration']*120.)))
    d,a,c,b,h,slide,ref=sample_spear(key,t)
    off=np.asarray(SOCKETS['shield']['offset'])
    shield_delta=norm(d.socket('hand_l',off)-ref.socket('hand_l',off))
    angle=np.degrees(Rotation.from_matrix(d.world['hand_l']@tr(ref.world['hand_l'])).magnitude())
    assert max(shield_delta)<.001 and max(angle)<.06,(key,max(shield_delta),max(angle))
    clearance=shield_line(d,b,a)
    assert clearance>.055,(key,clearance)
    metrics=dict(samples=len(t),unchangedChannels=copied,slipMetres=[round(float(v),5) for v in (min(slide),max(slide))],
        floorMetres=round(float(min(b[:,1].min(),h[:,1].min())),5),
        shieldShiftMm=round(float(max(shield_delta))*1000.,6),
        shieldAngleDegrees=round(float(max(angle)),6),shieldAxisGapMm=round(clearance*1000.,3))
    if fabric:
        indices=np.arange(0,len(t),2 if key!='idle' else 4)
        dd=Doll(ID,t[indices]).read(MOVES,key)
        metrics['fabricAxisGapsMm']=cloth_line(dd,b[indices],a[indices])
    if key in MARK:
        m,grid=timing(key)
        n,radius=MARK[key]
        end=grid[-1] if key=='sweep_3' else m['activeEnd']
        key_times=current[PROP,'translation'][0]
        mids=(key_times[1:].astype(float)+key_times[:-1].astype(float))*.5
        tests=np.unique(np.r_[grid,mids[(mids>=grid[0])&(mids<=end)],np.linspace(grid[0],end,1+int(np.ceil(1920.*(end-grid[0]))))])
        ix=np.searchsorted(tests,grid)
        d,_,_,_,point,_,_=sample_spear(key,tests)
        if key=='sweep_3':
            bearing=np.deg2rad((tests-grid[0])/(end-grid[0])*170.-85.)
            target=vec(np.sin(bearing)*radius,1.05,np.cos(bearing)*radius)
        else:target=d.v([0.,1.15,radius])
        err=norm(point-target)*1000.
        assert err[ix].max()<.01 and err.max()<.10,(key,err.max())
        metrics.update(activeTicks=len(grid),maxTickErrorMm=round(float(err[ix].max()),7),
                      maxSubframeErrorMm=round(float(err.max()),7),targetMetres=radius)
    if key in TIGHT:
        _,g=timing(key)
        d,a,c,b,h,slide,_=sample_spear(key,g)
        retreat=(h[:,2]-.53-.17)/a[:,2]
        assert retreat.max()<.96 and (TIP+slide-retreat).min()>.64
        assert norm(h-d.v([.131,1.15,1.52])).max()<.00005
        metrics.update(nearestRetractionMetres=round(float(retreat.max()),5),
                       nearestHandToTipMetres=round(float((TIP+slide-retreat).min()),5))
    return metrics

def mirror(points,page,aspect):
    side=page in ('refit','practice')
    arm,z,look=(4.25,1.05,.80) if side else (3.54,1.22,.99)
    offset=-.26*4.25/3.54 if side else (-.26 if page=='fighters' else -.16)
    tilt=np.arctan2(z-look,arm)
    q=points@ry(np.degrees(.35)).T
    x=arm-q[...,2]
    dz=q[...,1]-z
    f=np.tan(np.deg2rad(19.))*max(1.5,aspect)
    shift=.547*min(1.,16./9./aspect)+offset/(arm*f) if side else 0.
    scale=960./f/(x*np.cos(tilt)-dz*np.sin(tilt))
    return np.stack((960*(1.-shift)+scale*(q[...,0]+offset),540-scale*(x*np.sin(tilt)+dz*np.cos(tilt))),-1)

def dawn(points,t,mark,aspect):
    q=points@ry(np.degrees(mark[2])).T+[mark[0],0,mark[1]]
    u=ramp(t,0,3.5)
    C=vec(-3.48+.28*u,1.35+.08*u,10.45-.60*u)
    forward=unit(vec(4.,6.,-14.)-C)
    right=unit(np.cross(forward,Y))
    up=unit(np.cross(right,forward))
    dx=q-C[:,None]
    k=960./(np.tan(np.deg2rad(29.))*max(1.57,aspect))
    zoom=k/np.sum(dx*forward[:,None],-1)
    return np.stack((960+zoom*np.sum(dx*right[:,None],-1),540-zoom*np.sum(dx*up[:,None],-1)),-1)

def bounds(results):
    xy=np.vstack([p.reshape(-1,2) for p in results])
    return [round(float(v),3) for v in [xy[:,0].min(),xy[:,0].max(),xy[:,1].min(),xy[:,1].max()]]

def cameras(verts):
    t=np.linspace(0.,5.,301)
    d,a,c,b,h,_,_=sample_spear('idle',t%CLIPS['idle']['duration'])
    pose=d.world['hand_r']@qmat(SPEC['primary']['rotation'])
    pts=c[:,None,:]+verts[None]@tr(pose)
    ratios=(16./9.,16./10.,4./3.)
    result={}
    for page,f in PAGES.items():
        extent=bounds(mirror(pts*build,page,r) for build in FORM for r in ratios)
        assert extent[0]>f[0] and extent[1]<f[1] and extent[2]>f[2] and extent[3]<f[3],(page,extent)
        result[page]=extent
    for count in range(1,5):
        mark=MARKS[0] if count<3 else PARTY
        extent=bounds(dawn(pts*build,t,mark,r) for build in FORM for r in ratios)
        assert extent[0]>0 and extent[1]<1920 and extent[2]>0 and extent[3]<1080,extent
        entry=dict(mark=list(mark),bounds=extent)
        if count>1:
            nearby={2:[MARKS[2]],3:[MARKS[1],MARKS[3]],4:MARKS[1:]}[count]
            gaps=[]
            for build in FORM:
                q=b*build@ry(np.degrees(mark[2])).T+[mark[0],0,mark[1]]
                s=(h-b)*build@ry(np.degrees(mark[2])).T
                for crew in nearby:
                    relative=q-(HEAD+[crew[0],0.,crew[1]])
                    u=np.clip(-np.sum(relative*s,-1)/np.sum(s*s,-1),0.,1.)
                    gaps.append(float(norm(relative+u[:,None]*s).min()))
            entry['closestOtherHeadAxisMetres']=round(min(gaps),4)
            assert min(gaps)>.70
        result['dawn_'+str(count)]=entry
    return result

def main():
    assert set(MOVES.anims)==set(CLIPS)==set((*MARK,*TIGHT,*SHORT,'idle'))
    verts,total=mesh()
    clips={key:action_test(key,mark,'--cloth' in sys.argv) for key,mark in CLIPS.items()}
    result=dict(files={p.name:digest(p) for p in sorted(TARGET.iterdir()) if p.is_file()},
              distinctWeaponVertices=total,allGradeHullVertices=len(verts),clips=clips,cameras=cameras(verts))
    target='verified.json' if '--cloth' in sys.argv else 'quick.json'
    write(QA/target,result)
    print('Passed',len(clips),'motions,',sum(v['samples'] for v in clips.values()),'samples and',sum(v.get('activeTicks',0) for v in clips.values()),'active ticks.')
    print('Camera extents',result['cameras'])
    print('Maximum active interpolation mm',max(v.get('maxSubframeErrorMm',0.) for v in clips.values()))

if __name__=='__main__':main()
