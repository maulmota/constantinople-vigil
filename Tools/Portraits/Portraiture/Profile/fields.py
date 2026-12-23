"""Geometry utilities for folded cloth and swept hair."""
import numpy as np
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import connected_components

def unit(v):
    return v/np.maximum(1e-10,np.linalg.norm(v,axis=-1,keepdims=True))

def islands(v,idx,weld=0):
    if weld:
        _,remap=np.unique(np.round(v/weld),axis=0,return_inverse=True)
    else:
        remap=np.arange(len(v))
    t=remap[idx]
    n=remap.max()+1
    connect=csr_matrix((np.ones(t.size),(t.ravel(),np.roll(t,1,axis=1).ravel())),shape=(n,n))
    n,group=connected_components(connect,directed=False)
    group=group[remap]
    return [np.flatnonzero(group==i) for i in range(n)]
