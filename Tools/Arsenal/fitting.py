"""Small skin corrections on the old tunics, retaining their geometry and paint."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
HOME=Path(__file__).resolve().parent
PRIVATE=(HOME/'lab.py').exists()
if PRIVATE:
    import lab
    sys.path.append(str(lab.PROJECT/'Tools/Arsenal'))
from proof import Inspection
from posing import ramp,mix
from rigio import *
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
TARGET=(HOME/'fit' if PRIVATE else OUT)
if not PRIVATE and (HOME!=HERE or not TARGET.resolve().is_relative_to(HOME)):
    raise RuntimeError('Unexpected Arsenal location')
MATERIAL={'toxotes':('Indigo','Hide'),'kandelaptes':('Twill','Pinafore')}

def pieces(a,f,weld=1.e-5):
 p=a['POSITION']
 verts,ids=np.unique(np.round(p/weld).astype(int),axis=0,return_inverse=True)
 ids=ids.ravel()
 tri=ids[f]
 r=tri.ravel();c=np.roll(tri,1,axis=1).ravel()
 g=coo_matrix((np.ones(len(r)),(r,c)),shape=(len(verts),len(verts)))
 count,tags=connected_components(g,directed=False)
 return [np.flatnonzero(tags[ids]==n) for n in range(count)]

def weights(a,limit):
    result=np.zeros((len(a['POSITION']),len(limit.joints)))
    np.add.at(result,(np.arange(len(result))[:,None],a['JOINTS_0']),a['WEIGHTS_0'])
    return result

def write_back(a,r,i,P,W):
    j=np.argsort(-W,axis=1,kind='stable')[:,:4]
    w=np.take_along_axis(W,j,axis=1)
    w=w/w.sum(1,keepdims=True)
    assert np.min(w)>-1.e-7 and np.isfinite(P).all()
    a['POSITION'][i]=P
    a['WEIGHTS_0'][i]=np.maximum(w,0.)
    a['JOINTS_0'][i]=np.where(w>0,j,0)

def cloth(a,f,r):
    # The belt is fixed to the pelvis. Tuck both the sash and the top
    # garment folds inside its lower welt and feather into the old folds.
    groups=pieces(a,f)
    assert len(groups[4])==2149 and len(groups[7])==360
    u=weights(a,r)
    base=np.eye(1,len(r.joints),r.joints.index('pelvis'))[0]
    for ix in (2,3,4,5,6,7):
        ids=groups[ix]
        p=a['POSITION'][ids].copy()
        x,y,z=p.T
        local=y-np.maximum(z,0.)*.114
        h=local-.997
        envelope=ramp(h,-.084,-.008)*(1.-ramp(h,.055,.096))
        if ix==4:
            envelope=1.-ramp(h,.028,.076)
        R=np.stack((x,z-.014),1)
        radius=norm(R/[.158,.139])
        # Maintain the topography of the gathers that remain visible below.
        wanted=radius-np.maximum(0.,radius-(.936 if ix==4 else .948))*envelope
        p[:,[0,2]]=R*(wanted/radius)[:,None]+[0,.014]
        mixin=envelope*(.85 if ix==4 else 1.)
        W=mix(u[ids],base,mixin)
        write_back(a,r,ids,p,W)

def rings(a,group):
    uv=a['TEXCOORD_0']
    vals=np.rint(uv[group,1]*1.e4)
    rows=[]
    for vv in np.unique(vals):
        idx=group[vals==vv]
        rows.append(idx[np.argsort(uv[idx,0])])
    assert len(rows)==25
    return rows

def quiver_strap(a,f,r):
    # Its two four-sided rolled welts followed opposite edges of a twisted
    # original mesh. Match each rail to one unbroken edge of the flat strip.
    groups=pieces(a,f)
    assert [len(groups[i]) for i in (54,56,67)]==[125,107,125]
    left,strap,right=[rings(a,groups[i]) for i in (54,56,67)]
    p=a['POSITION']
    W=weights(a,r)
    axis=np.array([0.,1.31,.019])
    st=[.109,.112,.114,.115,.111,.109,.108,.105,.098,.098]
    # Radius in the y-z shoulder section and the outer edge allowance.
    curve=[.120,.132,.143,.148,.149,.149,.152,.149,.140,.133]
    bevel=[-.006,-.004,-.004,-.005,-.003,-.003,-.002,.0,.002,-.004]
    # The sleeve is bound to the arm. Give progressive clavicle influence
    # to the strap over its crest, preserving both anchored ends.
    crown=[.05,.15,.22,.24,.26,.26,.25,.21,.125,.04]
    for i,(rimA,row,rimB) in enumerate(zip(left,strap,right)):
        if i>22:continue
        ends=p[row[[0,-1]]].copy()
        oldA=p[rimA[:4]].mean(0)
        oldB=p[rimB[:4]].mean(0)
        centre=ends.mean(0)
        assert norm(centre-(oldA+oldB)*.5)<1.e-5
        if i<9:
            # Swap both edges on the back and ease over the tunic fold.
            rim1,rim2=oldB,oldA
            if i>=4:
                ease=[.003,.007,.012,.013,.009][i-4]
                rim1=rim1-Z*ease
                rim2=rim2-Z*ease
        elif i<=18:
            q=i-9
            N=unit((centre-axis)*[0.,1.,1.])
            core=axis+N*curve[q]+X*st[q]
            rim1=core+.0178*X+N*bevel[q]
            rim2=core-.0178*X-N*bevel[q]
            rim2+=Z*[0.,0.,0.,0.,0.,.002,.006,.011,.009,.006][q]
        else:
            # Bring the strap in front of the existing stitched waist band.
            rim1=oldA+Z*[.0,.001,.003,.006][i-19]
            rim2=oldB+Z*[.0,.008,.018,.004][i-19]
        for ring,mid,old in [(rimA,rim1,oldA),(rimB,rim2,oldB)]:
            p[ring]=p[ring]+mid-old
        u=a['TEXCOORD_0'][row,0]
        p[row]=mix(rim1,rim2,(u-u.min())/(u.max()-u.min()))
        if 9<=i<=18:
            idx=np.r_[row,rimA,rimB]
            ratio=crown[q]*np.clip(1.+18.*(p[idx,0]-st[q]),.55,1.55)
            weight=W[idx].copy()
            weight[:,r.joints.index('spine_03')]-=ratio
            weight[:,r.joints.index('clavicle_l')]+=ratio
            write_back(a,r,idx,p[idx],weight)
    # The replacement strip is continuous and faces outwards on both sides.
    # The leather gorget was partially behind the blue tunic. Turn the
    # same strip back over the opening with a narrow rounded gold border.
    collar=groups[79]
    assert len(collar)==197
    us=a['TEXCOORD_0'][collar,0]
    for u in np.unique(us):
        ids=collar[us==u]
        T=(u-.5)*TAU
        x,z=np.sin(T),np.cos(T)
        anterior=max(z,0.)
        H=p[ids,1]
        q=(H.max()-H)/np.ptp(H)
        drop=.014+.005*anterior+.009*anterior**28
        arc=np.sin(np.pi*q)*.0019
        # Fold the top rim back into the nape so it cannot float outside
        # the scarf in profile when the neck bows over the trigger.
        seam=(1.-ramp(z,.08,.89))*(1.-q)**4
        p[ids,1]=1.459+.005*abs(x)-q*drop
        p[ids,0]=x*(.081+.012*q+arc-.027*seam)
        p[ids,2]=.012+.009*seam+z*(.090+q*(.009+.007*anterior)+arc-.036*seam)
    return np.r_[groups[56],collar]

def tailor(a,f,r,n):
    # Keep the warm linen under the apron and the apron inside its belt.
    # The original right-side gather formed a sharp point at the side seam.
    groups=pieces(a,f)
    assert len(groups[1])==(1107 if n=='Twill' else 263)
    base=np.eye(1,len(r.joints),r.joints.index('pelvis'))[0]
    u=weights(a,r)
    ids=groups[1]
    p=a['POSITION'][ids].copy()
    x,y,z=p.T
    local=y-.087*np.maximum(z,0.)
    R=np.stack((x,z-.020),1)
    radius=norm(R/[.219,.193])
    taper=1.-ramp(local,1.006,1.079)
    if n=='Twill':
        target=.918+.042*ramp(local,.982,1.034)
        tucked=np.minimum(radius,target)
        # A small inset behind the front panel preserves its surface all
        # the way to the old belt hooks and a hand's width up the bib.
        inset=(1.-ramp(y,1.043,1.161))*ramp(z,.095,.185)
        p[:,[0,2]]=R*mix(np.ones((len(R),1)),(tucked/radius)[:,None],taper)+[.0,.020]
        p[:,2]-=inset*.006
    else:
        target=.944+.096*ramp(local,.977,1.023)
        tucked=np.minimum(radius,target)
        p[:,[0,2]]=R*mix(np.ones((len(R),1)),(tucked/radius)[:,None],taper)+[.0,.020]
    weight=1.-ramp(local,.973,1.028)
    write_back(a,r,ids,p,mix(u[ids],base,weight))

def fit_normals(a,original,f,ribbon=None):
    p=a['POSITION']
    normal=a['NORMAL']
    def local(P):
        u,v,w=P[f].transpose(1,0,2)
        out=np.zeros(P.shape,dtype=float)
        face=np.cross(v-u,w-u)
        for ids in f.T:np.add.at(out,ids,face)
        return unit(out)
    old=local(original);new=local(p)
    same=(norm(p-original)<1.e-7)
    cand=normal+new-old
    accept=~same&(norm(cand)>.01)
    normal[accept]=unit(cand[accept])
    if ribbon is not None:normal[ribbon]=new[ribbon]
    normal[:]=unit(normal)

def rebuild(kind):
    r=rig(kind)
    target=TARGET/kind
    target.mkdir(parents=True,exist_ok=True)
    x=Inspection()
    x.writer=Writer(r)
    extras={}
    for n,a,f,b in r.meshes():
        if n not in MATERIAL[kind]:continue
        assert n not in extras
        original=a['POSITION'].copy()
        a={k:v.copy() for k,v in a.items()}
        ribbon=None
        if n=='Hide':ribbon=quiver_strap(a,f,r)
        if n=='Indigo':cloth(a,f,r)
        if kind=='kandelaptes':tailor(a,f,r,n)
        fit_normals(a,original,f,ribbon)
        mat=x.transfer(r,b)
        x.writer.mesh(n,mat,a['POSITION'],a['NORMAL'],a['TEXCOORD_0'],a['COLOR_0'],f,a['JOINTS_0'],a['WEIGHTS_0'])
        extras[n]=len(f)
    assert set(extras)==set(MATERIAL[kind])
    x.writer.save(target/'dress.glb')
    # This study is independent of the new alternate motion tracks.
    files=read(OUT/kind/'grips.json')
    files['hide']=sorted(set(files.get('hide',[]))|set(MATERIAL[kind]))
    write(target/'grips.json',files)
    print(kind,extras,digest(target/'dress.glb')[:16])
if __name__=='__main__':
    for entry in sys.argv[1:] or MATERIAL:rebuild(entry)
