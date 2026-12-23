"""The Sounder of the Bosporus. Materials and carved pilot, metres, +Y up, +Z forward."""
from math import pi, tau
import numpy as np


# Bind identifiers are shared with the pilot's boat and oars. All paint,
# tar and textiles are dielectric. Only the pins and sheet metal conduct.
PALETTE = {
    # colour, metallic, maximum roughness, tile, normal gain, both sides
    'elm':    ('211E19', .00, .84, 'hull',    .53, False),
    'ash':    ('E1D1A2', .00, .91, 'carving', .52, False),
    'pitch':  ('161B1B', .00, .62, 'tar',     .51, False),
    'linen':  ('EBDBB2', .00, .86, 'sail',    .49, True),
    'indigo': ('20415C', .00, .83, 'sail',    .58, True),
    'madder': ('B53825', .00, .78, 'sail',    .49, True),
    'brass':  ('E8B85E', .86, .55, 'rivets',  .32, False),
    'hemp':   ('9C724C', .00, .97, 'sail',    .52, False),
    'iron':   ('5F6663', .82, .70, 'ironwork',.45, False),
}


def dress(r, quick=False):
    """Set up a Sculpture before building the vessel. Quick is geometry only."""
    for name, (colour, metal, rough, tile, gain, two_sided) in PALETTE.items():
        if not quick and tile not in r.textures:
            r.textures[tile] = surface(tile)
        r.material(name, colour, metal, rough, None if quick else tile, double=two_sided)
        if not quick:
            r.materials[name]['normalTexture']['scale'] = gain
    if not quick:
        r.textures['glasswork'] = glass()
    r.material('amber', 'FFC26B', .05, .29, None if quick else 'glasswork', glow=('FFAC33', 3.35))
    if not quick:
        # A single textured source for the surface colour and its internal
        # glow. Reflection and glints still travel as the pilot bends down.
        m = r.materials['amber']
        m['emissiveTexture'] = dict(m['pbrMetallicRoughness']['baseColorTexture'])
        m['normalTexture']['scale'] = .37
    r.material('lens', 'BA6528', .13, .21, glow=('FF9633', .68))
    return r


def smooth(x):
    t = np.clip(x, 0., 1.)
    return t*t*(3.-2.*t)


def maps(rgb, ao, rough, metal, h):
    """Tangent +Y follows decreasing V. Derivatives cross both tile edges."""
    def pack(x):
        return np.ascontiguousarray(np.rint(np.clip(x, 0., 1.)*255.), dtype=np.uint8)

    dx = np.roll(h, 1, 1) - np.roll(h, -1, 1)
    dy = np.roll(h, -1, 0) - np.roll(h, 1, 0)
    nz = np.full_like(dx, 2.)
    n = np.stack((dx, dy, nz), -1)
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return pack(rgb), pack(np.stack((ao, rough, metal), -1)), pack(.5 + .5*n)


def glass():
    """Amber port. Thick opaque edges and a small light behind hand-cut glass."""
    from scipy.spatial import cKDTree
    rng = np.random.default_rng(2211)
    v,u = (np.indices((192,192),dtype='f4')-95.5)/96.
    cell = cKDTree(rng.uniform(-1.2,1.2,(168,2)))
    d = cell.query(np.stack((u, .67*v),-1),k=2)[0].astype('f4')
    joint = smooth(1.-(d[...,1]-d[...,0])/.016)
    warm = smooth(1.01-.62*u*u-.63*v*v)
    core = np.exp(-(u*u*11.+(v+.03)**2*7.))
    dry = rng.standard_normal(u.shape,dtype='f4')
    p = .264 + .428*warm + .365*core + .022*dry - .142*joint
    rgb = np.stack((p,p*(.793+.192*core),p*(.446+.46*core)),-1)
    ao = .984-.182*joint
    rough = .65+.19*joint+.042*dry
    h = .034*dry-.14*joint-.425*d[...,0]
    return maps(rgb,ao,rough,np.ones_like(u),h)


def surface(name):
    """Periodic local textures. Timber fibres and warp strands run along V."""
    from scipy.ndimage import map_coordinates
    seeds = {'hull': 7061, 'carving': 9983, 'tar': 9839, 'sail': 3134,
             'rivets': 7835, 'ironwork': 7835}
    rng = np.random.default_rng(seeds[name])
    size = 768 if name == 'carving' else 512
    v, u = np.indices((size, size), dtype='f4') / size

    def field(nx, ny=None, dx=0., dy=0.):
        ny = ny or nx
        grid = rng.standard_normal((ny, nx), dtype='f4')
        return map_coordinates(grid, ((v+dy)*ny, (u+dx)*nx), mode='grid-wrap', order=3)

    def colour(q, tint=(1., 1., 1.)):
        return q[..., None]*np.asarray(tint, dtype='f4')

    broad, mid, fleck, grain = (field(n) for n in (5, 17, 51, 147))
    grit = rng.standard_normal(u.shape, dtype='f4')
    chips = smooth(.65*grain + .28*grit + .21*fleck - .98)
    metal = np.ones_like(grit)
    if name in ('hull', 'carving'):
        # Knots bend every growth ring outwards. The same displaced coordinates
        # guide both the broad summer wood and the short open vessel pores.
        dry = name == 'carving'
        drift = .014*field(4, 3) + .0034*field(13, 6) + .0011*mid
        knot = np.zeros_like(u)
        for cx, cy, radius in ((.173, .278, .028), (.775, .643, .019), (.47, .931, .014)):
            a, b = (u-cx+.5)%1.-.5, (v-cy+.5)%1.-.5
            d = (a*a + (b*.43)**2) / radius**2
            drift -= a*np.exp(-d*.17)*.83
            knot += np.exp(-d*1.35)*(.78 + .15*np.sin(17.*d))
        long = field(90, 5, drift)
        fibre = field(271, 24, drift)
        early = (u+drift)*tau*28 + .57*long
        ring = smooth((np.cos(early)*.5+.5)**4*1.46 - .31)
        vessels = smooth(.74*fibre + .29*grain + .09*grit - .72)
        fissure = smooth((field(204, 10, drift) - 1.73)*2.6)*smooth(.92*mid)
        cut = smooth((field(38, 13, drift) - .9)*1.4)
        wear = smooth(.48*mid + .36*broad + .13*grain + .18)
        value = (.917 + .029*broad + .018*fleck + .026*long + .018*fibre +
                 .015*grit - .066*ring - .21*knot - .31*vessels - .47*fissure)
        rgb = colour(value, (1., .994, .982)) - colour(.04*ring + .17*knot, (.03, .49, .91))
        rgb += colour(.05*wear, (.58, .75, 1.))
        if not dry:
            rgb *= .855
            rgb += colour(.081*cut + .048*wear, (1., .89, .71))
        height = (.31*long + .107*fibre + .064*grain + .047*grit + .29*cut -
                  .14*ring - .57*vessels - .95*fissure - .39*knot)
        ao = .99 - .19*vessels - .38*fissure - .18*knot
        rough = ((.822 if dry else .535) + .047*mid + .031*fibre +
                 .093*vessels + .12*fissure + .091*knot - .093*wear)
    elif name == 'tar':
        # Cooled pitch holds soft brush ridges, embedded grit and broken bubbles.
        drag = .006*broad + .0019*mid
        ridges = field(87, 7, drag)
        sag = smooth(.56*field(17, 4, drag) + .25*mid - .3)
        ripple = field(138, 33, drag)
        skin = smooth(.46*broad - .24*mid + .28*fleck + .24)
        rib = np.exp(-abs(sag-.63)*18.)
        rgb = colour(.832 + .061*mid + .046*ridges + .023*ripple + .013*grit -
                     .09*sag + .134*skin - .24*chips, (.97, .99, 1.))
        height = (.46*sag + .18*ridges + .12*ripple + .068*fleck + .025*grit -
                  .66*chips + .11*rib)
        ao = .995 - .23*chips
        rough = .39 + .035*ridges + .26*skin + .21*chips - .115*sag + .018*grit
    elif name == 'sail':
        # An over-under weave. Warp and weft distort together in the salt
        # deposits, with the wax catching light on the exposed crowns.
        k = 57.
        a = tau*(u*k + .125*broad + .037*fleck + .021*grain)
        b = tau*(v*k + .145*mid + .04*fleck + .012*grit)
        high = .5+.5*np.cos(a)*np.cos(b)
        twill = high*np.cos(2.*a) + (1.-high)*np.cos(2.*b)
        slub = field(157, 15)*high + field(15, 157)*(1.-high)
        wax = smooth(.43*broad + .29*mid + .24*fleck + .14*grain + .21)
        salt = smooth(.43*mid + .24*fleck + .28*grain + .16*grit - .33)
        rgb = colour(.897 + .03*slub + .042*twill + .022*grain + .012*grit -
                     .072*wax + .14*salt - .18*chips, (1., 1., .991))
        height = (.285*twill*(1.-.38*wax) + .084*slub + .047*grain + .035*grit +
                  .084*salt - .12*chips)
        ao = .953 + .041*twill - .083*chips
        rough = .816 + .027*slub + .042*grain + .13*salt - .265*wax - .043*twill
    elif name in ('rivets','ironwork'):
        scratch = smooth((field(7, 215, .003*mid, .002*broad)-1.4)*1.7)
        oxide = smooth(.41*broad + .39*mid + .22*fleck + .18*grain + .09*grit - .43)
        rgb = colour(.908 + .034*broad + .032*mid + .027*grain + .023*grit -
                     .28*chips - .08*scratch) - colour(oxide, (.82, .58, .33))
        height = .11*mid + .082*fleck + .069*grain + .054*grit - .67*chips - .124*scratch
        ao = .986 - .24*chips - .121*oxide
        rough = .544 + .073*fleck + .035*grit + .37*oxide + .24*chips
        metal = .987 - .79*oxide - .18*chips
        if name == 'rivets':
            # Green deposits settle into pits and hammer marks. A thin band of
            # blue/violet or reddish tarnish surrounds the oldest, rougher spots.
            # The colours describe fixed tarnish. The moving highlight follows
            # the metallic substrate and the mineral leaves it almost entirely.
            low = field(11, 17, .014*broad, .017*mid)
            wash = field(86,7, .002*fleck + .004*mid)
            stain = (.274*broad+.31*mid+.24*low+.162*fleck+.105*grain+
                     .061*grit+.122*wash+.46*chips+.141*scratch)
            scale = smooth((stain-.216)*2.6)
            halo = smooth((stain+.084)*2.8)*(1.-scale)
            roll = .5+.5*np.sin(3.1*mid+1.9*low+1.12*fleck+stain*8.)
            hue = np.stack((.224-.129*roll,.402+.155*roll,.491+.397*roll),-1)
            hue *= (1.+.176*fleck+.055*grain+.084*grit-.22*chips)[...,None]
            film = np.stack((.74-.39*roll,.414+.254*roll,.445+.549*roll),-1)
            rgb += (.71*halo)[...,None]*(film-rgb)
            rgb += scale[...,None]*(hue-rgb)
            metal = .989-.087*halo-.878*scale-.054*chips
            rough = .482+.068*fleck+.048*grit+.055*halo+.479*scale+.155*chips
            ao = .976-.248*chips-.147*scale-.046*halo
            height += .19*scale+.119*grain*scale-.159*halo
    return maps(rgb, ao, rough, metal, height)


def xyz(x, y, z):
    return np.stack(np.broadcast_arrays(x, y, z), axis=-1)


def bell(t, width):
    return np.exp(-(t/width)**2)


def unit(v):
    return v/np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1.e-10)


def row(path, count):
    from scipy.interpolate import PchipInterpolator
    return PchipInterpolator(np.linspace(0.,1.,len(path)),path)(np.linspace(0.,1.,count))


def wood(p):
    return np.stack((p[...,0]*1.58+p[...,2]*.39+.417,
                     1.-p[...,1]*1.34+p[...,2]*.17),axis=-1)


class Pilot:
    """Positive x is the pilot's left. The local origin is the neck joint.

    Head-front establishes the opening, lamp and expression. The two profile
    studies provide projection for the hooked nose and the depth of the hood.
    All pieces are rigid on the one existing head joint.
    """
    ash = np.array([.98,.827,.798])
    ochre = np.array([.814,.51,.224])
    cloth = np.array([.985,.874,.836])

    def __init__(self,r):
        self.r = r
        self.o = np.asarray(r.pivots['head'])

    def net(self,m,p,tint=1.,uv=None,reverse=False,wrap=False):
        if uv is None and m=='ash':
            uv=wood(p)
        self.r.net(m,p+self.o,'head',tint,uv=uv,reverse=reverse,wrap=wrap)

    def cord(self,m,p,r,tint=1.,sides=6,flat=None):
        self.r.sweep(m,p+self.o,r,'head',tint,sides,r2=flat,uvscale=(.1,1.8))

    def cut(self, path, n=12, sides=12, shade=1., flutes=3, material='ash'):
        """Tapered gouge cuts with separate depth and width along a curved spine."""
        v = np.linspace(0.,1.,n)[:,None]
        a = np.linspace(0.,tau,sides+1)[None,:]
        q = row(path,n)
        p, w, h = q[:,:3],q[:,3:4],q[:,4:5]
        tangent = unit(np.gradient(p,axis=0))
        side = unit(xyz(tangent[:,1],-tangent[:,0],0.))
        front = unit(np.cross(side,tangent))
        cut = np.cos(flutes*a+.57*np.sin(v*5.1))
        groove = smooth((cut-.12)*1.41)
        rim = .984-.168*groove+.039*np.cos(2.*a+v)
        raw = (p[:,None] + side[:,None]*(np.sin(a)*w*rim)[...,None] +
               front[:,None]*(np.cos(a)*h*rim)[...,None])
        light = (.917-.333*groove+.072*np.sin(a)+.056*np.cos(a*2.))
        self.net(material,raw,light[...,None]*shade*self.ash,wrap=True)

    @staticmethod
    def block(x,y):
        """Continuous relief cut into a single ash billet, before the raised details."""
        a = abs(x)
        broad = np.interp(y,[-.012,.056,.137,.236,.319,.404,.511,.58],
                          [.112,.154,.183,.194,.199,.192,.164,.103])
        front = np.interp(y,[-.012,.071,.128,.194,.247,.302,.4,.48,.58],
                          [.172,.217,.225,.237,.227,.232,.228,.247,.211])
        z = front-.107*(a/broad)**2.35
        # Broad cheekbones catch light. The edge of the hollow follows the
        # plane from the lower eyelid to the corner of the moustache.
        cheek = .302+.131*(a-.114)
        z += .045*bell(a-.139,.059)*np.exp(-abs(y-cheek)/.055)
        z -= .016*bell(a-.153,.036)*bell(y-.236,.055)
        z += .012*bell(a-.112,.049)*bell(y-.337,.014)
        z -= .027*bell(a-.092,.069)*bell(y-.371,.036)
        z += .019*bell(a-.119,.075)*bell(y-(.429-.28*(a-.079)),.032)
        z -= .016*bell(a-(.052+.465*(.237-y)),.012)*bell(y-.214,.033)
        # Bridge, alae and tip are part of the surface, with a return at the
        # tip so the strong silhouette survives an oblique profile.
        height = np.interp(y,[.202,.208,.214,.218,.222,.227,.235,.246,.261,.284,.318,.371,.43,.491,.53],
                           [.0,.048,.084,.103,.111,.115,.114,.11,.101,.092,.079,.052,.022,.011,.0])
        height *= smooth((y-.202)/.013)
        width = np.interp(y,[.20,.216,.229,.25,.293,.335,.384,.435,.51],
                          [.009,.012,.022,.033,.043,.038,.027,.018,.012])
        z += height*bell(a,width)
        z += .041*bell(a-.042,.019)*bell(y-.256,.023)
        z -= .012*bell(a-.033,.012)*bell(y-.233,.009)
        z -= .016*bell(y-(.167-.14*a),.009)*bell(a,.074)
        z += .009*bell(y-(.148-.12*a),.01)*bell(a,.064)
        z -= .004*bell(y-(.495-.71*a*a),.003)
        z += .0014*np.sin(199.*x+.6*np.sin(38.*y))*bell(y-.332,.255)
        return z

    def sculpt(self):
        y = np.array([-.036,-.012,.018,.044,.078,.105,.125,.14,.149,.159,.167,.178,.198,.208,.214,
                      .218,.222,.227,.231,.235,.244,.254,.265,.277,.291,.304,.314,.326,.339,.352,.365,
                      .378,.388,.401,.413,.43,.448,.464,.48,.492,.497,.506,.53,.56,.58])[:,None]
        axis = np.r_[.0,.008,.016,.024,.032,.039,.046,.054,.065,.077,.088,.099,.111,.123,.135,
                     .146,.157,.168,.179,.19,.20,.211]
        x = np.r_[-axis[:0:-1],axis][None,:]
        broad = np.interp(y,[-.012,.056,.137,.236,.319,.404,.511,.58],
                          [.112,.154,.183,.194,.199,.192,.164,.103])
        x = x*np.minimum(1.,broad/.192)
        p = xyz(x,y,self.block(x,y))
        # Darken the recessed sockets and undercuts, leaving the directional
        # lighting to the material and the nave's sources.
        g = (.948-.50*bell(abs(x)-.091,.078)*bell(y-.381,.041)-
             .55*bell(y-.161,.014)*bell(x,.082)-.23*bell(y-.222,.016)*bell(x,.074))
        g *= (.35+.65*smooth((.211-abs(x))/.045))*(.42+.58*smooth((y+.015)/.107))
        self.net('ash',p,self.ash*g[...,None])
        # Small, recessed nostrils just under the overhanging hooked tip.
        for s in (-1.,1.):
            self.cut([(s*.022,.233,.265,.001,.002),(s*.033,.238,.269,.005,.004),
                      (s*.043,.24,.263,.004,.003),(s*.049,.238,.254,.001,.001)],
                     6,6,.49,1,'elm')
        # A single split in the pilot's left cheek below the repaired hood.
        scar = row([(.157,.354),(.15,.343),(.145,.339),(.137,.323),(.13,.318),
                    (.124,.309),(.121,.297),(.114,.285),(.109,.263),(.101,.246)],24)
        x,y = scar.T
        x += .00082*np.sin(np.arange(len(x))*2.27)
        p = xyz(x,y,self.block(x,y)+.0008)
        self.cord('elm',p,.00024+.00105*np.sin(np.linspace(0.,pi,len(p))),.68,4)

    def eyes(self):
        u, v = np.meshgrid(np.linspace(-1.,1.,15),np.linspace(-1.,1.,7))
        for s in (-1.,1.):
            center = .368-.003*s
            # Each aperture is an asymmetric almond set back in a black reveal.
            # Lead its normal slightly downward without hiding the lower edge.
            for mat, expand, depth in (('pitch',1.2,-.005),('amber',1.,0.)):
                x = s*(.092+.05*u*expand)
                y = center-.005*u + (.021*v+.0035)*np.maximum(.009,1.-u*u)**.92*expand
                z = (.229-.022*u+depth + .009*(1.-u*u)*(1.-v*v) +
                     .114*(y-center))
                p = xyz(x,y,z)
                strength = .37+.63*(1.-u*u)*(1.-v*v)
                self.net(mat,p,strength if mat=='amber' else .56,reverse=s<0)
            for sign in (-1.,1.):
                w = np.linspace(-1.11,1.1,16)
                x = s*(.092+.05*w)
                y = center-.005*w + (sign*.023+.004)*np.maximum(0.,1.-(w/1.1)**2)**.87
                z = .230-.022*w+.114*(y-center)
                radius = (.0021+(.0047 if sign>0 else .0017)*np.sin(np.linspace(0.,pi,len(w))))
                self.cord('ash',xyz(x,y,z),radius,self.ash*.74,7)
            # The rolled inner brow sits above the bridge and trails down
            # towards each temple, giving the pilot a worried expression.
            self.cut([(s*.01,.48,.24,.003,.003),(s*.026,.453,.25,.021,.021),
                      (s*.066,.426,.243,.019,.024),(s*.115,.408,.225,.013,.024),
                      (s*.151,.393-.005*s,.198,.02,.021),(s*.17,.367,.176,.002,.004)],
                     17,20,.99,6)
            path = []
            for a,y,w in ((.052,.344,.001),(.086,.327,.009),(.124,.316,.006),(.153,.327,.001)):
                path.append((s*a,y,self.block(s*a,y)-.0015,w,w*.82))
            self.cut(path,11,8,.97,2)

    def beard(self):
        for s in (-1.,1.):
            self.cut([(s*.001,.218,.245,.003,.005),(s*.023,.208,.26,.034,.033),
                      (s*.061,.188,.252,.036,.032),(s*.1,.149,.223,.033,.036),
                      (s*.133,.116,.193,.021,.023),(s*.162,.101+.005*s,.171,.002,.004)],
                     18,24,.982,7)
            self.cut([(s*.007,.148,.216,.003,.008),(s*.028,.117,.237,.033,.033),
                      (s*.049,.077,.239,.045,.042),(s*.058,.036,.244,.035,.038),
                      (s*.049,.009-.007*s,.245,.021,.022),(s*.031,-.009-.011*s,.237,.002,.002)],
                     17,24,.973,7)
            self.cut([(s*.078,.165,.19,.004,.004),(s*.091,.139,.182,.025,.027),
                      (s*.106,.089,.172,.027,.024),(s*.101,.046,.16,.002,.002)],
                     11,10,.72,3)

    @staticmethod
    def canvas(a,t):
        """Concentric cloth from the rolled face edge to the rear gathering.

        Fold lines originate at the lamp strap and at the two corners where
        the hood gathers under the chin. The back seam breaks up the lobes.
        """
        sa, ca = np.sin(a), np.cos(a)
        span = [0.,.035,.11,.24,.37,.47,.58,.69,.80,.93,1.]
        rx = np.interp(t,span,[.198,.203,.232,.255,.274,.279,.261,.231,.178,.078,.0001])
        ry = np.interp(t,span,[.288,.294,.318,.342,.354,.357,.330,.289,.226,.094,.0001])
        rise = np.interp(t,span,[.251,.251,.265,.281,.291,.29,.284,.285,.288,.29,.29])
        z = np.interp(t,span,[.139,.147,.14,.095,.034,-.027,-.099,-.162,-.207,-.24,-.248])
        close = smooth((1.-t)/.29)
        front = 1.-smooth(t/.565)
        y = rise + ry*ca
        x = rx*sa*(1.-.101*ca*front)
        x += close*(.007*np.cos(a*3.-t*5.) + .014*ca*np.sin(2.*t))
        y += close*(.006*np.sin(3.*a-.6)+.004*np.cos(6.*a+2.*t))
        z += front*(.104*ca**2 + .034*np.maximum(0.,ca))
        # Pushed-up cloth on the crown and flat oblique gathers at the jaw.
        roll = (sa*.76 + .29*ca + .38*t)
        crown = .027*bell(roll+.11,.215)-.037*bell(roll+.44,.16)+.018*bell(roll-.64,.18)
        wave = ca-.28*sa-.12*np.sin(2.*a-t*3.)-.87*t
        lower = .029*bell(wave+.94,.104)-.018*bell(wave+.74,.092)
        lower += .014*bell(wave+.27,.137)-.017*bell(wave+.14,.127)
        lower += .016*bell(wave-.26,.11)-.011*bell(wave-.36,.09)
        fold = lower*smooth((.84-ca)/.37)+crown*smooth((ca-.33)/.5)
        crease = t-.22+sa*.17
        fold += (.027*bell(crease,.063)-.033*bell(crease-.091,.075))*smooth((ca-.14)/.67)
        fold += .007*np.cos(5.*a+9.*t)+.003*np.sin(12.*a-16.*t)
        fold *= close*(.35+.65*smooth(t/.19))
        x += fold*sa
        y += fold*ca
        z += fold*(.81-1.67*t)
        return xyz(x,y,z),fold

    def hood(self):
        # The inner felt and soft base close the space behind the carved face.
        self.r.lathe('pitch',[(-.071,.17,.14),(.094,.207,.174),(.248,.228,.195),
                               (.385,.214,.172),(.492,.187,.143),(.564,.109,.103),
                               (.594,.001,.001)],'head',26,.51,loc=self.o)
        y = np.array([-.08,-.063,-.04,-.028,-.014,.02,.059,.09])[:,None]
        a = np.linspace(0.,tau,37)[None,:]
        rx = np.array([.245,.252,.259,.272,.268,.249,.209,.185])[:,None]
        rz = np.array([.215,.219,.222,.242,.247,.214,.199,.179])[:,None]
        height = y + smooth((y+.08)/.06)*(.013*np.sin(a*3.)-.025*np.cos(a))
        self.net('indigo',xyz(rx*np.sin(a),height,rz*np.cos(a)),self.cloth*.8,wrap=True)
        aa,t = np.meshgrid(np.linspace(0.,tau,53),np.r_[0.,.035,np.linspace(.073,.95,24),1.])
        p,fold = self.canvas(aa,t)
        shade = np.clip(.91+8.5*fold-.24*smooth((t-.51)/.35),.36,1.)
        self.net('indigo',p,shade[...,None]*self.cloth,
                 np.stack((aa*3./tau,t*1.65),-1),wrap=True)
        edge = p[0]
        lining = edge.copy()
        lining[:,0] *= .94
        lining[:,1] = .251+(lining[:,1]-.251)*.94
        lining[:,2] -= .074
        self.net('indigo',np.stack((lining,edge),axis=0),self.cloth*.36,wrap=True)
        self.cord('linen',edge,.0092,self.ochre,7)
        # One corner of the wet hood folds under the chin and tucks beneath
        # the opposite edge. The gathered lip partly masks the central join.
        fold = row([(-.193,.157,.147),(-.18,.096,.169),(-.13,.054,.21),
                    (-.077,-.002,.222),(-.008,-.028,.249),(.067,-.042,.206),
                    (.117,-.036,.139)],20)
        self.cord('indigo',fold,.004+.016*np.sin(np.linspace(0.,pi,20)),self.cloth,9)
        # Folds under the painted lip close the silhouette in three-quarter views.
        u,v = np.meshgrid(np.linspace(-1.,1.,24),np.linspace(0.,1.,8))
        x = .157*u
        y = -.047+.087*v+u*u*.085
        z = .242-.077*u*u-.029*v+.012*np.cos(tau*(v+.39*u))
        self.net('indigo',xyz(x,y,z),(.711+.16*np.cos(tau*(v+.39*u)))[...,None]*self.cloth)
        # Three waxed stitches travel along the pilot's left side, keeping
        # the borrowed lamp strap on the opposite temple easy to identify.
        for i in range(3):
            a = np.linspace(.751+i*.174,.866+i*.174,7)
            base,_ = self.canvas(a,.089+.006*np.sin(a*4.))
            d = -.002+.006*np.sin(np.linspace(0.,pi,len(a)))
            base += xyz(np.sin(a),np.cos(a),1.)*d[:,None]
            self.cord('linen',base,.0037,self.ochre,6)

    def lamp(self):
        # A dark ceramic cup carried on a leather thong. The brass cap projects
        # over the glass. The lamp is dimmer than either eye in all exposures.
        strap = row([[-.208,.316,.127],[-.239,.375,.156],[-.221,.465,.139],
                     [-.222,.498,.104],[-.211,.52,.048],[-.188,.521,.009],
                     [-.145,.469,-.039]],16)
        self.r.sweep('hemp',strap+self.o,.026,'head',np.array([.47,.363,.328]),8,
                     r2=.009,axis=np.array([.82,0.,.56]))
        theta = -.74
        right = np.array([np.cos(theta),0.,-np.sin(theta)])
        up = np.array([0.,1.,0.])
        out = np.array([np.sin(theta),0.,np.cos(theta)])
        origin = np.array([-.23,.376,.16])
        turn = np.stack((right,out,-up),axis=1)
        # lathe's local +Y runs along the optical axis.
        def cup(material,profile,value=1.):
            self.r.lathe(material,profile,'head',18,value,loc=self.o+origin,rotation=turn)
        cup('pitch',[(-.051,.002),(-.04,.052),(-.013,.061),(.024,.061),
                     (.031,.056),(.032,.043),(.026,.04),(.026,.002)],.91)
        cup('brass',[(.027,.048),(.035,.049),(.037,.046),(.037,.042),(.024,.04)],.64)
        cup('lens',[(.028,.043),(.037,.041),(.043,.035),(.049,.022),(.051,.0001)])
        for axis,perp in ((right,up),(up,right)):
            for offset in (-.014,.014):
                a = np.linspace(-.043,.043,10)
                z = np.interp(np.hypot(a,offset),[0.,.022,.035,.041,.043],
                              [.051,.049,.043,.037,.034])
                bar = origin + axis*a[:,None] + offset*perp + out*(z[:,None]+.0003)
                self.cord('brass',bar,.00132,.44,4)
        x,z = np.meshgrid(np.linspace(-1.35,1.35,18),np.linspace(0.,1.,6))
        r = .059+.009*z
        visor = (origin + right*(np.sin(x)*r)[...,None] + up*(np.cos(x)*r)[...,None]
                 + out*(-.02+.1*z*(1.-.46*(x/1.35)**2))[...,None])
        self.net('brass',visor,.92,reverse=True)
        self.net('brass',visor-up*.0026,.53)
        self.cord('brass',visor[-1]-.001*up,.0024,1.,5)
        self.r.oval('brass',self.o+np.array([-.229,.457,.15]),[.009,.01,.009],'head',9,5,.87)


def pilot(r):
    artist = Pilot(r)
    artist.sculpt()
    artist.eyes()
    artist.beard()
    artist.hood()
    artist.lamp()
