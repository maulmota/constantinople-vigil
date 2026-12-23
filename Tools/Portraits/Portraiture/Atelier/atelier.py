"""Add the curl or fillet study to a fresh face with original material bindings."""
from copy import deepcopy
import numpy as np
import portrait_gltf as pg
from Portraiture.portraits import copy_material

def author(name,base):
    if name=='niketas':
        from .waves import hairstyle
    elif name=='irene':
        from .fillet import hairstyle
    else:raise ValueError(name)
    touched,details=hairstyle(base)
    out=pg.Output(name,base)
    count=0
    for part in base.g['meshes']:
        key=part['name']
        channel=key.split('_',1)[1]
        d,f=base.surface(key)
        count+=len(f)
        mat=copy_material(base,key,out,'base_')
        if name=='niketas' and channel=='Undercoat':
            mat['pbrMetallicRoughness']['baseColorFactor']=[.082,.082,.082,1.]
        if channel in touched:
            d,f=touched[channel]
            head=base.joints.index('head')
            assert np.all(d['JOINTS_0'][d['WEIGHTS_0']>.001]==head)
            if channel=='Hair':
                mat['pbrMetallicRoughness']['roughnessFactor']=.68
                mat['normalTexture']['scale']=.76
        out.append(channel,d,f,mat)
        if 'extras' in part:out.g['meshes'][-1]['extras']=deepcopy(part['extras'])
    total=sum(item['triangles'] for item in out.stats.values())
    assert total-count<=12000,(name,total-count)
    details.update(triangles=total,added=total-count,changed=list(touched))
    return out,details
