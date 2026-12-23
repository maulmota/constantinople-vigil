"""One-metre, seamless material tiles for the Bellfounder.

cast() returns sRGB reflectance, linear ORM and OpenGL tangent normals.
The first tile multiplies the artist's linear metal tint. No light source,
emission or silhouette details are baked into these maps. V increases down
the image, matching the casting's 1 - height texture coordinates.
"""
from pathlib import Path

import numpy as np
from scipy.ndimage import map_coordinates


SIZE = 1024
TINT = {"patinated": "B48655", "chased": "FED077"}


def fade(x):
    x = np.clip(x, 0., 1.)
    return x * x * (3. - 2. * x)


def mix(a, b, t):
    return a + t * (b - a)


def colour(values):
    return np.asarray(values, dtype=np.float32)


def texture(q):
    return np.ascontiguousarray(np.rint(np.clip(q, 0., 1.) * 255.), dtype=np.uint8)


def stamps(rng, chased):
    """Overlapping planishing blows with bevels, pinholes and broken lips.

    Stamp each elliptical depression on a torus. All distances below are in
    texels, approximately millimetres at the intended scale.
    """
    tool, pores, rims = [np.zeros((SIZE, SIZE), dtype=np.float32) for _ in range(3)]
    if chased:
        shapes = [(1600, 9., 24.), (220, 1.5, 3.5), (1500, .58, 1.35)]
    else:
        shapes = [(870, 15., 36.), (650, 1.8, 4.2), (2800, .55, 1.75)]
    for k, (count, low, high) in enumerate(shapes):
        for _ in range(count):
            u, v = rng.uniform(0, SIZE, 2)
            r = rng.uniform(low, high)
            w = r * rng.uniform(.45 if k == 0 else .7, 1.)
            tilt = rng.normal(0., .28) if k == 0 and chased else rng.uniform(0., np.pi)
            reach = int(np.ceil(r + 2.))
            px = np.arange(-reach, reach + 1)
            x = px[None, :] - u % 1
            y = px[:, None] - v % 1
            s, c = np.sin(tilt), np.cos(tilt)
            a, b = (c*x + s*y) / r, (c*y - s*x) / w
            d = np.sqrt(a*a + b*b)
            ix = np.ix_((int(v) + px) % SIZE, (int(u) + px) % SIZE)
            if k == 0:
                # A blow has a broad flat bottom, with displaced metal at its edge.
                dent = fade((1 - d)*2.) * (1. - .24*a)
                lip = np.exp(-((d - .89)*8.)**2) * .22
                tool[ix] += (lip - dent) * rng.uniform(.45, 1.)
            else:
                wear = rng.uniform(.46, 1.)
                dip = fade((1. - d)*r + .4) * wear
                lip = np.exp(-((d - 1.)*r*1.4)**2) * wear
                pores[ix] = np.maximum(pores[ix], dip)
                rims[ix] = np.maximum(rims[ix], lip)
    return tool, pores, rims


def cast(style: str):
    """Generate a fresh, deterministic RGB8 tuple. Does not touch the disk."""
    if style not in TINT:
        raise ValueError("Expected patinated or chased")
    chased = style == "chased"
    rng = np.random.default_rng(19461 if chased else 19443)
    v, u = np.indices((SIZE, SIZE), dtype=np.float32) / SIZE

    def field(nx, ny=None, dx=0., dy=0.):
        # Sample periodic cubic splines including the two wrapped edge cells.
        ny = ny or nx
        table = rng.standard_normal((ny, nx), dtype=np.float32)
        return map_coordinates(table, ((v + dy)*ny, (u + dx)*nx), mode="grid-wrap", order=3)

    basin = field(5)
    drift = field(9)
    shift = field(17)
    eddy = field(57)
    warp = .028*shift + .0048*eddy
    island = field(13, 17, warp, .019*drift)
    chip = field(33, 37, .008*eddy, .012*shift)
    grit = field(121)
    crystal = field(283)
    sand = rng.standard_normal(u.shape, dtype=np.float32)
    hammer, pits, rims = stamps(rng, chased)

    # Gravity draws dissolved salts down the casting. The rivulets split,
    # taper and collect in pitting instead of forming uniform green stripes.
    path = .0042*drift + .0017*shift + .00052*eddy
    thread = field(86, 5, path)
    rain = field(37, 4, path)
    runoff = fade(.95*thread + .45*rain - .44) * fade(.63*island - .24*drift + .75)
    pits *= .36 + .64*fade(.44*chip + .38*eddy + .45)
    stain = (.29*basin + .30*island + .195*chip + .15*eddy + .09*grit +
             .064*crystal + .058*sand + .51*runoff - .086*hammer + .53*pits)
    mineral = fade((stain - (.91 if chased else .43)) * 2.55)
    bloom = fade((stain - (.72 if chased else .22)) * 2.12)
    verdigris = fade(.51 + .19*chip + .11*crystal + .12*eddy + .09*sand)
    # Abrasion differs between the polished mouldings and the rough cast
    # body. Horizontal tool marks follow the circumference of the bell.
    lathe = field(6, 419, .003*island, .002*shift)
    polish = fade(.64*basin - .25*chip + .4*drift + .33)
    mark = fade((abs(lathe) - 1.32)*1.4) * fade(.63*chip + .47*shift + .24)
    speck = .011*sand + .013*crystal + .012*grit
    if chased:
        bare = (.928 + .016*drift + .016*island + .012*chip + .012*lathe +
                .015*hammer + .026*polish + .75*speck - .115*mark)
        abrasion = .58*pits + .26*bloom
        height = (.33*hammer - .43*pits + .13*rims + .06*mineral + .043*lathe +
                  .025*crystal + .018*sand + .037*grit - .084*mark)
        rough = (.454 + .024*chip + .031*lathe + .018*crystal + .026*hammer -
                 .07*polish + .065*mark + .31*bloom + .26*pits)
        oxide = mix(colour([.123, .225, .32]), colour([.225, .428, .70]), verdigris[..., None])
    else:
        bare = (.873 + .025*drift + .024*island + .021*chip + .012*eddy +
                .014*hammer + .034*polish + speck - .11*mark)
        abrasion = .71*pits + .32*bloom + .07*runoff
        height = (.83*hammer - .89*pits + .21*rims + .19*mineral + .081*eddy +
                  .13*chip + .114*grit + .087*crystal + .053*sand - .094*mark)
        rough = (.663 + .043*drift + .041*grit + .027*crystal + .019*sand -
                 .076*polish + .08*mark + .24*bloom + .27*pits)
        oxide = mix(colour([.132, .332, .467]), colour([.315, .692, .973]), verdigris[..., None])

    substrate = bare[..., None] * colour([1., 1., .994])
    substrate *= (1. - abrasion[..., None]*colour([.78, .87, .91]))
    albedo = mix(substrate, oxide, mineral[..., None])
    albedo *= (1. + .033*rims - .16*pits)[..., None]
    ao = .985 - .31*pits - .052*bloom + .018*np.minimum(hammer, 0.)
    metallic = .995 - .79*mineral - .105*bloom - .135*pits
    orm = np.stack((ao, rough, metallic), axis=2)
    # Green is positive up in the tangent map. The UE importer inverts it
    # once. Use periodic central differences so the mip chain has no seam.
    dx = np.roll(height, 1, axis=1) - np.roll(height, -1, axis=1)
    dy = np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)
    normal = np.stack((dx, dy, np.full_like(dx, 2.)), axis=2)
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    return texture(albedo), texture(orm), texture(.5 + .5*normal)


if __name__ == "__main__":
    from PIL import Image

    folder = Path(__file__).resolve().parents[3] / "Saved/Next/Foundry/Mask"
    folder.mkdir(parents=True, exist_ok=True)
    for name in TINT:
        for suffix, pixels in zip(("base", "orm", "normal"), cast(name)):
            path = folder / f"{name}-{suffix}.png"
            Image.fromarray(pixels).save(path, compress_level=3)
            print(path, flush=True)
