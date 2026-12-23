"""Final head refinements after the first sculpt and hair are on their rig.

Feed a freshly assembled portrait to refine(). Quantisation to the published
vertex layout precedes the fine strands so the root fit is reproducible.
"""
from copy import deepcopy
from types import SimpleNamespace

import numpy as np

from portrait_gltf import Model, Output, normals
from anatomy import fade, bell, FIT
from groom import Scalp
from workshop import Batch, lin


def pupil(name):
    """A broad dark pupil, uneven collarette, radial fibres, and limbal ring.

    Each iris is roughly four pixels across in a full-length 1080p view. The
    small black centre and the wide bright spot from the first revision merged
    to grey in the filtered texture. Preserve the blue-grey and hazel hues on
    the lower crescent. Leave the dynamic glint to the outer optical surface.
    """
    y, x = (np.mgrid[:512, :512] - 255.5)/255.5
    radius = np.hypot(x, y)
    a = np.arctan2(y, x)
    phase = a + .009*np.cos(13.*a + radius*12.) + .008*np.cos(a*7.-.4)
    fibres = (1. + .155*np.sin(phase*121.+radius*3.) + .136*np.sin(phase*63.+radius*9.) +
              .135*np.cos(89.*phase-radius*8.) + .092*np.cos(37.*a+.41))
    tint = (45., 71., 83.) if name == "ragna" else (91., 64., 32.)
    rim = (.763 if name == "ragna" else .79) + .013*np.sin(a*7.)
    centre = .493 + .003*np.sin(a*15.)
    opening = fade((radius-centre)/.038) * (1.-.913*fade((radius-rim)/.121))
    ruff = bell(radius-.556-.018*np.cos(a*16.), .048)
    sheen = (.625+.42*fade((y+.27)/.91)) * (1.+.29*bell(radius-.69,.14))
    value = fibres*opening*sheen
    pigment = value[...,None]*(tint+ruff[...,None]*np.array([25.,9.,-.5]))
    pigment += np.array([1.5,2.,2.5])
    # One narrow reflected window holds its shape at portrait distance and
    # accounts for less than 1% of the iris at the largest mip.
    spec = 1.-fade((np.hypot((x+.253)/.102,(y+.197)/.081)-.58)/.46)
    pigment += spec[...,None]*np.array([229.,240.,244.])
    return pigment


def materials(out, model, key, prefix):
    mat = model.material(key)
    for parent in (mat, mat["pbrMetallicRoughness"]):
        for kind, item in list(parent.items()):
            if not isinstance(item, dict) or not kind.endswith('Texture'):
                continue
            if key.endswith('_Iris') and kind == 'baseColorTexture':
                parent[kind] = out.texture('iris', pupil(out.name), 97)
            else:
                old = item["index"]
                item["index"] = out.add_texture(prefix+str(old), *model.texture(old))["index"]
    if out.name in ('irene','ragna') and key.endswith('_Cornea'):
        # Use Martim's .09 strength on the dark optical film. A translucent
        # backside would contribute an extra layer from an oblique direction.
        mat["pbrMetallicRoughness"]["baseColorFactor"] = [.052,.064,.076,.09]
        mat.pop("doubleSided", None)
    if out.name == "eudokia" and key == "Skin":
        # Base Skin gets an implicit .82 gain in the importer that a renamed
        # patch would lose. Preserve the scar while softening dense microrelief.
        mat["normalTexture"]["scale"] = .67
    return mat


def sharpen(data, faces):
    """Archer. Lift the high cheek, taper towards the jaw and carve the brow.

    Work in the source head frame in centimetres. Cutoffs leave the scarf, lid
    rings, lip seam and entire neck fixed. Normal blending is confined to the
    changed patch, preserving baked detail and the archer's existing scar.
    """
    p = data["POSITION"].astype(float)*100.
    x, y, z = p.T
    t = y - 159.40
    a = abs(x)
    s = np.sign(x)
    def m(u, v, w, h):
        return bell(a-u,w)*bell(t-v,h)
    face = fade((z-7.6)/4.8)*fade((8.2-a)/1.6)*fade((t+11.2)/1.5)*fade((4.1-t)/1.3)
    face *= 1.-fade((2.35-abs(a-3.36))/.52)*fade((1.40-abs(t))/.57)
    face *= 1.-fade((3.1-a)/.54)*fade((1.15-abs(t+6.72))/.48)
    # The portrait has a triangular zygoma and a hollow below the scar.
    cheek = m(5.51,-2.55,2.07,1.57)
    hollow = m(4.83,-5.22,1.69,1.97)
    angle = m(5.65,-7.79,1.76,1.98)
    bridge = m(0.,-2.1,1.22,2.31)
    frown = m(1.82,1.57,1.21,1.03)
    dx = s*(.083*cheek-.177*hollow-.236*angle-.122*m(4.,-9.32,2.,1.56)-
            .083*m(1.61,-3.48,.78,1.46))
    dy = .118*cheek-.107*frown-.088*m(.67,-4.26,1.,.86)-.094*m(2.,-9.76,1.91,1.34)
    dz = (.166*cheek-.241*hollow-.113*angle+.153*bridge+.168*frown-
          .115*m(.51,2.01,.37,1.1)+.201*m(0.,-9.35,2.21,1.13)-
          .105*m(2.14+.47*(-t-4.56),-4.86,.39,1.44))
    delta = np.stack((dx,dy,dz),axis=1)*face[:,None]
    changed = np.linalg.norm(delta,axis=1)>1.e-4
    delta[~changed] = 0.
    data["POSITION"][changed] = (p[changed]+delta[changed])*.01
    n = normals(data["POSITION"],faces,weld=True)
    before = normals(p*.01,faces,weld=True)
    # Preserve the original shading normals by applying only the local change.
    n = data["NORMAL"]+n-before
    n /= np.maximum(1.e-10,np.linalg.norm(n,axis=1,keepdims=True))
    data["NORMAL"][changed] = n[changed]
    print('Changed cheek, brow and jaw vertices',changed.sum(),'maximum displacement (mm)',
          round(float(np.linalg.norm(delta,axis=1).max()*10),3))


def fine_roots(model, name, data, faces):
    """Break up the edge with small tapered locks, with no paint on the scalp."""
    eye = FIT['ragna'].eye_y
    offset = np.array([0.,eye,0.])
    body = model.surface("Ragna_Skin")[0]["POSITION"]*100.-offset
    scalp = Scalp(SimpleNamespace(name="ragna",local=body))
    p = data["POSITION"]*100.-offset
    radial = (p-scalp.origin)/scalp.scale
    theta = np.arctan2(radial[:,0], radial[:,2])
    elevation = np.arctan2(radial[:,1],np.hypot(radial[:,0],radial[:,2]))
    depth = (elevation-scalp.line(theta))*10.
    width = fade((1.25-abs(theta))/.33)*fade((1.0-depth)/.88)*fade((depth+1.12)/.62)
    # Lift the copper in the first few millimetres. The separate barber skin
    # and hair material masks are retained, including the concealed scalp.
    rgb = data['COLOR_0'][:,:3]
    tint = lin(np.array([189.,119.,80.]))/.67
    rgb += .66*width[:,None]*(tint-rgb)
    if name.endswith('_Hair'):
        return faces
    rng = np.random.default_rng(7522)
    # Use the existing alpha-tested fibre atlas. Every strand follows the head
    # alone. The braid and its source vertex indices remain untouched.
    batch = Batch(SimpleNamespace(out=None),"strays")
    t = np.linspace(0.,1.,7)
    for k in range(154):
        th = -1.04+2.08*(k+rng.uniform(.05,.95))/154.
        if .70<abs(th)<.84 and k%2:
            continue
        drift = (.036+.056*abs(th))*np.sign(th)+rng.uniform(-.049,.049)
        angle = th+drift*t+.012*np.sin(t*np.pi)*np.cos(34.*th)
        start = rng.uniform(-.111,-.025)+.016*np.sin(26.*th)
        u = start+t*rng.uniform(.186,.271)
        plane = scalp.elevation(angle,u)
        shade = rng.uniform(.88,1.23)
        pad = (.094 + np.maximum(0.,scalp.lift(angle,u)) +
               rng.uniform(.101,.168)*np.sin(np.pi*t)-.156*(1.-fade(t*5.5)))
        path, n = scalp.skull(angle,plane,pad)
        colour = (np.array([154.,82.,44.])[None,:] - np.array([28.,17.,8.])[None,:]*t[:,None])*shade
        size = rng.uniform(.082,.198)*(.065+.935*fade((t+.02)*2.3))
        batch.lock(path,size,colour,n,2 if k%4 else 1,arch=.105,cols=3,reverse=bool(k%2))
    p, n, uv, col, extra = [np.concatenate(group) for group in zip(*batch.parts)]
    extra += len(data["POSITION"])
    j = np.zeros((len(p),4),dtype=np.uint8)
    j[:,0] = model.joints.index('head')
    new = dict(POSITION=(p+offset)*.01,NORMAL=n,TEXCOORD_0=uv,
               COLOR_0=np.c_[lin(col)/.74,np.ones(len(col))],JOINTS_0=j,
               WEIGHTS_0=np.tile([1.,0.,0.,0.],(len(p),1)))
    for key in data:
        data[key] = np.concatenate((data[key],new[key].astype(data[key].dtype)))
    return np.concatenate((faces,extra))


def refine(hero, base, hide):
    """Refine a new base packet exactly once, preserving its unmodified meshes."""
    out = Output(hero, base)
    for entry in base.g["meshes"]:
        key = entry["name"]
        d, f = base.surface(key)
        if key in ("Ragna_Hair","Ragna_Strands"):
            f = fine_roots(base,key,d,f)
        out.append(key.split('_',1)[1],d,f,materials(out,base,key,'patch_'))
        if "extras" in entry:
            out.g["meshes"][-1]["extras"] = deepcopy(entry["extras"])
    if hero=="eudokia":
        src = Model.source(hero)
        assert src.joints == base.joints and np.array_equal(src.bind,base.bind)
        d, f = src.surface("Skin")
        sharpen(d,f)
        out.append("Skin",d,f,materials(out,src,"Skin","donor_"))
        hide.append("Skin")
    return out, hide
