"""Final archer, lamplighter and Varangian details after the pigment pass."""
from copy import deepcopy
import portrait_gltf as pg
from Portraiture.portraits import copy_material

def refine(name,base,hide):
    assert name in ('thekla','eudokia','ragna')
    hidden=list(hide)
    donor=pg.Model.source(name)
    proof={'edits':{}}
    out=pg.Output(name,base)
    for key in base.meshes:
        d,f=base.surface(key)
        part=key.removeprefix(name.title()+'_')
        if key=='Ragna_Strands':
            from .copper import roots
            mat=copy_material(base,key,out,'base_')
            f=roots(base,d,f,proof['edits'])
        elif key=='Ragna_Skin':
            from .copper import clearance
            mat=copy_material(base,key,out,'base_')
            proof['edits']['throat']=clearance(d,f)
        elif key=='Eudokia_Skin':
            from .locks import expression
            mat=copy_material(base,key,out,'base_')
            proof['edits']['mouth']=expression(d,f)
        elif key=='Eudokia_Cornea':
            mat=copy_material(base,key,out,'base_')
            mat['pbrMetallicRoughness']['baseColorFactor']=[.052,.064,.076,.09]
            mat.pop('doubleSided',None)
        elif key=='Eudokia_Hair':
            from .locks import archer
            mat=base.material(key)
            f=archer(base,out,d,f,mat,proof['edits'])
        elif key=='Thekla_Skin':
            from .linen import complexion
            mat=base.material(key)
            complexion(base,out,d,f,mat,proof['edits'])
        else:
            mat=copy_material(base,key,out,'base_')
        out.append(part,d,f,mat)
        extras=next(e for e in base.g['meshes'] if e['name']==key).get('extras')
        if extras:out.g['meshes'][-1]['extras']=deepcopy(extras)
    if name=='eudokia':
        from .locks import eyes
        d,f=donor.surface('Chestnut')
        out.append('Iris',d,f,eyes(donor,out))
        hidden.append('Chestnut')
    if name=='thekla':
        from .linen import headcloth
        d,f=donor.surface('Headcloth')
        mat=copy_material(donor,'Headcloth',out,'cloth_')
        f=headcloth(donor,base,d,f,mat,proof['edits'])
        out.append('Headcloth',d,f,mat)
        hidden.append('Headcloth')
    return out,hidden,proof['edits']
