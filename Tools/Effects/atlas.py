"""Build the combat texture atlas. No source art, fonts or network required.

The upper half is a one-second loop of rising lamp oil. The lower half holds
smoke and all masks shared by the three runtime materials. Frames have their
own gutters so transparent borders never sample adjacent material families.
"""
from pathlib import Path
import hashlib
import sys
import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
TILE = 256
PAD = 4
SIZE = TILE - 2 * PAD
Y, X = (np.mgrid[:SIZE, :SIZE] + .5) / SIZE
U, V = 2 * X - 1, 2 * Y - 1
R = np.hypot(U, V)
A = np.arctan2(V, U)
rng = np.random.default_rng(1150)
noise = rng.random((256, 256))


def sat(n):
    return np.clip(n, 0., 1.)


def smooth(a, b, n):
    t = sat((n - a) / (b - a))
    return t * t * (3. - 2. * t)


def field(x, y, iy=256):
    """Smooth wrapped scalar noise with adjustable vertical period."""
    a, b = np.floor(x).astype(int), np.floor(y).astype(int)
    u, v = smooth(0., 1., x - a), smooth(0., 1., y - b)
    return (((1. - u) * noise[b % iy, a & 255] + u * noise[b % iy, (a + 1) & 255]) * (1. - v)
            + ((1. - u) * noise[(b + 1) % iy, a & 255] + u * noise[(b + 1) % iy, (a + 1) & 255]) * v)


def clouds(x, y, f, t=0., scroll=32):
    return sum((.53, .265, .13, .075)[j] * field(x * f * 2 ** j + j * 31., y * f * 2 ** j + t * scroll * 2 ** j, scroll * 2 ** j) for j in range(4))


def pack(r, g=None, b=None, a=1.):
    g = r if g is None else g
    b = r if b is None else b
    f = np.stack(np.broadcast_arrays(r, g, b, a, X)[:4], axis=-1)
    # sRGB encode RGB. The shader receives linear RGB and unmodified coverage.
    f = sat(f)
    rgb = f[:, :, :3]
    f[:, :, :3] = np.where(rgb <= .0031308, rgb * 12.92, 1.055 * rgb ** (1. / 2.4) - .055)
    return np.round(f * 255).astype(np.uint8)


def oil_fire(t):
    """Advect a noisy moving flame front up the wick, tile seamlessly in time."""
    h = 1. - Y
    sway = clouds(X * .79, Y * 1.18, 3., t, 4) - .5
    fine = clouds(X + 4., Y, 5., t, 9) - .5
    x = U + (h * .84 + .12) * sway + .11 * fine
    billow = clouds(x * .71 + .28 * sway + 14., Y - fine * .16, 5., t, 7) - .5
    scroll = clouds(x + 18., Y - .17 * billow, 8., t, 9) - .5
    base = .89 - np.abs(x) * 1.08 - 1.08 * h + .99 * billow + .46 * fine + .29 * scroll
    hot_skin = np.exp(-16. * np.abs(base - .108))
    tongues = sat(.98 * base + .33 * hot_skin + .36 * scroll + .02)
    # Lift the coals from the boundary, char the tip. Remain red at distance.
    # Cooled soot drifts slightly farther than the fuel, especially at a
    # flame's tip. Its edge is feathered so a single tongue still reads
    # cleanly when its one-metre height fills the centre of a melee camera.
    soot = (smooth(-.31, -.09, base) * smooth(.26, .81, h + .34 * fine)
            * smooth(.071, -.069, base) * smooth(.15, .72, .48 + billow + scroll))
    colour = smooth(-.091, .095, base)
    alpha = ((smooth(-.14, .076, base) + .57 * soot) * smooth(.0, .108, h)
             * smooth(1., .77, h) * smooth(1., .74, np.abs(U)))
    return pack(.013 + colour * (.072 + 1.62 * tongues ** .91),
                .006 + colour * (.325 * tongues ** 1.22 + .96 * tongues ** 4.1),
                .003 + colour * (.051 * tongues ** 1.8 + .68 * tongues ** 6), alpha)


def glass_bay(section):
    """One half of a six-pane bay. The mesh mirrors U at its center.

    The three bands hold five, five and four rows. The remaining cell in
    the last band gives the smaller hand ward a neutral, tintable bevel.
    Keep this palette and order in sync with mage_glass.ts.
    """
    palette = np.array([[190, 9, 53], [20, 44, 206], [0, 170, 126],
                        [255, 163, 13], [18, 107, 235], [255, 255, 255]]) / 255.
    palette = np.where(palette <= .04045, palette / 12.92, ((palette + .055) / 1.055) ** 2.4)
    # Ruby, lapis, jade, amber and azure. The last row is the hand ward.
    rows = np.array([[3, 0, 3], [1, 4, 2], [1, 2, 3], [2, 3, 0], [1, 2, 3],
                     [1, 4, 2], [3, 1, 4], [0, 3, 1], [1, 0, 3], [4, 1, 0],
                     [3, 2, 1], [0, 3, 2], [3, 0, 3], [3, 3, 3], [5, 5, 5]])
    # FBrush.UV spans the first and last texel centers inside each gutter.
    s = np.minimum(2.99999, 3. * (SIZE * X - .5) / (SIZE - 1))
    t = np.minimum(4.99999, 5. * (SIZE * Y - .5) / (SIZE - 1))
    i, j = s.astype(int), t.astype(int) + 5 * section
    u, v = s % 1 - .5, t % 1 - .5
    hand = j == 14
    dye = palette[rows[j, i]]
    n = clouds(s + 5.3 * section, t + .36 * s, 1.3)
    wave = clouds(s - .24 * n, t + .44 * n, 4.6)
    marble = .5 + .5 * np.cos(75 * wave + 13 * n + 18 * v)
    fleck = np.exp(-37. * np.abs(wave - .55)) * (.3 + .7 * n)
    # The grozed edge lies in a narrow lead came. A separate gold fillet
    # catches light just inside it. Use broad enough lines for BC3 mips.
    edge = .5 - np.maximum(np.abs(u), np.abs(v)) + .008 * (wave - .5)
    lead = 1. - smooth(.024, .050, edge)
    bevel = np.exp(-51. * np.abs(edge - .071))
    relief = np.exp(-33. * np.abs(edge - .114)) * (.4 + .6 * n)
    # Brass engraving in the red and blue bands. An eight-lobed rosette
    # sits inside a double roundel, with small leaf points at the corners.
    r = np.hypot(u, v * 1.23)
    a = np.arctan2(v * 1.23, u)
    rose = (.46 * np.exp(-61. * np.abs(r - .27))
            + .53 * np.exp(-54. * np.abs(r - .307))
            + .71 * np.exp(-41. * np.abs(r - .148 - .061 * np.cos(a * 8)))
            + .82 * smooth(.067, .012, r))
    corner = np.exp(-56. * np.abs(np.hypot(.39 - np.abs(u), .39 - np.abs(v)) - .097))
    ornament = np.where(((j == 3) | (j == 7) | (j == 11)) & (i != 0), rose, 0.)
    ornament += corner * np.where(j == 0, .43, .22)
    ornament = np.where(hand, 0., ornament)
    enamel = (.090 + .17 * n + .09 * wave + .043 * fleck + .016 * marble)
    enamel *= .81 + .27 * np.sin(i * 17. + j * 27.) ** 2
    enamel = np.where(hand, .36 + .17 * wave, enamel)
    gold = (.67 * bevel + .13 * relief + .63 * ornament) * (.85 + .28 * wave)
    dark = .008 + .012 * n + .009 * marble
    coverage = (.46 + .063 * n + .057 * fleck + .53 * lead
                + .34 * bevel + .23 * ornament + .13 * relief)
    rgb = (dye * enamel[..., None] + (.008 + .018 * wave + .062 * fleck)[..., None])
    rgb += gold[..., None] * np.array([1., .56, .16])
    rgb = rgb * (1. - lead[..., None]) + dark[..., None] * lead[..., None] * [1., .79, .70]
    return pack(*np.moveaxis(rgb, 2, 0), coverage)


def texture_atlas():
    tiles = [oil_fire(i / 32.) for i in range(32)]
    for i in range(8):
        n = clouds(X + i * 7, Y, 4.)
        p = clouds(X + n * .29 + i * 17, Y - n * .22, 8.)
        tiles.append(pack(.47 + p * .7, a=smooth(.99, .14, R) * smooth(.23, .76, n + .46 * (p - .5))))
    f = clouds(X, Y, 6.)
    n = clouds(X + f * .19, Y + f * .17, 21.)
    seam = np.exp(-53. * np.abs(f - .49))
    glint = np.exp(-32. * np.abs(n - .54))
    q = R + (f - .5) * .17 + (n - .5) * .083
    shine = np.exp(-np.abs(q - .86) * 100.)
    oil = .48 + .52 * np.cos(f * 23 + n * 6 + q * 13)
    tiles.extend([
        pack(1.),                                                     # 40 base
        pack(1., a=np.exp(-4.9 * R * R) * smooth(1., .63, R)),       # 41 glow
        pack(1., a=(1. - sat(R)) ** .65),                            # 42 bead
        pack(1., a=(1. - sat(abs(V))) ** 2),                         # 43 streak
        pack(1., a=(1. - sat(abs(V))) ** .75 * smooth(1., .22, abs(U))),  # 44 fleck
        pack(.48 + .44 * n, a=smooth(.95, .48, q)),                 # 45 shadow
        pack(.055 + .069 * oil + .5 * shine, .038 + .06 * (1. - oil) + .52 * shine,
             .074 + .17 * n * oil + .26 * shine, smooth(.888, .859, q)),  # 46 oil
        pack(.14 + .9 * seam + .27 * glint, .019 + .33 * seam, .007, smooth(.889, .859, q)),  # 47 coal
        pack(.42 + .5 * f + .32 * seam + .28 * glint, a=.74 + .25 * n),   # 48 threat
        pack(.37 + .46 * f + .49 * glint, a=smooth(1., .45, np.abs(V)) * (.43 + n)),  # 49 ripple
        pack(.62 + .29 * n + .68 * glint, a=smooth(1., .61, np.abs(V)) * (.52 + n)),  # 50 foil
        pack(1., a=smooth(.95, .58, np.abs(V)) * smooth(1., .38, 1. - X)),  # 51 vane
        pack(.48 + .48 * n + .39 * seam, a=smooth(.99, .04, np.abs(V)) * smooth(.0, .12, X) * smooth(1., .85, X)),  # 52 ribbon
        pack(.16 + .57 * f + .32 * n + .41 * seam),                  # 53 stone
        pack(.68 + .25 * np.sin(191 * X) * np.sin(174 * Y) + .19 * f),  # 54 linen
        pack(.26 + .67 * n + .29 * glint + .23 * seam),              # 55 bronze
    ])
    for i in range(4):
        # Fractured mineral planes for 3-D stonework and copper leaf.
        cells = rng.uniform(-.24, 1.24, (42, 2))
        dist = np.hypot(X[:, :, None] - cells[:, 0], Y[:, :, None] - cells[:, 1])
        near = np.partition(dist, 1, axis=-1)
        seam = np.exp(-170. * (near[:, :, 1] - near[:, :, 0]))
        value = .38 + rng.random(42)[np.argmin(dist, axis=-1)] * .46 + .21 * n
        tiles.append(pack(value + .4 * seam, value + .21 * seam, value + .11 * seam))
    star = sat(1. - (R * (1.23 + .29 * np.cos(A * 6))))
    spark = sat(1. - np.minimum(abs(V), abs(U)) * 28.)
    tiles.append(pack(1., a=(star ** 1.45 + .4 * spark * (1. - sat(R)) ** .65) * smooth(1., .7, R)))
    tiles.extend(glass_bay(section) for section in range(3))          # 61..63 leaded enamel
    assert len(tiles) == 64
    return np.vstack([np.hstack([np.pad(a, ((PAD, PAD), (PAD, PAD), (0, 0)), mode="edge")
                                 for a in tiles[i:i + 8]]) for i in range(0, 64, 8)])


def check(rgba):
    """Catch tile seams, flipped UV masks, hard rims and discontinuous motion."""
    assert rgba.shape == (2048, 2048, 4)
    raw = rgba.reshape(8, TILE, 8, TILE, 4).transpose(0, 2, 1, 3, 4).reshape(64, TILE, TILE, 4)
    inner = raw[:, PAD:-PAD, PAD:-PAD]
    assert np.array_equal(raw, np.pad(inner, ((0, 0), (PAD, PAD), (PAD, PAD), (0, 0)), mode="edge"))
    assert np.array_equal(oil_fire(0.), oil_fire(1.)), "visible break in fire loop"
    assert np.array_equal(inner[0], oil_fire(0.)), "stale or incorrectly packed first frame"
    fire = inner[:32].astype(float) / 255.
    alpha = fire[:, :, :, 3]
    assert not np.any(alpha[:, (0, -1)]) and not np.any(alpha[:, :, (0, -1)]), "flame reaches image boundary"
    change = np.abs(np.roll(alpha, -1, axis=0) - alpha).mean(axis=(1, 2))
    assert .025 < change.min() and change.max() < .12 and change[-1] < change.mean() * 1.43
    edge = np.mean((alpha > .12) & (alpha < .88))
    soot = np.mean((fire[:, :, :, 0] < .2) & (alpha > .04))
    coals = np.mean((fire[:, :, :, 0] > .95) & (alpha > .9))
    assert edge > .1 and soot > .02 and coals > .03
    assert np.all(inner[40] == 255), "plain tile must preserve colour and opacity"
    assert inner[43, :, 128, 3].max() > 245 and not inner[43, (0, -1), :, 3].any()
    assert np.all(inner[53:60, :, :, 3] == 255), "opaque matter should have no holes"
    for section in range(3):
        windows = inner[61 + section]
        assert np.array_equal(windows, glass_bay(section)), "stale glass tile"
        # Check each join, center and bevel on the gold, blue and red bands.
        y = np.rint((np.arange(5) + .5) / 5 * (SIZE - 1)).astype(int)
        seams = np.rint(np.arange(4) / 3 * (SIZE - 1)).astype(int)
        bevels = np.rint((np.arange(3) + .071) / 3 * (SIZE - 1)).astype(int)
        clear = np.rint((np.arange(3) + .30) / 3 * (SIZE - 1)).astype(int)
        assert windows[y[:, None], seams, 3].min() >= 245, "open lead seam"
        assert windows[y[:, None], seams, :3].max() < 61, "bright lead"
        assert windows[y[:, None], bevels, 0].min() > 140, "missing gold fillet"
        assert windows[y[:, None], clear, 3].max() < 205, "opaque pane"
    print(f"VIGIL_FX_ATLAS_OK edge={edge:.3f} soot={soot:.3f} hot={coals:.3f} "
          f"mean_change={change.mean():.3f} wrap_change={change[-1]:.3f}")


if __name__ == "__main__":
    file = HERE / "T_VigilMatter.png"
    if "--check" in sys.argv:
        with Image.open(file) as source:
            check(np.asarray(source))
    else:
        rgba = texture_atlas()
        check(rgba)
        Image.fromarray(rgba).save(file)
    print(file, file.stat().st_size, hashlib.sha256(file.read_bytes()).hexdigest())
