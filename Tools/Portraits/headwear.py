"""Class silhouettes and head-worn fittings, authored in eye-local centimetres."""
from __future__ import annotations

import numpy as np

from anatomy import fade
from portrait_gltf import normalize
from workshop import X, Y, Z, TAU, PI, path, basis


BRASS = np.array([211., 158., 84.])
GOLD = np.array([237., 188., 106.])
COPPER = np.array([122., 63., 32.])


def weave(ws, p, outward, radius, turns, *, heavy=False):
    """The three sections alternate over and under at successive crossings."""
    t = np.linspace(0, 1, len(p))
    forward = normalize(np.gradient(p, axis=0))
    normal = np.broadcast_to(outward, p.shape)
    right = normalize(np.cross(forward, normal))
    normal = normalize(np.cross(right, forward))
    strength = np.broadcast_to(np.asarray(radius), t.shape)
    for i in range(3):
        phase = TAU * (turns * (t + .05 * (t ** 2 - t)) + i / 3)
        weave_x = right * np.sin(phase)[:, None]
        weave_z = normal * np.sin(phase * 2.)[:, None]
        strand = p + strength[:, None] * (weave_x + .69 * weave_z)
        tint = COPPER * [1.09, .94, 1.01][i]
        width = strength * (.746 + .068 * np.cos(phase * 2.))
        ws.hair.tube(strand, width, tint, 7 if heavy else 5, tile=.42)
        # Slightly lifted fibres trace the changing tangent of each section.
        for side in [-1., 1.] if heavy else [1.]:
            hairline = strand + width[:, None] * (.77 * normal + .279 * right * side)
            ws.cards.lock(hairline, width * .94, tint * (1.24 - side * .08), normal,
                          1 if heavy else 2, arch=.26, reverse=(i == 2))


def varangian(ws, scalp):
    rng = ws.rng
    gold = ws.batch("Hoop", metal=.84, rough=.30, finish="brass")
    # Anatomical left only. The upper arc rests inside the ear lobe.
    earlobe = np.array([7.39, -5.04, 6.75])
    axis = normalize(np.array([.74, -.08, -.67]))
    gold.hoop(earlobe, axis, .58, .121, GOLD, sides=22, wires=7)
    gold.oval(earlobe + .445 * Y + .25 * Z, [.144, .122, .144], BRASS)
    # Two narrow, interwoven sections sweep above each temple into the
    # central plait. The lower section stays clear of the ear.
    for side in [-1., 1.]:
        for row in [0, 1]:
            t = np.linspace(0., 1., 53)
            lon = side * (.52 + 2.57 * t + row * .09)
            phi = .566 - .554 * t + row * .173 - .124 * np.sin(PI * t)
            phi += .052 * np.sin(t * TAU * 1.4) + .031 * side
            a = scalp.line(lon)
            phase = (phi - a) / (PI / 2 - a)
            thick = np.maximum(.245, scalp.lift(lon, np.maximum(.0, phase)))
            root = fade(t / .12) * (1 - fade((t - .83) / .17))
            p, n = scalp.skull(lon, phi, thick + .09 + .47 * root + .093 * np.sin(PI * t))
            r = (.32 if not row else .247) * (.23 + .77 * fade(t / .19)) * (1. - .54 * fade((t - .86) / .14))
            weave(ws, p, n, r, 3.12 - row * .21)
        # The loose wisp falls in front of the right ear only.
        if side < 0:
            for i in range(6):
                knots = np.array([[-1.17, 8.67, 14.57], [-1.61, 7.87, 15.43], [-2.08, 6.73, 15.72],
                                  [-3.7, 5.45, 15.25], [-5.14, 3.53, 14.94],
                                  [-5.97, 1.3, 13.66], [-6.24, -.83, 12.85],
                                  [-6.43, -2.81, 12.57], [-6.37, -5.71, 12.45]])
                knots += rng.normal(0, .117, knots.shape)
                knots[-1, 1] += rng.uniform(-1.32, 2.11)
                ws.cards.lock(path(knots, 20), np.linspace(.18, .037, 20),
                              COPPER * rng.uniform(.86, 1.13), [-.71, 0., .66], 2 + i % 2)
        # Nape locks turn in toward the braid, away from the collar.
        for i in range(13):
            t = np.linspace(0., 1., 11)
            lon = side * (np.linspace(1.84 + .061 * i, PI - .042, len(t)))
            phi = (.04 - .035 * i) + .037 * np.sin(t * PI * 1.6) - .29 * t
            p, n = scalp.skull(lon, phi, .86 + rng.uniform(-.062, .24))
            ws.cards.lock(p, np.linspace(.88, .73, len(p)), COPPER * rng.uniform(.78, 1.24),
                          n, i % 2, arch=.19)
    # The lower braid rests over the fur and the raised centre mantle seam.
    # Coordinates follow the measured back profile of the new Arsenal dress.
    p = path([[0., 2.6, -2.64], [.18, -1.04, -4.46], [.28, -4.87, -7.75],
              [.12, -8.43, -12.69], [-.18, -11.61, -15.68], [-.38, -15.68, -18.77],
              [-.16, -19.5, -20.35], [.38, -25.1, -20.75], [.47, -32.9, -21.88],
              [.09, -37.83, -21.53]], 103)
    t = np.linspace(0, 1, len(p))
    width = (1.89 - .71 * t) * (.45 + .55 * fade(t / .12)) * (1. - .55 * fade((t - .92) / .08))
    ws.begin_plait(p)
    weave(ws, p, -Z, width, 3.18, heavy=True)
    # A simple hide thong binds the tail. The end breaks into several tufts.
    end = p[-1]
    for i in range(3):
        ws.hair.hoop(end + Y * (i - 1) * .211, [0., -1., -.11], .914, .166, [94, 54, 31], 18, 6)
    for i in range(19):
        a = TAU * i / 19
        lateral = np.sin(a) * X + np.cos(a) * Z
        t = np.linspace(0., 1., 9)
        length = rng.uniform(7.32, 10.23)
        tuft = end + lateral * (.52 + .74 * np.sin(t * PI * .75))[:, None]
        tuft -= length * t[:, None] * Y
        tuft += X * (.34 * np.sin(t * TAU + a))[:, None] + Z * (.67 * t)[:, None]
        if i % 2 == 0:
            ws.hair.tube(tuft, .39 * (1. - .94 * t), COPPER * rng.uniform(.75, 1.26), 4)
        ws.cards.lock(tuft, .64 + .261 * np.sin(PI * t), COPPER * rng.uniform(.83, 1.36), lateral, i % 3)


def melodos(ws, scalp):
    """A close-fitting ivory kerchief, nape bun and a fitted gold circlet."""
    rng = ws.rng
    silk = ws.batch("Silk", rough=.76, finish="silk")
    gold = ws.batch("Gold", rough=.31, metal=.83, finish="brass")
    gem = ws.batch("Amethyst", rough=.19, metal=.25)
    # The wrap rises at the front, and gathers toward the base of the bun.
    def edge(lon):
        return .196 + .603 * np.cos(lon) + .024 * np.sin(lon * 3. + .44)

    def wrap(lon, phi, extra=0):
        dist = (phi - edge(lon)) * 10.
        spread = .4 - .37 * np.cos(lon)
        # Long folds hang lower at the nape and tighten at the temples.
        q = dist + spread * (.64 * np.sin(2 * lon - .3) + .31 * np.sin(5 * lon + .4 * dist))
        rear = fade((1. - np.cos(lon)) * .78) * np.cos(phi) ** 2
        ridge = (.34 * np.exp(-((q - 1.6) / .55) ** 2)
                 + .42 * np.exp(-((q - 3.77) / .81) ** 2)
                 + .52 * np.exp(-((q - 5.89) / 1.05) ** 2)
                 + .26 * np.exp(-((q - 9.4) / .68) ** 2))
        omega = 7 * lon + 1.32 * dist
        wrinkle = .059 * np.sin(5 * lon + dist * .77) + .047 * np.sin(omega)
        fullness = 1.43 + .24 * fade(dist / 1.68) + (.38 + ridge + wrinkle) * rear
        fullness += .067 * np.cos(omega) * np.cos(phi) + extra
        return scalp.skull(lon, phi, fullness)

    a, t = np.meshgrid(np.linspace(-PI, PI, 77),
                       np.r_[.0, .009, .024, np.linspace(.041, .9998, 28)])
    phi = edge(a) + (PI / 2 - edge(a)) * t
    p, n = wrap(a, phi)
    # Return the folded edge under the cloth so it sits on the hair.
    p[0] -= n[0] * .49
    p[1] -= n[1] * .12
    uv = np.stack([a * 11 / TAU, phi * 2.4], axis=-1)
    color = np.array([244., 234., 213.]) * (.925 + .063 * fade(t / .08))[:, :, None]
    silk.sheet(p, color, uv, outward=n)
    seam, seam_n = wrap(a[0], edge(a[0]) + .028, .012)
    silk.tube(seam, .080, [245., 227., 197.], 5, facing=seam_n, flat=.69)
    # Two restrained, irregular pleats meet on the back of the head.
    for side in [-1., 1.]:
        t = np.linspace(0, 1, 34)
        lon = side * (1.79 + 1.45 * t)
        phi = edge(lon) + .17 + .07 * np.sin(TAU * t + side)
        line, n = wrap(lon, phi, .055)
        silk.tube(line, .108 + .226 * np.sin(PI * t), [223., 211., 193.],
                  7, facing=n, flat=.77, tile=2.)
    # The circlet hooks under the folds behind the ear. Both edges are rolled.
    a = np.linspace(-2.12, 2.12, 65)
    turn = fade((abs(a) - 1.61) / .29)
    phi = edge(a) + .124 + .019 * np.cos(a)
    surface, normals = [], []
    for dy, extra in [(-.029, .012), (-.026, .086), (.026, .086), (.029, .012)]:
        p, n = wrap(a, phi + dy, extra - .44 * turn)
        surface.append(p)
        normals.append(n)
    gold.sheet(np.stack(surface), GOLD, outward=np.stack(normals))
    for side in [-1, 1]:
        p, n = wrap(a, phi + .025 * side, .108 - .44 * turn)
        gold.tube(p, .055, [250., 209., 136.], 5, facing=n)
    center, normal = wrap(np.array(0.), edge(0.) + .143, .155)
    normal = normalize(normal + .45 * Z)
    gold.lathe(center, normal, [(.493, -.11), (.544, .018), (.548, .14), (.491, .196),
                                (.415, .214), (.388, .101), (.379, -.08)], GOLD, 24)
    gem.oval(center + normal * .159, [.425, .427, .211], [121., 51., 121.], 18, 8, axis=normal)
    gold.hoop(center + normal * .186, normal, .436, .033, [241, 193, 133], 20, 5)
    # Low coiled chignon gathered into the wrap. A directionally brushed
    # core supports the finer strands and prevents a see-through silhouette.
    bun = np.array([-.12, -4.47, -3.41])
    radii = np.array([4.48, 3.54, 3.14])
    ws.hair.oval(bun, radii, [47., 36., 33.], 30, 13)
    for i in range(50):
        offset = TAU * i / 50
        t = np.linspace(0., 1., 13)
        theta = offset + 2.3 * t
        e = -.93 + 2.62 * t
        unit = np.stack([np.cos(theta) * np.cos(e), np.sin(theta) * np.cos(e), -np.sin(e)], axis=-1)
        p = bun + unit * (radii + rng.uniform(.03, .28))
        n = normalize(unit / radii)
        ws.cards.lock(p, rng.uniform(.44, .81), np.array([48, 38, 36]) * rng.uniform(.83, 1.46),
                      n, i % 3, arch=.22)


def capline(lon):
    return .098 + .292 * np.cos(lon) + .052 * np.sin(lon - .29) + .018 * np.cos(3 * lon)


def alchemist(ws, scalp):
    """Tight flax wrap. Two broad crossing turns and a narrow strip of clean selvedge."""
    linen = ws.batch("Linen", rough=.84, finish="flax")
    rng = ws.rng
    unbleached = np.array([170., 139., 105.])
    char = np.array([44., 38., 34.])

    def fabric(lon, phi, lift=0.):
        offset = 1.046 + .065 * np.cos(lon * 9. - phi * 13.) + .04 * np.sin(17. * lon + 5 * phi)
        offset += .25 * np.exp(-((phi - .98 - .16 * np.sin(lon - .51)) / .094) ** 2)
        offset *= np.cos(phi) ** 2 * .4 + .62
        p, n = scalp.skull(lon, phi, offset + lift)
        return p, n

    def patina(a, phi):
        b = a + .086 * np.sin(phi * 15 - 3 * a) + .071 * np.cos(11 * a + 6 * phi)
        q = .38 + .34 * np.sin(3 * b + 4 * phi) + .33 * np.sin(7 * b - 4.9 * phi)
        q += .19 * np.sin(14 * b + 14 * phi) + .11 * np.cos(23 * b - 18 * phi)
        q = .12 + .83 * fade(q)
        return char * (1 - q[..., None]) + unbleached * q[..., None]

    a, t = np.meshgrid(np.linspace(-PI, PI, 79), np.r_[.0, .013, .033, np.linspace(.064, .9999, 22)])
    phi = capline(a) + t * (PI / 2 - capline(a))
    base, n = fabric(a, phi, .21 * np.cos(3 * a) * (1 - t) ** 2)
    # The lateral fold returns under itself at the temple. No paper-thin edge.
    base[0] -= n[0] * .75
    base[1] -= n[1] * .16
    uv = np.stack([a * 9. / TAU, phi * 1.54], axis=-1)
    linen.sheet(base, patina(a, phi), uv, outward=n)
    for turn in [0, 1]:
        a, t = np.meshgrid(np.linspace(-PI, PI, 89), [0., .034, .083, .224, .41, .63, .82, .94, .98, 1.])
        # Opposed diagonals overlap just off the centre of the brow.
        pitch = np.sin(a - .14 + PI * turn)
        low = capline(a) + [.006, .356][turn] + (.025 if turn == 0 else .174) * pitch
        span = .38 + (.164 if turn == 0 else -.118) * pitch
        phi = low + t * span
        amplitude = .27 + .06 * np.sin(a * 8 + 5.55 * t)
        height = amplitude + .10 * np.cos(TAU * t + 1.64 * np.sin(a * 3))
        height += .18 * np.sin(PI * t) ** 2 + .054 * np.cos(13 * a + t * TAU * 2)
        height -= .55 * (1 - fade(t / .083)) + .44 * fade((t - .93) / .07)
        if turn == 0:
            height += .065 * fade((t - .34) / .44)
        else:
            height += .24 * (1 - fade(t / .53))
        p, n = fabric(a, phi, height)
        rgb = patina(a + turn, phi)
        rgb *= (1. - .23 * fade((t - .86) / .1))[..., None]
        uv = np.stack([a * 10. / TAU, t * .72], axis=-1)
        linen.sheet(p, rgb, uv, outward=n)
        if turn == 0:
            seam = p[2]
            linen.tube(seam, .051, rgb[2] * 1.22, 4, facing=n[2], flat=.72)
        else:
            edge = .079 + .058 * np.sin(a[0] * 2 + .81)
            strip = p[2:4].copy()
            strip[1] = p[2] * (1 - edge[:, None] * 5) + p[3] * edge[:, None] * 5
            strip += n[2:4] * .041
            linen.sheet(strip, .59 * rgb[2:4] + .62 * unbleached, uv[2:4], outward=n[2:4])
    # Sparse fibre ends interrupt the lower seam, particularly near the ears.
    for i in range(76):
        a = rng.uniform(-PI, PI)
        t = np.linspace(0., 1., 4)
        phi = capline(a) + .044 - rng.uniform(.037, .072) * t
        p, n = fabric(a + t * rng.uniform(-.025, .036), phi, .23 * np.sin(PI * t))
        linen.tube(p, [.020, .018, .016, .006], unbleached * rng.uniform(.61, 1.14), 3, facing=n)
    full_beard(ws)


def full_beard(ws):
    """A swept, opaque underlayer behind the beard cards at arena distances."""
    from scipy.interpolate import PchipInterpolator

    rng = ws.rng
    core = ws.batch("BeardBase", rough=.81, finish="curls")
    # Each course travels from the median tuft to the base of the sideburn.
    rows = np.array([
        [[0,-8.66,17.90],[1.44,-8.98,17.71],[2.59,-8.1,17.1],[3.38,-6.68,16.32],
         [5.33,-5.52,14.91],[6.55,-4.29,11.48],[6.42,-2.19,8.41],[6.24,-2.14,6.74]],
        [[0,-9.63,18.43],[1.62,-9.88,18.09],[2.76,-9.05,17.52],[3.99,-8.02,16.91],
         [5.54,-7.55,15.52],[6.54,-6.38,12.89],[6.81,-5.18,9.18],[6.24,-4.41,6.91]],
        [[0,-12.3,18.25],[1.69,-12.28,18.03],[2.71,-12.12,17.66],[4.15,-11.46,17.08],
         [5.61,-10.16,15.85],[6.38,-8.84,13.13],[6.59,-7.33,9.52],[5.79,-6.63,6.65]],
        [[0,-14.53,16.92],[1.52,-14.47,16.82],[2.62,-14.03,16.48],[3.76,-13.31,15.93],
         [5.24,-12.09,14.26],[5.97,-10.22,12.19],[6.21,-9.24,9.55],[5.62,-8.34,6.45]],
        [[0,-14.89,14.24],[1.71,-14.81,14.05],[2.55,-14.48,13.76],[3.52,-13.91,13.19],
         [4.73,-12.52,11.9],[5.54,-11.38,10.2],[5.7,-10.31,8.66],[5.05,-9.63,6.84]],
        [[0,-12.17,8.48],[1.2,-12.23,8.18],[2.13,-12.11,8.22],[3.09,-11.74,8.03],
         [3.92,-11.2,7.61],[4.39,-10.73,7.37],[4.76,-10.25,7.07],[4.56,-9.81,6.51]],
    ])
    u = np.linspace(-1., 1., 61)
    v = np.linspace(0., 1., 27)
    left = rows[:, 1:][:, ::-1] * [-1., 1., 1.]
    xcurves = PchipInterpolator(np.linspace(-1., 1., 15), np.concatenate([left, rows], axis=1), axis=1)(u)
    p = PchipInterpolator([0., .21, .48, .68, .82, 1.], xcurves)(v)
    t, h = np.meshgrid(u, v)
    n = normalize(np.cross(np.gradient(p, axis=0), np.gradient(p, axis=1)))
    p += n * (.053 * np.sin(t * 47 + .77 * np.sin(22 * h)) + .046 * np.sin(t * 113 - 19 * h))[..., None]
    silver = .21 + .67 * fade((abs(t + .018 * np.sin(h * 8.3)) - .045) / .25)
    value = 43. + 142. * silver + 11. * np.sin(52 * t + 8 * h) + 17. * np.sin(93 * t - 6 * h)
    # Soften the transition at the roots, where grey growth meets the skin.
    p[0] -= n[0] * .32
    p[1] -= n[1] * .13
    rgb = (value * (.54 + .46 * fade(h / .23)))[..., None] * np.array([1., .956, .888])
    core.sheet(p, rgb, np.stack([t * 2.2, h * 2.4], axis=-1), outward=n)
    for i in range(338):
        row = rng.integers(0, 22)
        col = rng.integers(1, 60)
        tail = min(26, row + rng.integers(4, 9))
        s = np.linspace(0, 1, 7)
        mark = np.linspace(row, tail, len(s))
        j = mark.astype(int).clip(0, 25)
        weight = (mark - j)[:, None]
        mid = p[j, col] * (1 - weight) + p[j + 1, col] * weight
        norm = normalize(n[j, col] * (1 - weight) + n[j + 1, col] * weight)
        along = normalize(p[j, col + 1] - p[j, col - 1])
        phase = rng.uniform(-PI, PI) + s * rng.uniform(5.2, 10.1)
        mid += along * (.21 * np.sin(phase) + rng.uniform(-.24, .24))[:, None]
        mid += norm * (rng.uniform(.21, .46) * np.sin(PI * s) - .076 + .112 * np.cos(phase))[:, None]
        color = rgb[row, col] * rng.uniform(.74, 1.48)
        ws.cards.lock(mid, rng.uniform(.21, .42) * (.54 + .46 * np.sin(PI*s)), color, norm,
                      i % 3, arch=.36, cols=2, reverse=i % 2)
    # Fine short grey curls between the jaw, ear and temple. These bridge the
    # sideburn instead of leaving a hard, uninterrupted cut across the cheek.
    for side in [-1, 1]:
        for i in range(88):
            col = 30 + side * rng.integers(12, 29)
            s = np.linspace(0., 1., 7)
            q = p[:7, col].copy()
            along = normalize(p[:7, col + 1] - p[:7, col - 1])
            near = n[:7, col]
            q += rng.uniform(.07, 1.05) * (1 - s)[:, None] * Y
            q += along * (.28 * np.sin(s * 8 + i) + rng.uniform(-.33, .33))[:, None]
            q += near * (.06 + .38 * np.sin(s * PI) + .10 * np.cos(i + 4 * s))[:, None]
            brush = np.array([148., 142., 131.]) * rng.uniform(.57, 1.33)
            ws.cards.lock(q, .056 + .195 * np.sin(PI*s), brush, near, 1 + i % 3, cols=2)
        for i in range(24):
            s = np.linspace(0., 1., 7)
            z = rng.uniform(7.34, 9.72)
            root = np.array([side * 7.02, rng.uniform(-2.22, -.66), z])
            end = np.array([side * 6.97, rng.uniform(-5.68, -4.3), z + 1.])
            route = root + s[:, None] * (end - root)
            route += np.sin(PI * s)[:, None] * X * side * rng.uniform(.04, .3)
            route += np.sin(TAU * s + i)[:, None] * Z * .14
            ws.cards.lock(route, .12 + .17 * np.sin(PI * s), [125 + i, 121 + i, 112 + i], side * X,
                          i % 3, cols=2)


def whiskers(ws):
    """Refit individual whisker cards to Yusuf and grade each clump.

    Whole connected cards are retained at the beard boundary, keeping the
    tapered tips and their original alpha coverage. No brow or head hair is
    copied from the base. The new moustache stays dark and the sideburns
    pick up the silver of the curls on the temples.
    """
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components

    src = ws.out.src
    data, faces = src.surface("Groom")
    p = ws.sculpt.surface(data["POSITION"].astype("d") * 100., "Groom")
    p[:, 1] -= ws.sculpt.person.eye_y
    graph = coo_matrix((np.ones(faces.size), (faces.ravel(), faces[:, [1, 2, 0]].ravel())),
                       shape=(len(p), len(p)))
    n, groups = connected_components(graph, directed=False)
    count = np.bincount(groups, minlength=n)
    center = np.stack([np.bincount(groups, weights=v, minlength=n) / count for v in p.T], axis=1)
    x, y, z = center.T
    select = (z > 6.4) & (y < -1.67) & (abs(x) < 7.63)
    keep = select[groups]
    renumber = np.cumsum(keep) - 1
    tris = renumber[faces[keep[faces[:, 0]]]]
    assert len(tris) > 4300 and np.all(keep[faces[keep[faces[:, 0]]]])
    # Bring in the breadth near the jaw and taper the bottom of the chin.
    p[:, 0] *= 1. - .052 * fade((abs(p[:, 0]) - 4.12) / 2.68)
    p[:, 1] += .258 * fade((-p[:, 1] - 12.1) / 1.5)
    p[:, 2] += .047 * fade((p[:, 2] - 12.) / 4.)
    p[:, 1] += ws.sculpt.person.eye_y
    data["POSITION"] = p * .01
    grey = fade((abs(x) - .97) / 2.97)
    moustache = (1. - fade((abs(x) - 2.14) / 1.04)) * fade((y + 9.2) / 1.13)
    grey = grey * (.86 + .16 * fade((-y - 7.12) / 3.17)) * (1 - moustache)
    variation = ws.rng.uniform(.54, 1.36, len(x))
    dark = np.array([.061, .048, .041])
    silver = np.array([.67, .633, .557])
    brightness = (dark + (silver - dark) * grey[:, None]) * variation[:, None]
    # Interleave fine lighter streaks with the deeper sections of the beard.
    bright = ws.rng.uniform(size=len(x)) < .083
    brightness[bright] += np.array([.188, .184, .166])
    original = data["COLOR_0"][:, :3].mean(axis=1)
    data["COLOR_0"] = np.clip(brightness[groups] * (.69 + 1.24 * original[:, None]), 0., 1.)
    material = ws.out.remap("Groom")
    material["alphaCutoff"] = .205
    material.pop("occlusionTexture", None)
    ws.out.append("Beard", {k: v[keep] for k, v in data.items()}, tris, material)
