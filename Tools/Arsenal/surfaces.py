"""Reproducible microstructure and relief tiles for original Vigil equipment.

Vertex colors carry the stable hue. Each cut panel gets its own UV island on
one shared neutral PBR sheet. Decorative detail also survives without textures.
"""
import io
from functools import lru_cache
import numpy as np
from scipy.ndimage import gaussian_filter
from PIL import Image
from rigio import TAU

# name, base sRGB, roughness, metalness
MATS = {
    "iron": ("827d76", .44,.89),
    "edge": ("e7e6dc",.22,.96),
    "brass": ("edb65c",.32,.91),
    "bronze": ("b47c44",.43,.87),
    "wood": ("b5804c",.65,.02),
    "hide": ("643824",.52,.02),
    "rope": ("c18c56",.75,.00),
    "gem": ("378a92",.19,.21),
    "cloth": ("c9c3b3",.85,.00),
    "silk": ("b88e5a",.50,.06),
    "trim": ("f6d992",.48,.39),
    "mail": ("a39b8b",.47,.52),
    "enamel": ("4a6894",.27,.22),
    "brushed": ("acb2b3",.33,.90),
    "quilt": ("8a352a",.74,.01),
    "fur": ("463d39",.88,.00),
}
NAMES = list(MATS)

def linear(rgb):
    if isinstance(rgb,str):
        rgb = np.array(list(bytes.fromhex(rgb)),float)/255.
    return np.where(rgb<=.04045,rgb/12.92,((rgb+.055)/1.055)**2.4)

def color(material):
    fields = material.split(":")
    return linear(fields[1] if len(fields)>1 else MATS[fields[0]][0])

def tile_uv(material,uv,small=False):
    index = NAMES.index(material.split(":")[0])
    pad = .22 if small else .03125
    return (np.array([index%4,index//4]) + np.clip(uv,0.,1.)*(1.-2*pad) + pad)/4.

def encode(x, kind):
    buf = io.BytesIO()
    im = Image.fromarray(np.rint(np.clip(x*255,0,255)).astype("uint8"))
    if kind=="jpeg":
        im.save(buf,format="JPEG",quality=91,subsampling=0)
    else:
        im.save(buf,format="PNG",compress_level=6)
    return buf.getvalue()

@lru_cache(None)
def make_sheet(small=False):
    n = 8 if small else 256
    sheet = {k:np.ones((n*4,n*4,3),float) for k in ["Base","Normal","ORM"]}
    rng = np.random.default_rng(275)
    for j,name in enumerate(NAMES):
        _,rough,metal = MATS[name]
        y,x = np.mgrid[:n,:n]/float(n)
        def noise(s,r=None):
            z = gaussian_filter(rng.normal(size=(n,n)),(s,r if r is not None else s),mode="wrap")
            return z/(z.std()+1e-7)
        def ridge(x,w):
            return np.exp(-np.square(x/w))
        def weave(d,m):
            return np.sin(x*TAU*d)*np.sin(y*TAU*d)+.42*np.cos(TAU*(y-x)*m)
        p = noise(.24)
        v = noise(1.25)
        clouds = noise(9)
        knots = noise(20)
        # Height is a tangent-space relief in texel units.
        albedo = .94+.021*p+.019*v+.025*clouds
        height = .035*p+.045*v
        roughness = rough+.019*v+.014*p+.029*knots
        metallic = metal+0*x
        ao = .995 + np.minimum(0.,.010*v)
        hue = np.ones((n,n,3),float)
        if small:
            albedo[:]=.98
            roughness[:]=rough
            height[:]=0
            ao[:]=1.
        elif name in ("iron","edge","brass","bronze","brushed"):
            pit = np.maximum(.0, -1.1-noise(1.2))*np.maximum(.0,1.1-knots)
            brush = noise(20,.22) if name in ("brushed","edge") else noise(2.5,.31)
            height+=.028*brush-.15*pit
            albedo+=.022*brush-.072*pit
            roughness+=.04*brush+.075*pit
            if name in ("brass","bronze"):
                oxide = np.clip((noise(7)+noise(2)*.38+knots*.45-1.30)*.56,0,1)
                hue*=1.-oxide[...,None]*np.array([.61,.26,.03])
                metallic-=oxide*.32
                roughness+=oxide*.13
            # Localized hand-polish strokes break up even highlights.
            for _ in range(14):
                a = rng.random()*TAU
                b,c = rng.random(2)
                dx = (x-b)*np.cos(a)+(y-c)*np.sin(a)
                dy = (y-c)*np.cos(a)-(x-b)*np.sin(a)
                score = ridge(dy,.0019)*ridge(dx,.05+rng.random()*.09)
                albedo-=.16*score
                height-=.25*score
        elif name=="wood":
            d=x+np.sin(2*TAU*y)*.017+.006*clouds+.016*knots
            flake = noise(14,.48)
            streak = ridge(np.sin(d*TAU*9+np.sin(d*TAU*3)),.43)
            albedo+=.042*flake-.117*streak-.053
            height+=.042*flake-.13*streak
        elif name=="hide":
            rain = np.minimum(.45, np.maximum(.0, np.abs(v)-.67))
            albedo+=.036*noise(2)-.08*rain
            height+=.11*rain
        elif name=="rope":
            twine = np.sin(TAU*(x*32+y*13))
            albedo-=.072*(1.+twine)
            height-=.12*twine
        elif name in ("gem","enamel"):
            vein = ridge(clouds*.5+knots+.31*np.sin(TAU*x*3),.1)
            albedo-=.08*vein
            hue[:,:,0]*=1+.05*knots
            hue[:,:,2]*=1-.03*knots
            height*=.42
        elif name in ("cloth","silk","trim","quilt"):
            twill = weave(69,26)
            height+=.056*twill
            albedo+=.04*twill
            if name=="trim":
                pattern = np.minimum(np.abs(np.sin(TAU*4*x)+np.sin(TAU*y)),
                                     np.abs(np.sin(TAU*4*x)-np.sin(TAU*y)))
                stitch = ridge(pattern,.22)
                edge = ridge(y-.08,.025)+ridge(y-.92,.025)
                albedo+=.18*stitch+.23*edge-.16
                height+=.38*stitch+.55*edge
                metallic+=.24*edge+.11*stitch
            if name=="quilt":
                stitch = ridge(np.sin(TAU*3*(y+x)),.24)+ridge(np.sin(TAU*3*(y-x)),.24)
                albedo-=.16*stitch
                height-=.42*stitch
        elif name=="mail":
            # Alternating interlocked, oblique oval links, not a flat checker.
            h=np.full_like(x,-1.)
            for parity in [0,1]:
                y0 = ((y*10-parity*.5+.5)%1.)-.5
                x0 = ((x*17-parity*.5+.5)%1.)-.5
                d = np.hypot(x0/.45,(y0+x0*(1-2*parity)*.19)/.37)-1.
                h=np.maximum(h,ridge(d,.23)+.07*(1-2*parity))
            ao*=.48+.52*h
            albedo*=.26+.91*h
            height+=1.75*h
            roughness+=.26-.27*h
        elif name=="fur":
            strands=noise(9,.42)
            albedo+=.125*strands
            height+=.16*strands
        dy,dx=np.gradient(height)
        normal=np.stack([-dx,dy,np.ones_like(dx)],-1)
        normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
        dest = np.s_[j//4*n:(j//4+1)*n,j%4*n:(j%4+1)*n]
        sheet["Base"][dest] = albedo[...,None]*hue
        sheet["Normal"][dest] = .5+.5*normal
        sheet["ORM"][dest] = np.stack([ao,roughness,metallic],-1)
    result={}
    for name,pixels in sheet.items():
        # High resolution sheets are shared by the primary arm and outfit.
        # The small parts need only the scalar ORM palette.
        if small and name!="ORM":
            continue
        fmt="png" if small else "jpeg"
        result[name]=(encode(pixels,fmt),"image/"+fmt)
    return result

def material(writer, small=False):
    key="Vigil Buckles" if small else "Vigil Armoury"
    maps={n:writer.tex(key+" "+n,raw,mime) for n,(raw,mime) in make_sheet(small).items()}
    pbr=dict(baseColorFactor=[1.,1.,1.,1.],roughnessFactor=1.,metallicFactor=1.,metallicRoughnessTexture=maps["ORM"])
    if not small:
        pbr["baseColorTexture"]=maps["Base"]
    opt=dict(name=key,pbrMetallicRoughness=pbr,occlusionTexture=maps["ORM"],doubleSided=True)
    if not small:
        opt["normalTexture"]=maps["Normal"]
    return writer.add("materials",opt)
