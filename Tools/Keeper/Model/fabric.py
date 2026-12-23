"""Reproducible surface tiles. Glancing oil, spun flax, damp hide and inlaid iron."""
from bones import *
from scipy.ndimage import map_coordinates

# A material holds a surface response. Local colour and wear live on the mesh.
LOTS=[
 ('wick_char','wick pitch burn','flax',.074,.87,.51),
 ('wick_ply','weft rope','flax',.092,.749,.40),
 ('bound_edge','selvedge bone','hammer',.626,.675,.32),
 ('cast_iron','iron soot','hammer',.829,.646,.41),
 ('gilded_thread','brass rim','hammer',.945,.459,.30),
 ('oil_mirror','oil face salt','ripples',.569,.213,.158),
 ('oil_dark','black','ripples',.267,.461,.117),
 ('cured_hide','leather','hide',.096,.784,.421),
 ('wick_rim','amber',None,.084,.42,0.),
 ('wick_channel','ember',None,.042,.33,0.),
 ('wick_centre','light',None,.04,.39,0.),
 ('oil_glint','glint',None,.16,.22,0.)]
SLOTS={k:title for title,names,*_ in LOTS for k in names.split()}
PALETTE=dict(wick='212329',pitch='14161B',rope='30303A',weft='42434E',burn='413434',
     selvedge='6E5441',face='19242A',oil='1A1B23',iron='55493E',black='0A090C')
RGB={m:studio.linear(PALETTE.get(m,COLORS[m][0])) for m in SLOTS}

def material_tile(tile):
    N=dict(flax=640,hammer=384,ripples=384,hide=320)[tile]
    rng=np.random.default_rng(dict(flax=28732,hammer=1361,ripples=8871,hide=214)[tile])
    y,x=np.indices((N,N),dtype='f4')/N
    def spun(a,b):
        mat=rng.standard_normal((a,b),dtype='f4')
        return map_coordinates(mat,[y*a,x*b],order=3,mode='grid-wrap')
    a,b,c,d=(noise(rng,N,k) for k in (6,19,47,124))
    f=rng.standard_normal((N,N),dtype='f4')
    if tile=='flax':
        # Alternating right and left twists keep the light off the valleys.
        bias=spun(8,49)
        u=52*x+.036*bias+.027*a
        v=68*y+.056*b+.064*spun(27,5)
        w=.5+.5*np.cos(tau*u)
        z=.5+.5*np.sin(tau*v)
        handed=np.cos(pi*u)
        lint=spun(19,255)
        nap=np.sin(tau*(u*3+handed*(2.1*np.sin(tau*7*y))+.045*c))
        tuft=saturate(.603*lint-.812+.15*c)*saturate(.54+.45*f)
        wear=.851+.038*a+.035*c+.032*d+.086*w+.036*z+.038*lint+.119*tuft
        colour=vec(wear+.026*b,wear+.009*c,wear-.029*b)
        relief=.307*w+.101*z+.052*w*nap+.056*lint+.116*tuft+.027*f+.069*b
        rough=.946-.075*w+.041*z+.037*c+.034*d-.049*tuft
        metal=.986-.059*tuft+.019*a
        ao=.891+.105*w-.021*f
    elif tile=='hammer':
        # Tooling is largely confined to the collars and knuckles.
        pit=saturate(.61*c+.34*b+.53*f-1.235)
        mark=spun(258,13)
        patina=saturate(.362*a+.396*b+.117*d-.273)
        wear=.939+.042*a+.035*b+.024*d+.019*mark-.315*pit
        colour=vec(wear-.33*patina,wear-.116*patina,wear-.048*patina)
        relief=.16*b+.071*c+.047*mark+.031*d+.019*f-.327*pit
        rough=.828+.072*c+.046*d+.134*patina+.11*pit+.036*mark
        metal=.967-.207*patina-.261*pit+.018*d
        ao=.979-.16*pit-.127*patina
    elif tile=='hide':
        line=np.exp(-13*abs(b+.246*d+.039*f))
        grain=spun(71,243)
        pore=saturate(f+grain-1.623)
        wear=.914+.051*a+.024*c-.159*line-.134*pore
        colour=vec(wear,wear+.023*b,wear+.026*c)
        relief=.127*b+.027*grain-.161*pore-.29*line+.019*f
        rough=.851+.083*c+.043*d+.074*line-.055*grain
        metal=.936+.051*a
        ao=.964-.183*line-.213*pore
    else:
        tide=spun(29,5)
        wave=np.sin(tau*10*y+.514*tide+.311*a)
        hue=.929+.027*a+.037*wave+.017*tide
        colour=vec(hue-.024*b,hue+.019*b,hue+.034*tide)
        relief=.119*tide+.051*b+.038*wave+.062*a
        rough=.884+.029*b+.046*tide+.029*wave
        metal=.912+.045*b+.027*wave
        ao=.996+.004*b
    dx,dy=(np.roll(relief,-1,i)-np.roll(relief,1,i) for i in (1,0))
    n=.5+.5*unit(vec(-dx,dy,np.ones_like(dx)))
    return tuple(np.uint8(np.round(255*saturate(q))) for q in (colour,vec(ao,rough,metal),n))

def fabrics(r,quick=False):
    for name,parts,tile,metal,rough,gain in LOTS:
        if quick:tile=None
        if tile is not None and tile not in r.textures:r.textures[tile]=material_tile(tile)
        data=COLORS[parts.split()[0]]
        emit=data[3] if len(data)>3 else None
        r.material(name,'FFFFFF',metal,rough,tile,emit,double=tile=='flax' or name.startswith('wick_'))
        if tile:r.materials[name]['normalTexture']['scale']=gain
