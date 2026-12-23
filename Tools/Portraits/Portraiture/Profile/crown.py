"""Sew the exposed centre of the lamplighter's headcloth at its original UV seam."""
import numpy as np

def close(d,f):
    # The original two apex loops cross themselves and leave the top open.
    # Fit nested gathered circles to their UV angles. Every outer drape,
    # armature weight and surviving texture coordinate stays in place.
    p=d['POSITION']
    uv=d['TEXCOORD_0']
    n=d['NORMAL']
    loops=(np.arange(1396,1423),np.arange(1423,1446))
    for ix,rise,radius in zip(loops,[136.92,137.34],[11.32,1.74]):
        assert np.allclose(uv[ix,1],uv[ix[0],1])
        assert np.allclose(uv[ix[[0,-1]],0],[0.,1.9])
        angle=uv[ix,0].astype(float)*(np.pi*2/1.9)
        angle[-1]=0.
        x=-np.sin(angle)
        z=-np.cos(angle)
        r=radius*(1.+.034*np.cos(4.*angle))
        h=rise+radius*.026*np.cos(3.*angle-.18)
        p[ix]=np.c_[-6.56+x*r,1523.+h,21.4+z*r]*.001
        shade=np.c_[x*radius*.008,np.ones(len(ix)),z*radius*.007]
        n[ix]=shade/np.linalg.norm(shade,axis=1,keepdims=True)
    first=loops[-1][:-1]
    tips={k:v[first].copy() for k,v in d.items()}
    tips['POSITION'][:]=[-.00656,1.66041,.0214]
    tips['NORMAL'][:]=[0.,1.,0.]
    # Split the UV pole per wedge. A single texture coordinate stretches
    # the whole weave into the seam on the back of the headcloth.
    tips['TEXCOORD_0'][:,0]=.5*(uv[first,0]+uv[first+1,0])
    tips['TEXCOORD_0'][:,1]+=.0063
    for k in d:d[k]=np.vstack((d[k],tips[k]))
    fan=np.column_stack((first,first+1,len(p)+np.arange(len(first))))
    faces=np.vstack((f,fan))
    sel=faces[(faces>=1396).any(axis=1)&((faces<1446).all(axis=1)|(faces>=len(p)).any(axis=1))]
    v=d['POSITION'][sel]*1000.
    normals=np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0])
    assert np.min(normals[:,1]/np.linalg.norm(normals,axis=1))>.65
    return faces
