"""Colour and metalwork of the Quadriga, in the original bind coordinates.

The large worn planes follow the casting. The small deposits, polish and
pitting share a periodic PBR tile. Both consume the existing vertex colours
and texture slots, without a new shader, UV seam or material section.
"""
import numpy as np

from studio import mix, noise, saturate, smooth, unit, vec


def metal(chased=False):
    """512 px sRGB reflectance, linear ORM and OpenGL tangent normal."""
    size = 512
    rng = np.random.default_rng(9413 if chased else 9431)
    pool, scuff, scale, tooth, dust = (noise(rng, size, f) for f in (4, 9, 23, 62, 163))
    grain = rng.standard_normal(pool.shape, dtype=np.float32)
    # Planishing marks have shallow centres and small broken rims. Most of
    # the cast is smooth enough to carry one reflection across the muscle.
    hammer = smooth(.51 + .49*scale + .08*tooth)
    pits = smooth(.99*dust + .42*grain + .33*scale - 1.66)
    lip = np.maximum(0., smooth(.96*dust + .28*grain + .27*scale - 1.14) - pits)
    polish = smooth(.46 + .42*pool - .27*scuff - .13*tooth)
    weather = (.139*pool + .174*scuff + .258*scale + .227*tooth +
               .123*dust + .046*grain + .36*pits - .116*hammer)
    oxide = smooth((weather - (.64 if chased else .221))*2.23)
    oxide *= smooth(.797 + .19*tooth + .197*dust + .13*grain)
    stain = smooth((weather - (.49 if chased else .063))*2.05)
    green = smooth(.49 + .28*scuff + .24*scale - .13*tooth)
    trace = .025*scuff + .018*scale + .019*tooth + .012*dust + .010*grain
    bare = ((.901 if chased else .867) + .047*polish + trace + .012*hammer -
            .26*pits + .038*lip - .117*stain)
    crust = mix([.184, .352, .456], [.349, .675, .852], green[..., None])
    base = mix(bare[..., None], crust, oxide[..., None])
    rough = ((.612 if chased else .574) - .092*polish + .038*scale +
             .023*tooth + .017*dust + .015*grain + .117*stain + .24*oxide + .17*pits)
    orm = vec(.987 - .052*stain - .225*pits, rough, .996 - .75*oxide - .096*stain - .13*pits)
    height = (-.52*hammer - .43*pits + .117*lip + .094*oxide + .083*scale +
              .065*tooth + .043*dust + .024*grain) * (.57 if chased else 1.)
    dx = np.roll(height, 1, axis=1) - np.roll(height, -1, axis=1)
    dy = np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)
    normal = .5 + .5*unit(vec(dx, dy, 2.))
    return tuple(np.ascontiguousarray(np.rint(255*saturate(q)), dtype=np.uint8)
                 for q in (base, orm, normal))


def finish(shade, wear=0., salts=0., recess=0.):
    """Linear glTF COLOR_0. Oxide collects in hollows, away from worn edges."""
    wear = saturate(np.asarray(wear))[..., None]
    salts = saturate(np.asarray(salts))[..., None]
    recess = saturate(np.asarray(recess))[..., None]
    colour = mix([.429, .471, .528], [.042, .640, .904], salts)
    colour = mix(colour, [.984, .913, .644], wear)
    return colour * np.asarray(shade)[..., None] * (1. - .71*recess)


def neck(a, v, shade):
    # The leading edge and arch stay warm. The concave throat, mane roots
    # and the bands under the four phalerae cool toward green bronze.
    around = np.cos(a)
    bow = np.exp(-((v - .61)/.32)**2)
    crest = np.exp(-((around + .59 + .17*np.cos(v*6.))/.17)**2)
    chest = np.exp(-((around - .79 + .13*np.sin(v*5.))/.165)**2)
    root = np.exp(-((v - .122)/.083)**2)
    throat = np.exp(-((around - .29 - .24*np.cos(v*5.))/.324)**2)
    ear = smooth((v - .702)/.214)
    recess = .64*root + .56*smooth((-around - .72)/.28) + .68*ear
    return finish(shade, bow*(.66*crest + .64*chest) + .083*around**2,
                  .86*throat*(1-.55*ear) + .68*root + .85*smooth((-around - .65)/.35), recess)


def barrel(p, shade):
    x, y, z = np.moveaxis(p, -1, 0)
    breast = np.exp(-((abs(x)-.42)/.316)**2 - ((y-2.06)/.46)**2 - ((z-1.52)/.43)**2)
    haunch = np.exp(-((z+1.18)/.53)**2 - ((y-2.25)/.47)**2)
    withers = np.exp(-((z-.74)/.58)**2 - ((y-2.52)/.54)**2)
    curl = np.exp(-((y-1.86-.29*(z+.14)**2)/.35)**2 - ((z+.19)/.89)**2)
    harness = np.exp(-((y-2.17)/.138)**2)*smooth((z-.64)/.79)
    heel = smooth((1.78-y)/.37)
    return finish(shade, .70*breast + .45*haunch + .44*withers,
                  .87*curl + .63*harness + .48*heel, .66*harness + .27*heel)


def face(p, shade):
    x, y, z = np.moveaxis(p, -1, 0)
    nasal = np.exp(-(x/.067)**2 - ((z-.54)/.45)**4) * smooth((y+.011)/.098)
    brow = np.exp(-((abs(x)-.17)/.067)**2 - ((y-.157)/.058)**2 - ((z-.22)/.134)**2)
    orbit = np.exp(-((z-.235)/.109)**2 - ((y-.072)/.072)**2)
    cheek = np.exp(-((y+.026-.097*(z-.29))/.052)**2 - ((z-.49)/.247)**2)
    hollow = np.exp(-((y+.114)/.093)**2 - ((z-.397)/.243)**2)
    poll = np.exp(-((z+.122)/.112)**2 - ((y+.071)/.21)**2)
    chased = finish(shade, .89*nasal + .98*brow + .74*cheek,
                    .95*hollow + .77*poll + .74*orbit, .97*orbit + .36*hollow + .42*poll)
    # Stop the face paint before the hinge and both lip surfaces. Keep
    # every moving jowl and jaw vertex at its original scalar shade.
    mask = np.maximum(1.-smooth((z-.075)/.10), smooth((y+.043)/.096))
    return mix(shade[..., None], chased, mask[..., None])


def limb(a, y, shade):
    edge = np.maximum(0., np.cos(a))**5
    knuckle = np.exp(-((y-1.01)/.171)**2)
    brace = np.exp(-((y-.381)/.125)**2)
    tendon = np.exp(-((np.cos(a)+.42)/.46)**2)
    return finish(shade, .58*edge + .46*knuckle + .27*brace,
                  .73*tendon + .48*brace, .43*np.exp(-((y-.9)/.087)**2))
