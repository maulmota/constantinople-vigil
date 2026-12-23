"""Ragna. Individual copper roots and centre-front throat clearance."""
from types import SimpleNamespace
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import gaussian_filter1d
from .fields import islands,unit
from Portraiture.portraits import update_shape
from tissue import gate,bell
from groom import Scalp
from anatomy import FIT

def clearance(d,f):
    x,y,z=d['POSITION'].T*1000.
    # Rotation can bring a point 14 mm to either side and 12 mm below
    # the centre mark under the narrowest section of mail.
    depth=8.45*bell(x,24.5)*bell(y-1388.2,18.5)
    depth*=gate((z-74.)/16.)*gate((y-1358.)/11.)*gate((1411.-y)/8.)
    mm=np.zeros_like(d['POSITION'])
    mm[:,2]=-depth
    # Pull in the underside of the throat as it folds toward the gorget
    # during knockdown. Keep the jaw, chin and their outer contour intact.
    uv=d['TEXCOORD_0']
    neck=(uv[:,0]<.24)&(uv[:,1]>.62)
    lift=2.48*bell(x,31.)*bell(y-1409.1,11.5)
    mm[:,1]=lift*gate((z-98.)/11.)*gate((1423.-y)/9.)*gate((145.-z)/10.)
    mm[~neck]=0.
    return update_shape(d,f,mm)

def skin_fit(guess,n,skin,triangles):
    """Locate a short normal ray on the real forehead instead of an ellipsoid."""
    q=skin[triangles]
    tree=cKDTree(q.mean(axis=1))
    p=guess.reshape(-1,3)
    ray=n.reshape(-1,3)
    ids=tree.query(p,24)[1]
    a=q[ids,0];u=q[ids,1]-a;v=q[ids,2]-a
    cr=np.cross(ray[:,None],v)
    det=(u*cr).sum(axis=2)
    safe=np.where(abs(det)>1e-8,det,1.)
    diff=p[:,None]-a
    s=(diff*cr).sum(axis=2)/safe
    p2=np.cross(diff,u)
    t=(ray[:,None]*p2).sum(axis=2)/safe
    dist=(v*p2).sum(axis=2)/safe
    contact=(s>-.001)&(t>-.001)&(s+t<1.001)&(abs(dist)<.56)&(abs(det)>1e-8)
    advance=np.where(contact,dist,-1.).max(axis=1)
    advance=np.where(advance<-.56,0.,advance)
    move=gaussian_filter1d(advance.reshape(guess.shape[:2]),.53,axis=1)
    return guess+n*move[:,:,None]

def roots(base,d,f,proof):
    rng=np.random.default_rng(64829)
    head=base.joints.index('head')
    skin,triangles=base.surface('Ragna_Skin')
    offset=np.array([0.,FIT['ragna'].eye_y,0.])
    local=skin['POSITION']*100.-offset
    scalp=Scalp(SimpleNamespace(name='ragna',local=local))
    p=d['POSITION']*100.-offset
    original=p.copy()
    col=d['COLOR_0']
    touched=0
    for ids in islands(p,f):
        if len(ids) not in (88,42,21):continue
        N=4 if len(ids)==88 else 3
        idx=ids.reshape(-1,N)[:3]
        points=p[idx]
        mid=points.mean(axis=1)
        rays=(mid-scalp.origin)/scalp.scale
        angle=np.arctan2(rays[:,0],rays[:,2])
        el=np.arctan2(rays[:,1],np.hypot(rays[:,0],rays[:,2]))
        dist=(el-scalp.line(angle))*10.
        if abs(angle[0])>1.235 or dist[0]>.18:continue
        _,normal=scalp.skull(angle,el)
        if len(ids)==21:
            # Draw the lowest coarse strip tips back along the scalp. Keep
            # the original asymmetric part, with a veil of much finer hairs
            # between it and the forehead.
            drift=np.clip(-dist[0]-.36,0.,.95)
            lift=drift*(.63+.10*np.sin(17.*angle[0]))*gate((1.06-abs(angle[0]))/.51)
            tangent=unit(np.gradient(mid,axis=0))
            mid+=lift*np.array([[1.],[.79],[.43]])*tangent
            taper=np.array([.43,.49,.75])
            drop=np.array([.04,.09,.035])*rng.uniform(.61,1.16)
        else:
            taper=np.array([.095,.64,.91])*rng.uniform(.86,1.05)
            drop=np.array([.12,.17,.07])*rng.uniform(.81,1.39)
        drift=np.sin(14.*angle[0])*.031+rng.uniform(-.053,.062)
        mid+=np.cross(normal,[0.,1.,0.])*drift*np.array([[1.],[.66],[.27]])
        moved=mid[:,None]+(points-p[idx].mean(axis=1)[:,None])*taper[:,None,None]
        moved-=normal[:,None]*drop[:,None,None]
        p[idx]=moved
        gain=np.array([.74,.48,.13])[:,None,None]
        target=np.array([.91,.465,.26])[None,None]*rng.uniform(.84,1.)
        col[idx,:3]+=gain*(target-col[idx,:3])
        touched+=1
    proof['temple_cards']=touched
    proof['roots_moved']=update_shape(d,f,(p-original)*10.)
    # Tiny irregular hairs flow up into the swept ridge. All of them share
    # the existing alpha atlas and stay in the Shaved material group.
    count,steps=365,9
    t=np.linspace(0.,1.,steps)[None,:]
    th=np.vstack([rng.uniform(-1.135,1.135,(288,1)),rng.uniform(-.48,.48,(count-288,1))])
    swirl=np.sin(th*15.)*.013+rng.uniform(-.027,.039,(count,1))
    turn=np.sign(th)*(.045+.023*np.abs(th))+rng.uniform(-.051,.059,(count,1))
    angle=th+turn*t+swirl*np.sin(t*np.pi)
    start=rng.uniform(-.131,-.024,(count,1))+.017*np.sin(19.*th+2.)
    u=start+t*rng.uniform(.195,.271,(count,1))
    plane=scalp.elevation(angle,u)
    root,n=scalp.skull(angle,plane,0.)
    root=skin_fit(root,n,local,triangles)
    seed=rng.uniform(.35,1.19,(count,1))
    height=-.027+.055*gate(t/.35)+(.09+.04*np.sin(t*6.+th*25.))*seed*np.sin(t*np.pi)
    height+=np.maximum(0.,scalp.lift(angle,u))*.76*gate((u+.032)/.15)
    points=root+n*height[:,:,None]
    tangent=unit(np.gradient(points,axis=1))
    lateral=unit(np.cross(tangent,n))
    facing=unit(np.cross(lateral,tangent))
    widths=rng.uniform(.008,.019,(count,1))*(.19+.81*gate((t+.03)/.43))
    strips=np.stack((points-lateral*widths[:,:,None],points+lateral*widths[:,:,None]),axis=2)
    normals=np.repeat(facing[:,:,None],2,axis=2)
    uv=np.zeros((count,steps,2,2))
    uv[:,:,:,0]=np.array([468.5,471.8])/1024.
    uv[:,:,:,1]=(128.6+11.4*t[:,:,None])/640.
    color=np.array([.58,.197,.071])+(1.-gate((t+.14)/.81))[:,:,None]*[.24,.17,.12]
    color=np.repeat((color*rng.uniform(.67,1.13,(count,1,1)))[:,:,None],2,axis=2)
    templates=(np.arange(0,steps*2-2,2)[:,None]+[0,1,2,2,1,3]).reshape(-1,3)
    check=strips.reshape(count,steps*2,3)[:,templates]
    normal=unit(np.cross(check[:,:,1]-check[:,:,0],check[:,:,2]-check[:,:,0]))
    valid=(normal*normals.reshape(count,steps*2,3)[:,templates[:,0]]).sum(axis=2).min(axis=1)>.45
    assert valid.sum()>.90*count
    count=int(valid.sum())
    length=count*steps*2
    extra={'POSITION':(strips[valid].reshape(length,3)+offset)*.01,
           'NORMAL':normals[valid].reshape(length,3),'TEXCOORD_0':uv[valid].reshape(length,2),
           'COLOR_0':np.c_[color[valid].reshape(length,3),np.ones(length)],
           'JOINTS_0':np.tile([head,0,0,0],(length,1)),
           'WEIGHTS_0':np.tile([1.,0.,0.,0.],(length,1))}
    base=len(d['POSITION'])
    for k in d:d[k]=np.concatenate((d[k],extra[k].astype(d[k].dtype)))
    ids=base+np.arange(count)[:,None,None]*(steps*2)+templates[None]
    proof['individual_hairs']=count
    return np.vstack((f,ids.reshape(-1,3)))
