"""Isolated high-tier greave trial. No attachment, clip or live file changes."""
from spear import *
from Trim import gear as prototype
sys.addaudithook(private_io)
tempfile.tempdir=str(ROOT)
TRIAL=ROOT/'Trim'
assert Path(prototype.__file__).resolve().parent==TRIAL

def mesh(path):
    n,a,f,m=next(Reader(path).meshes())
    return a,f

def surface(plate,p):
    # Independent vertical rays against the actual emitted triangles.
    a,f=mesh(plate)
    t=a['POSITION'][f].astype(float)
    face=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0])
    face=unit(face)
    t=t[(face[:,2]>.75)&(t[:,:,2].min(1)>.05)]
    z=np.full(len(p),-np.inf)
    for tri in t:
        pts=np.c_[tri[:,:2],np.ones(3)]
        if abs(np.linalg.det(pts))<1.e-12:continue
        bary=np.c_[p[:,:2],np.ones(len(p))]@np.linalg.inv(pts)
        ok=np.all(bary>=-1.e-7,1)
        if np.any(ok):z[ok]=np.maximum(z[ok],bary[ok]@tri[:,2])
    return 1000.*(p[:,2]-z)

def make(k):
    report={}
    rack=prototype.Rack(k)
    rack.path=TRIAL/'out'/k
    for side in ['l','r']:
        prototype.boots(rack,side)
        for name in ('march_','greaves_'):
            key=name+side+'.glb'
            assert digest(OUT/k/key)==digest(rack.path/key)
        key='mercury_'+side
        assert rack.parts[key]==outfit(k)[key]
        source,old=mesh(OUT/k/(key+'.glb'))
        trial,new=mesh(rack.path/(key+'.glb'))
        assert np.array_equal(source['POSITION'][:-20],trial['POSITION'][:-90])
        assert np.array_equal(old[:-24],new[:-144])
        plate=OUT/k/('greaves_'+side+'.glb')
        before=surface(plate,source['POSITION'][-20:])
        after=surface(plate,trial['POSITION'][-90:]).reshape(10,9)
        assert np.all(np.isfinite(after))
        edge=np.r_[after[:,0],after[:,-1],after[0],after[-1]]
        assert (edge<-.30).all() and edge.min()>-.35,(k,edge)
        assert after.max()<3.4 and after.max()>3.1
        # Check interpolated perimeter every 2% of every edge.
        rows=trial['POSITION'][-90:].reshape(10,9,3)
        border=np.vstack([rows[0,:-1],rows[:-1,-1],rows[-1,::-1],rows[-2::-1,0]])
        perimeter=(border[:-1,None]+np.diff(border,axis=0)[:,None]*np.linspace(0.,1.,51)[None,:,None]).reshape(-1,3)
        gap=surface(plate,perimeter)
        assert np.all(np.isfinite(gap)) and gap.max()<=0.,(k,gap.min(),gap.max())
        report[key]={'triangles':len(new),'legacyMinimumGapMm':float(np.min(before)),
                'legacyOutsidePlate':int(np.sum(~np.isfinite(before))),'reliefMm':round(float(after.max()),3),
                'edgeMinMm':round(float(gap.min()),3),'edgeMaxMm':round(float(gap.max()),3),
                'samples':len(gap),'meshDigest':digest(rack.path/(key+'.glb'))}
    print(k,'was',round(min(before),2),'mm now',round(float(gap.min()),3),round(float(gap.max()),3))
    return report

def comparison():
    from types import SimpleNamespace
    blank=SimpleNamespace(pos=dict(base=O[None]),world=dict(base=I[None]))
    plate=Inspection()
    for j,theta in enumerate((0.,83.)):
        plate.yaw=ry(theta)
        for i,base in enumerate((OUT,TRIAL/'out')):
            plate.offset=np.array([-.388+.248*i+.528*j,0.,0.])
            for part in ['march_l','greaves_l','mercury_l']:
                src=Reader(base/ID/(part+'.glb'))
                plate.add(blank,src,prop=dict(bone='base',offset=O))
    plate.writer.save(TRIAL/'comparison.glb')

if __name__=='__main__':
    write(TRIAL/'fit.json',{k:make(k) for k in SOURCES})
    comparison()
