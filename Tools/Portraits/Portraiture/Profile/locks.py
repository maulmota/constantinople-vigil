"""Chestnut side locks with curved 3D sections and a directional fibre surface."""
import numpy as np
import cv2
from scipy.interpolate import CubicSpline
from .fields import islands,unit
from tissue import gate,bell
cv2.setNumThreads(2)

def expression(d,f):
    """Release the downward pinch of each mouth corner, keeping the lips closed."""
    from Portraiture.portraits import update_shape
    x,y,z=d['POSITION'].T*1000.
    y=y-1594.
    side=np.tanh(x/10.)
    mask=gate((z-128.)/13.)*gate((41.-abs(x))/10.)*gate((-42.-y)/8.)*gate((y+97.)/9.)
    corner=bell(abs(x)-23.,9.7)*bell(y+67.,8.4)
    midway=bell(x,16.)*bell(y+67.,10.)
    lower=bell(x-2.,14.)*bell(y+71.,6.)
    mm=np.stack([.47*side*corner+.15*side*midway,
                 (1.79+.29*side)*corner-.52*midway-.44*lower,
                 .41*midway+.3*lower+.11*side*corner],axis=1)*mask[:,None]
    return update_shape(d,f,mm)

def eyes(donor,out):
    """Her dark chestnut rings retain an uneven, warm lower crescent."""
    from finish import pupil
    iris=pupil('eudokia')
    # Retain a single small bright reflection beside the moving tear film.
    glint=gate((iris[:,:,2]-52.)/98.)
    tint=np.array([.79,.71,.75])
    iris*=tint+(1.-tint)*glint[:,:,None]
    mat=donor.material('Chestnut')
    mat.pop('doubleSided',None)
    p=mat['pbrMetallicRoughness']
    p.update(baseColorTexture=out.texture('deep_chestnut',iris,97),roughnessFactor=.82)
    return mat

def pbr(out,m):
    rng=np.random.default_rng(626193)
    w,h=1024,1024
    y,x=np.mgrid[0:h,0:w].astype('f')
    v=y*(2*np.pi/h)
    shift=1.05*np.sin(v)+1.8*np.sin(v*3+.25*np.sin(x*.01227))
    grain=np.zeros_like(x)
    for period,weight in [(2,.14),(5,.19),(13,.07),(39,.039)]:
        row=rng.normal(0.,1.,(1,int(w/period))).astype('f')
        ix=(x+shift)*(row.shape[1]/w)
        layer=cv2.remap(row,ix,np.zeros_like(ix),cv2.INTER_CUBIC,borderMode=cv2.BORDER_WRAP)
        grain+=weight*layer
    stripe=.85+.045*np.cos(v*3+x*.01227)+.05*np.sin(v*2-x*.006136)
    fibre=.68*grain+stripe-.075
    pigment=np.clip(fibre,.35,1.)[:,:,None]*np.array([255.,244.,230.])
    orm=np.zeros_like(pigment)
    orm[:,:,0]=241.+10.*grain
    orm[:,:,1]=179.-23.*grain-7.*np.sin(v*2+x*.006136)
    dv,du=np.gradient(grain)
    normal=unit(np.stack([-du*1.05,dv*2,np.ones_like(du)],axis=2))*127.5+127.5
    p=m['pbrMetallicRoughness']
    p['baseColorTexture']=out.texture('chestnut',pigment,94)
    p['metallicRoughnessTexture']=out.texture('fibre_orm',orm,93)
    m['occlusionTexture']={**p['metallicRoughnessTexture'],'strength':.55}
    m['normalTexture']={**out.texture('fibre_normal',normal,96),'scale':.74}
    p.update(baseColorFactor=[1.,1.,1.,1.],metallicFactor=0.,roughnessFactor=1.)

def path(points,samples):
    points=np.asarray(points,dtype=float)
    intervals=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(points,axis=0),axis=1))]
    return CubicSpline(intervals,points,bc_type='natural')(np.linspace(0.,intervals[-1],samples))

def axes(p):
    along=unit(np.gradient(p,axis=0))
    anchor=unit((p-[0.,-6.,48.])*[1.,.15,1.])
    across=unit(np.cross(along,anchor))
    n=unit(np.cross(across,along))
    return along,across,n

def braid_filaments(d,triangles,rng):
    """Trace fine highlights on the three original moving plait strands.

    Barycentric interpolation carries the artist's skinning over the full run.
    This keeps every curve attached at the neck and across the turning shoulder.
    """
    from scipy.spatial import Delaunay
    from scipy.ndimage import gaussian_filter1d
    v=d['POSITION']*1000.
    strands=0
    for group in islands(v,triangles):
        if len(group)<300:continue
        uv=d['TEXCOORD_0'][group]
        xyz=v[group]
        normal=d['NORMAL'][group]
        joints=np.unique(d['JOINTS_0'][group][d['WEIGHTS_0'][group]>.001])
        weight=np.stack([np.sum((d['JOINTS_0'][group]==j)*d['WEIGHTS_0'][group],axis=1) for j in joints],axis=1)
        # Walk the continuous original strand chart. The edges contain gaps
        # from decimation, so the strand interpolates adjacent UV samples.
        hull=Delaunay(uv)
        steps=71
        t=np.linspace(.001,.991,steps)[:,None]
        for k in range(14):
            phase=rng.uniform(0.,np.pi*2)
            u=.044+.912*(k+.45)/14.+.021*np.sin(t*13.+phase)+.014*np.cos(t*29.+phase*2.)
            samples=np.hstack([u,t*uv[:,1].max()])
            simplex=hull.find_simplex(samples)
            if np.any(simplex<0):continue
            tm=hull.transform[simplex]
            uvw=np.einsum('ijk,ik->ij',tm[:,:2],samples-tm[:,2])
            w=np.c_[uvw,1.-uvw.sum(axis=1)]
            cells=hull.simplices[simplex]
            def sample(a):return np.einsum('ij,ijk->ik',w,a[cells])
            roots=gaussian_filter1d(sample(xyz),.71,axis=0,mode='nearest')
            n=unit(gaussian_filter1d(sample(normal),.61,axis=0,mode='nearest'))
            directions=unit(np.gradient(roots,axis=0))
            lateral=unit(np.cross(directions,n))
            normalized=unit(np.cross(lateral,directions))
            height=rng.uniform(.52,2.28)+.87*np.sin(t*32.+phase)+.37*np.sin(t*12.+phase*.7)
            p=roots+n*height+lateral*(1.48*np.sin(t*27.+phase*.5))
            widths=rng.uniform(.17,.42)*(1.-.85*gate((t-.9)/.1))*(.84+.16*np.sin(t*19.+phase))
            ribbon=np.stack((p-lateral*widths,p+lateral*widths),axis=1)
            normals=np.repeat(normalized[:,None],2,axis=1)
            a=ribbon.reshape(-1,3)
            local=(np.arange(0,steps*2-2,2)[:,None]+[0,1,2,2,1,3]).reshape(-1,3)
            points=a[local]
            face=unit(np.cross(points[:,1]-points[:,0],points[:,2]-points[:,0]))
            score=(face*normals.reshape(-1,3)[local].mean(axis=1)).sum(axis=1)
            ok=score.reshape(-1,2).min(axis=1)>.08
            # At a twist that reverses the ribbon, tuck and restart its end.
            for run in np.split(np.flatnonzero(ok),np.flatnonzero(np.diff(np.flatnonzero(ok))!=1)+1):
                if len(run)<4:continue
                rows=np.arange(run[0],run[-1]+2)
                scores=sample(weight)[rows]
                ids=np.argsort(-scores,axis=1)[:,:4]
                influence=np.take_along_axis(scores,ids,axis=1)
                influence=np.maximum(0.,influence)
                influence/=influence.sum(axis=1,keepdims=True)
                offset=rng.uniform(.03,.94)
                st=np.stack(np.broadcast_arrays([offset,offset+.021],samples[rows,1:]),axis=2)
                color=np.array([.153,.084,.046])*rng.uniform(.58,1.58)*(.83+.17*np.cos(t[rows]*16.+phase))
                yield ribbon[rows]-[0.,1594.,0.],normals[rows],st,np.repeat(color[:,None,:],2,axis=1),(
                    np.repeat(joints[ids],2,axis=0),np.repeat(influence,2,axis=0))
                strands+=1
    assert strands>23

def braid_curvature(d,faces,verts,offset):
    """Round the three plait strands. Never connect the strands or their charts.

    The midpoint of each original edge uses the cubic Hermite position
    through the two endpoint tangent planes. Interpolated influences let
    the new points accompany the same moving shoulder and braid joints.
    """
    p=d['POSITION']
    strand=np.zeros(len(p),bool)
    for ids in islands(p,faces):
        if len(ids)>300:strand[ids]=True
    which=strand[faces].all(axis=1)
    tri=faces[which]
    assert len(tri)==1728
    edges=np.sort(tri[:,[[0,1],[1,2],[2,0]]],axis=2).reshape(-1,2)
    edges,inverse=np.unique(edges,axis=0,return_inverse=True)
    pair=p[edges]
    delta=pair[:,1]-pair[:,0]
    n=d['NORMAL'][edges]
    slope=np.sum(delta[:,None]*n,axis=2)[:,:,None]*n
    bulge=(slope[:,1]-slope[:,0])*.125
    bulge*=np.minimum(1.,.0018/np.maximum(1.e-9,np.linalg.norm(bulge,axis=1)[:,None]))
    a,b,c=tri.T
    ab,bc,ca=inverse.reshape(-1,3).T+offset
    refined=np.stack([[a,ab,ca],[ab,b,bc],[ca,bc,c],[ab,bc,ca]],axis=0).transpose(2,0,1).reshape(-1,3)
    # The original decimated plait has a few acute wedges at the inside
    # bends. Reduce curvature where it turns a child triangle too far.
    # Treat both sides of a split UV seam as one geometric edge.
    mid=pair.mean(axis=1)
    _,shared=np.unique(np.round(mid,7),axis=0,return_inverse=True)
    shared=shared.ravel()
    def facet(v):
        return unit(np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0]))
    original=np.repeat(facet(p[tri]),4,axis=0)
    for _ in range(10):
        pts=np.concatenate((p,mid+bulge))
        simple=np.where(refined>=offset,refined-offset+len(p),refined)
        face=facet(pts[simple])
        acute=(face*original).sum(axis=1)<.73
        if not acute.any():break
        touched=refined[acute]-offset
        restrict=np.unique(shared[touched[touched>=0]])
        bulge[np.isin(shared,restrict)]*=.55
    assert not acute.any()
    # Resolve the few interpolated tangents pointing through an inside
    # bend, without changing a single normal on the original guides.
    norms=unit(n.mean(axis=1))
    adjusted=refined>=offset
    for _ in range(40):
        local=np.concatenate((d['NORMAL'],norms))[simple]
        align=(local.mean(axis=1)*face).sum(axis=1)
        if align.min()>.01:break
        amount=np.maximum(0.,.08-align)*3./adjusted.sum(axis=1)
        force=np.repeat((face*amount[:,None])[:,None],3,axis=1)
        delta=np.zeros_like(norms)
        np.add.at(delta,shared[refined[adjusted]-offset],force[adjusted])
        norms=unit(norms+delta[shared])
    assert align.min()>0.
    extra={'POSITION':mid+bulge,
           'NORMAL':norms,
           'COLOR_0':d['COLOR_0'][edges].mean(axis=1),
           'TEXCOORD_0':d['TEXCOORD_0'][edges].mean(axis=1)}
    joints=d['JOINTS_0'][edges]
    w=d['WEIGHTS_0'][edges]
    names=np.unique(joints[w>.00001])
    weight=np.stack([np.sum(w*(joints==k),axis=(1,2))*.5 for k in names],axis=1)
    active=np.argsort(-weight,axis=1)[:,:4]
    weight=np.take_along_axis(weight,active,axis=1)
    assert weight.sum(axis=1).min()>.9999
    extra['WEIGHTS_0']=weight/weight.sum(axis=1,keepdims=True)
    extra['JOINTS_0']=names[active]
    for k in d:verts[k].append(extra[k].astype(d[k].dtype))
    return np.vstack([faces[~which],refined])

def released(add):
    """Escaped curls catch the key light separately from the heavier plait.

    Start inside the scarf at the temples. On the braid side two locks
    cross behind the ear and a third softer curl blows across the edge.
    """
    rng=np.random.default_rng(139268)
    paths=[
        (2.35,8,[(-62,31,118),(-72,17,113),(-77,10,110),(-80,1,111),(-89,-8,105),(-97,-15,97),(-100,-21,90),(-99,-28,87),(-91,-39,83),(-85,-49,81),(-83,-60,79),(-87,-70,74),(-95,-80,71),(-96,-86,70),(-91,-91,65),(-86,-97,57)]),
        (1.02,6,[(-67,24,118),(-76,12,108),(-81,4,108),(-86,-6,107),(-96,-14,103),(-104,-18,98),(-108,-26,91),(-108,-34,82),(-106,-42,81),(-99,-51,83),(-94,-59,85),(-94,-66,87),(-97,-73,82),(-104,-80,75),(-114,-87,71),(-119,-98,68),(-119,-106,66)]),
        (1.17,5,[(-76,15,101),(-82,1,99),(-92,-9,97),(-95,-18,91),(-94,-25,87),(-90,-30,89),(-86,-36,91),(-87,-43,89),(-92,-47,88),(-99,-51,85),(-108,-55,80),(-113,-61,76),(-114,-67,70),(-107,-75,67),(-102,-78,65)]),
        (1.55,5,[(62,27,120),(70,19,117),(75,11,114),(75,2,111),(78,-5,108),(83,-10,106),(90,-14,99),(94,-22,89),(94,-29,82),(92,-34,78),(86,-40,75),(83,-47,74),(85,-55,70),(88,-58,67)]),
        (.72,3,[(76,12,104),(80,1,107),(84,-8,103),(90,-14,98),(96,-19,90),(99,-26,80),(98,-32,76),(94,-38,71),(92,-47,70),(91,-56,69),(93,-66,62),(90,-74,55)])]
    total=0
    for i,(width,number,guide) in enumerate(paths):
        count=38 if i<3 else 27
        p=path(guide,count)
        t=np.linspace(0.,1.,count)[:,None]
        _,side,n=axes(p)
        angle=np.linspace(0.,2.*np.pi,7)[None,:,None]
        turn=.45*np.cos(t*9.+i*2.)
        a=side*np.cos(turn)+n*np.sin(turn)
        b=n*np.cos(turn)-side*np.sin(turn)
        radius=width*(.38+.62*gate(t/.3))*(.075+.925*gate((1.-t)/.77))
        s=a[:,None]*np.sin(angle)
        z=b[:,None]*np.cos(angle)
        shell=p[:,None]+(s+.62*z)*radius[:,:,None]
        ns=unit(.62*s+z)
        origin=rng.uniform(.02,.74)
        uv=np.stack(np.broadcast_arrays(origin+angle[:,:,0]*.034,t),axis=2)
        tone=np.array([.079,.039,.024])*(.64+.36*gate(t/.32))
        add(shell,ns,uv,tone[:,None,:]*(.91+.09*np.cos(angle)))
        for j in range(number):
            phase=rng.uniform(0.,2.*np.pi)
            turn=rng.uniform(-1.38,1.38)+.85*np.sin(t*13.+phase)
            strand=a*np.sin(turn)+b*np.cos(turn)
            lift=rng.uniform(.9,2.4)+np.sin(phase+t*10.)
            release=gate((t-.10)/.56)
            offset=rng.uniform(.6,2.4) if j>1 else rng.uniform(3.4,6.8)
            q=p+strand*(radius*.82+lift*release)
            q+=side*release*(offset*np.sin(phase+t*13.))
            q+=n*release*(2.5*np.sin(phase*.32+t*8.))
            _,across,up=axes(q)
            w=rng.uniform(.12,.3)*(.12+.88*gate((1.-t)/.56))
            sheet=np.stack((q-across*w,q+across*w),axis=1)
            normal=np.repeat(up[:,None],2,axis=1)
            u=rng.uniform(.03,.89)
            uv=np.stack(np.broadcast_arrays([u,u+.011],t*.87),axis=2)
            pigment=np.array([.14,.076,.039])*rng.uniform(.7,1.86)*(.62+.38*gate(t/.43))
            add(sheet,normal,uv,np.repeat(pigment[:,None,:],2,axis=1))
            total+=1
    return dict(swept=len(paths),fine=total)

def archer(base,out,d,f,m,proof):
    pbr(out,m)
    rng=np.random.default_rng(49885)
    v=d['POSITION']*1000.
    v[:,1]-=1594.
    # The original flyaways use only a few large triangles per kink. Keep
    # the skinned braid and scalp intact. Replace the rigid temple fibres only.
    head=base.joints.index('head')
    omit=np.zeros(len(v),bool)
    count=0
    for ids in islands(v,f):
        pts=v[ids]
        rigid=np.all(np.sum(d['WEIGHTS_0'][ids]*(d['JOINTS_0'][ids]==head),axis=1)>.999)
        if rigid and len(ids)<50 and pts[:,1].max()>-18 and pts[:,2].max()>88:
            omit[ids]=True
            count+=1
    keep=~omit[f]
    assert np.all(keep.any(axis=1)==keep.all(axis=1))
    good,ix=np.unique(f[keep.all(axis=1)],return_inverse=True)
    old=np.asarray(ix).reshape(-1,3)
    for key in d:d[key]=d[key][good].copy()
    original=d['COLOR_0'][:,:3]
    original[:]=np.clip(original*[1.43,1.62,1.31]+[.011,.007,.0035],.004,.36)
    verts={key:[d[key]] for key in d}
    indices=[old]
    start=len(good)
    def add(p,n,uv,rgb,weights=None):
        nonlocal start
        r,c=p.shape[:2]
        assert p.shape==n.shape==rgb.shape and uv.shape==(r,c,2)
        length=r*c
        pos=(p.reshape(-1,3)+[0.,1594.,0.])*.001
        arr={'POSITION':pos,'NORMAL':n.reshape(-1,3),'TEXCOORD_0':uv.reshape(-1,2),
             'COLOR_0':np.c_[rgb.reshape(-1,3),np.ones(length)],'JOINTS_0':np.tile([head,0,0,0],(length,1)),
             'WEIGHTS_0':np.tile([1.,0.,0.,0.],(length,1))}
        if weights is not None:
            arr['JOINTS_0'],arr['WEIGHTS_0']=weights
        for key in verts:verts[key].append(arr[key].astype(d[key].dtype))
        a=(np.arange(r-1)[:,None]*c+np.arange(c-1)[None,:]).reshape(-1,1)
        indices.append((a+[0,1,c,c,1,c+1]).reshape(-1,3)+start)
        start+=length

    # Each temple has its own parting and slightly different interlocking
    # curves. The lower locks tuck behind the visible ear or turn into braid.
    paths=[
        (3.2,[(7,54,147),(28,45,143),(43,38,137),(57,30,130),(66,22,121),(72,10,113),(76,0,104),(80,-15,95),(82,-27,87),(78,-39,82),(79,-52,74),(80,-64,66)]),
        (5.6,[(19,51,147),(45,39,137),(63,28,125),(73,18,115),(77,4,105),(81,-13,91),(86,-19,77),(88,-28,62),(87,-41,55),(83,-58,49),(74,-78,43)]),
        (4.1,[(32,47,142),(54,36,135),(70,27,123),(77,16,111),(83,3,103),(88,-7,90),(89,-13,77),(86,-19,63),(85,-27,49),(90,-39,36),(89,-53,31)]),
        (3.7,[(45,39,139),(65,30,128),(78,16,112),(86,5,101),(91,-5,85),(92,-14,70),(94,-22,57),(94,-37,40),(90,-46,27),(87,-69,21)]),
        (1.3,[(13,52,149),(29,43,146),(43,37,139),(57,28,132),(65,23,125),(69,16,119),(71,10,116),(71,5,114),(73,-2,113),(76,-9,109),(76,-18,106)]),
        (3.4,[(73,20,111),(76,8,107),(79,-6,104),(79,-19,101),(81,-31,96),(82,-46,89),(79,-59,85),(74,-69,83),(69,-75,81),(66,-85,73),(64,-105,65)]),
        (3.7,[(78,15,111),(80,4,107),(81,-17,98),(84,-31,85),(84,-43,85),(83,-59,81),(79,-67,75),(76,-77,73),(77,-90,71),(70,-103,66),(69,-117,57)]),
        (2.2,[(77,12,107),(74,3,113),(77,-12,111),(77,-27,102),(80,-42,96),(77,-55,90),(73,-63,90),(70,-78,88),(65,-91,81),(60,-95,71)]),
        (1.6,[(82,9,101),(84,0,97),(83,-16,96),(88,-28,85),(88,-39,76),(91,-49,71),(87,-58,66),(85,-78,67),(80,-94,58)]),
    ]
    tresses=filaments=0
    for sign in [-1,1]:
        for i,(width,guide) in enumerate(paths):
            samples=27 if i<4 else 22 if i==4 else 17
            t=np.linspace(0.,1.,samples)[:,None]
            p=path(guide,samples)
            phase=rng.uniform(-np.pi,np.pi)
            p+=np.c_[.65*np.cos(phase+t*10.),1.1*np.sin(t*11.+phase),1.2*np.sin(t*12.+phase)]*np.sin(t*np.pi)
            if sign<0:
                p+=np.c_[1.9*np.sin(t*7.),2.*np.sin(t*7.5+.4),1.5*np.cos(t*6.4)]
            # Tuck the crownward tips behind the lower selvage. The red cloth
            # sits closer to the scalp on the side opposite her cheek scar.
            tuck=gate((p[:,0]-58.)/16.)*gate((p[:,1]+5.)/17.)
            p[:,2]-=tuck*(5.8 if sign<0 else 3.9)
            p[:,0]-=tuck*(2.5 if sign<0 else 1.8)
            p[:,0]*=sign
            _,s,n=axes(p)
            radius=width*(.22+.78*gate(t/.34))*(1.-.96*gate((t-.56)/.44))
            side=np.linspace(0.,2*np.pi,8)[None,:,None]
            tilt=rng.uniform(-.16,.16)+.25*np.sin(t*7.+phase)
            a=np.cos(tilt)*s+np.sin(tilt)*n
            b=np.cos(tilt)*n-np.sin(tilt)*s
            u=np.sin(side)*a[:,None]
            v=.75*np.cos(side)*b[:,None]
            shell=p[:,None]+radius[:,:,None]*(u+v)
            ns=unit(u+v/.5625)
            baseU=rng.uniform(.03,.68)
            uv=np.stack(np.broadcast_arrays(baseU+side[:,:,0]/(2*np.pi)*.25,t*1.2),axis=2)
            tone=np.array([.076,.037,.019])*rng.uniform(.82,1.2)*(.78+.22*np.sin(t*np.pi))
            colors=tone[:,None,:]*(.8+.18*np.cos(side))
            add(shell,ns,uv,colors)
            tresses+=1
            for j in range(7 if i<5 else 4):
                offset=rng.uniform(-1.38,1.38)
                curl=rng.uniform(8.,16.)
                bend=rng.uniform(0.,np.pi*2.)
                field=(offset+.24*np.sin(t*curl+bend))
                direction=a*np.sin(field)+b*np.cos(field)
                elevation=rng.uniform(.35,1.8)
                release=gate((t-.48)/.52)*rng.uniform(1.,4.2)
                q=p+direction*(radius*.86+elevation*np.sin(np.pi*t)+release)
                q+=s*(.48*np.sin(t*curl+bend)*np.sin(np.pi*t)+release*np.sin(t*curl*.62+bend))
                _,across,up=axes(q)
                tip=(1.-.9*gate((t-.49)/.51))
                w=rng.uniform(.12,.32)*tip
                sheet=np.stack((q-across*w,q+across*w),axis=1)
                normal=np.repeat(up[:,None],2,axis=1)
                origin=rng.uniform(.05,.96)
                uv=np.stack(np.broadcast_arrays([origin,origin+.008],t*.94),axis=2)
                col=np.array([.106,.055,.029])*rng.uniform(.69,1.86)*(.67+.33*gate(t/.44))
                add(sheet,normal,uv,np.repeat(col[:,None,:],2,axis=1))
                filaments+=1
    braids=0
    for patch in braid_filaments(d,old,rng):
        add(*patch)
        braids+=1
    proof['loose']=released(add)
    indices[0]=braid_curvature(d,old,verts,start)
    for key in d:d[key]=np.concatenate(verts[key])
    faces=np.vstack(indices)
    assert np.isfinite(d['NORMAL']).all() and np.isclose(np.linalg.norm(d['NORMAL'],axis=1),1.,atol=.002).all()
    proof['locks']=dict(original_rigid_strips_removed=count,original_core_vertices=len(good),
                        temple_locks=tresses,filaments=filaments,braid_ribbons=braids,triangles=len(faces))
    return faces
