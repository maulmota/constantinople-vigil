"""Art-directed 3D hair, eyebrows, eyelashes and headwear for the four fighters."""
from __future__ import annotations

import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import gaussian_filter
from scipy.spatial import cKDTree

from anatomy import bell, fade, sat
from portrait_gltf import normalize
from workshop import Workshop, X, Y, Z, PI, TAU, path


COLORS = {
    "ragna": np.array([120., 64., 34.]),
    "irene": np.array([46., 37., 35.]),
    "niketas": np.array([53., 37., 30.]),
    "yusuf": np.array([54., 48., 43.]),
    "thekla": np.array([99., 90., 78.]),
}
SILVER = np.array([179., 172., 161.])


def field(*values):
    return np.stack(np.broadcast_arrays(*values), axis=-1)


class Scalp:
    """Fit a continuous radial field to each sculpt, omitting ear and neck."""

    def __init__(self, ws):
        self.ws = ws
        self.name = name = ws.name
        mid, rx, rz, thickness = {
            "ragna": (6.77, 7.28, 9.70, .72),
            "irene": (5.31, 7.38, 9.17, .64),
            "niketas": (5.56, 7.18, 10.28, 1.43),
            "yusuf": (5.56, 7.48, 10.28, .47),
            "thekla": (6.73, 7.36, 9.65, .34),
        }[name]
        self.origin = np.array([0., .67, mid])
        self.scale = np.array([rx, 10.55, rz])
        self.thickness = thickness
        p = ws.local
        x, y, z = p.T
        ear = (abs(x) > rx - .45) & (y < 1.18) & (abs(z - mid) < 1.94)
        keep = (y > -8.45) & ~ear & ~((z > mid + 7) & (y < 1.3))
        points = (p[keep] - self.origin) / self.scale
        radii = np.linalg.norm(points, axis=1)
        chart = cKDTree(normalize(points))
        # Smooth the sampled low-poly cage over longitude and elevation.
        theta, phi = np.meshgrid(np.arange(180) * TAU / 180., np.linspace(-PI / 2, PI / 2, 91))
        rays = self.rays(theta, phi).reshape(-1, 3)
        dist, i = chart.query(rays, k=12)
        weights = np.exp(-np.square(dist / .092)) + 1e-7
        r = np.sum(radii[i] * weights, axis=1) / weights.sum(axis=1)
        self.radii = gaussian_filter(r.reshape(91, 180).clip(.84, 1.077),
                                     (.79, .84), mode=("nearest", "wrap"))
        # Hairline heights by longitude. Angles are measured from straight
        # ahead. The over-ear notch, temple point and nape differ on every rig.
        lon = [0, 12, 24, 36, 45, 55, 62, 69, 75, 84, 96, 105, 113, 126, 148, 180]
        heights = {
            "ragna": [6.6, 6.98, 6.73, 5.76, 4.03, 2.64, 1.64, -.51, -.12, 1.14, 1.1, .34, -2.2, -5.6, -6.9, -7.92],
            "irene": [6.23, 6.62, 6.16, 5.45, 3.83, 2.32, .77, -1.01, -.6, .79, 1., .0, -2.6, -5.3, -6.9, -7.6],
            "niketas": [4.72, 4.88, 4.79, 4.58, 3.65, 2.65, .22, -2.51, -.87, .73, .73, -.3, -3.46, -6.17, -7.23, -7.66],
            "yusuf": [7.29, 7.71, 7.63, 6.04, 4.72, 3.13, .61, -2.8, -1.9, .63, .82, -.3, -2.81, -5.27, -6.84, -7.5],
            "thekla": [5.43, 5.69, 5.42, 4.23, 3.13, 2.39, .8, -.65, -.21, .81, .9, .12, -2.73, -5.7, -6.86, -7.6],
        }[name]
        self.edge = PchipInterpolator(np.radians(lon), heights)

    @staticmethod
    def rays(theta, phi):
        return field(np.cos(phi) * np.sin(theta), np.sin(phi), np.cos(phi) * np.cos(theta))

    def line(self, theta):
        angle = abs((theta + PI) % TAU - PI)
        y = self.edge(angle) + .112 * np.sin(theta * 11. + .7) + .07 * np.sin(theta * 19)
        return np.arcsin((y - self.origin[1]) / self.scale[1])

    def skull(self, theta, phi, padding=0):
        """Surface point, normal in a local head coordinate frame."""
        lon = theta * (180. / TAU)
        lat = np.clip(phi * (90. / PI) + 45., 0., 89.999)
        l0 = np.floor(lon).astype(int) % 180
        h0 = np.floor(lat).astype(int)
        l1 = (l0 + 1) % 180
        f, g = lon % 1., lat % 1.
        a = self.radii[h0, l0] * (1 - f) + self.radii[h0, l1] * f
        b = self.radii[h0 + 1, l0] * (1 - f) + self.radii[h0 + 1, l1] * f
        radius = a * (1 - g) + b * g
        ray = self.rays(theta, phi)
        normal = normalize(ray / self.scale)
        point = (self.origin + ray * self.scale * radius[..., None]
                 + normal * np.asarray(padding)[..., None])
        return point, normal

    def elevation(self, theta, v):
        low = self.line(theta)
        return low + v * (PI / 2 - low)

    def lift(self, theta, v):
        amp = .68 + .32 * fade((v - .012) / .22)
        if self.name == "niketas":
            amp *= 1 + .24 * np.cos(theta) * np.cos(v * 1.8)
        elif self.name == "yusuf":
            amp *= 1 - .42 * fade(np.cos(theta)) * (1 - fade(v / .83))
        pitch = .073 * np.sin(13 * theta + np.sin(11 * v)) + .052 * np.cos(7 * theta + 15 * v)
        return ((self.thickness * amp + pitch * (1. - v)) * fade(v / .129)
                - .259 * (1 - fade(v / .062)))

    def strand(self, theta, v, extra=0.):
        return self.skull(theta, self.elevation(theta, v), self.lift(theta, v) + extra)

    def foundation(self):
        theta, v = np.meshgrid(np.linspace(-PI, PI, 97),
                               np.r_[0., .014, .039, .079, np.linspace(.126, .99995, 18)])
        p, n = self.strand(theta, v)
        tint = COLORS[self.name]
        light = .71 + .1 * fade(v / .43)
        light += .062 * np.sin(theta * 17 + v * 7) + .041 * np.cos(34 * theta - v * 16)
        uv = field(theta * (5. / TAU), v * 2.2)
        group = self.ws.hair
        if self.name in ("yusuf", "niketas"):
            group = self.ws.batch("Undercoat", rough=.86, finish="curls", gain=.18)
            light += .14
        group.sheet(p, tint * light[..., None], uv, outward=n)


def lashes(ws):
    """Short tapered lashes, rooted on the original articulated lash strip."""
    rng = ws.rng
    hair = ws.batch("Lashes", rough=.77, gain=.16)
    src = ws.out.src
    color = COLORS[ws.name] * (.51 if ws.name in ("ragna", "thekla") else .83)
    for key, upper in [("Lash line", True), ("Lower waterline", False)]:
        attr, _ = src.surface(key)
        pts = ws.sculpt.surface(attr["POSITION"] * 100., key) - Y * ws.sculpt.person.eye_y
        for s in [-1., 1.]:
            lid = pts[pts[:, 0] * s > 0]
            steps = 31 if upper else 17
            # Smooth the paired edges of the inherited lash margin.
            xpos = np.linspace(2.14, 4.73, steps) + rng.uniform(-.024, .024, steps)
            weight = np.exp(-((xpos[:, None] - lid[:, 0] * s) / .14) ** 2)
            roots = (weight @ lid) / weight.sum(axis=1, keepdims=True)
            roots[:, 0] = s * xpos
            if upper:
                line = roots + Z * .122
                line[:, 1] += .026
                w = .018 + .035 * np.sin(np.linspace(0., PI, len(line)))
                hair.tube(line, w, color * .75, 4, facing=Z, flat=.83)
            for root, x in zip(roots, xpos):
                g = sat((x - 2.1) / 2.65)
                length = rng.uniform(.22, .4) * (.58 + .62 * g) * (1. if upper else .64)
                rise = rng.uniform(.36, .83) if upper else -.88
                tip = np.array([s * (.11 + .76 * g), rise, .81 - .17 * g])
                start = root + np.array([0., .006, .126 if upper else .047])
                b = start + length * (.42 * tip - Y * (.16 if upper else -.07))
                c = start + length * tip
                width = .024 * (1 if upper else .55)
                clump = np.array([[start - width * X, start + width * X],
                                  [b - width * .76 * X, b + width * .76 * X],
                                  [c - width * .1 * X, c + width * .1 * X]])
                hair.sheet(clump, color * rng.uniform(.79, 1.15))
    # A few outward hairs lift the upper edge of each eyebrow, leaving the
    # distinct shapes and scar gaps in the frontal texture visible.
    p = ws.local
    f = ws.sculpt.person
    front = p[(p[:, 2] > f.eye_z - 2) & (p[:, 1] > .16) & (p[:, 1] < 3.45)]
    tree = cKDTree(front[:, :2])
    high = dict(ragna=1.65, irene=1.72, niketas=1.53, yusuf=1.56, thekla=1.94)[ws.name]
    for side in [-1, 1]:
        for a in np.linspace(1.45, 5.28, 32):
            a += rng.uniform(-.04, .04)
            h = high + .27 * np.sin((a - 2.51) * 1.19) - .27 * max(0., a - 4.15)
            h += rng.uniform(-.17, .15)
            q = np.array([side * a, h])
            d, ind = tree.query(q, k=9)
            points = front[ind]
            fit = np.column_stack((points[:, :2] - q, np.ones(len(points))))
            depth = np.linalg.lstsq(fit, points[:, 2], rcond=None)[0]
            dxy = np.array([side * rng.uniform(.19, .43), .36 - .127 * (a - 1.5)])
            vec = np.r_[dxy, dxy @ depth[:2]]
            start = np.r_[q, depth[2]] - Z * .06
            b = start + .57 * vec + Z * .144 + Y * .061
            c = start + vec + Z * .077
            stroke = np.array([[start - .025 * Y, start + .025 * Y],
                               [b - .019 * Y, b + .019 * Y],
                               [c - .003 * Y, c + .003 * Y]])
            hair.sheet(stroke, COLORS[ws.name] * rng.uniform(.75, 1.31))


def baby_hairs(ws, scalp):
    """Draw short, imperfect new growth along the edge of the comb."""
    rng = ws.rng
    for k in range(94):
        theta = TAU * (k + rng.uniform(-.21, .21)) / 94.
        s = np.sign(np.sin(theta))
        t = np.linspace(0., 1., 6)
        u = theta + s * rng.uniform(.004, .13) * t
        v = rng.uniform(-.036, -.006) + t * rng.uniform(.19, .31)
        # Start under the skin, emerge at the root, join the main volume.
        p, n = scalp.skull(u, scalp.elevation(u, v),
                           .024 + .088 * np.sin(PI * t) + np.maximum(.0, scalp.lift(u, v)))
        lift = np.sin(PI * t) * rng.uniform(.035, .125)
        p += n * lift[:, None]
        color = COLORS[ws.name] * rng.uniform(.93, 1.5)
        ws.cards.lock(p, rng.uniform(.17, .37), color, n, 3 if k % 3 else 2,
                      reverse=(k % 2 == 0))


def sweep(scalp, side, idx, t, phase, height):
    """Great-circle comb from a point on the hairline to the braid or bun."""
    a = 1.247 * idx + .019
    first = scalp.rays(a * side, scalp.line(a) - .024)
    mid = scalp.rays(side * PI / 2, 1.549 - 1.341 * idx ** .9)
    last = scalp.rays(side * (PI - (.05 + .238 * idx)), -.435 + .176 * idx)
    # Travel through a higher point on the parietal ridge. A differently
    # phased cross-wave in each group makes individual locks break away.
    l, r = np.maximum(.0, 1 - t * 2.), np.maximum(.0, 2. * t - 1.)
    ray = first * l[:, None] + last * r[:, None] + mid * (1 - l - r)[:, None]
    ray += (.034 * np.sin(2.7 * TAU * t + phase) * np.sin(PI * t))[:, None] * Y
    ray += .028 * np.sin(1.9 * TAU * t + phase)[:, None] * X
    ray = normalize(ray)
    angle = np.arctan2(ray[:, 0], ray[:, 2])
    phi = np.arcsin(ray[:, 1])
    line = scalp.line(angle)
    v = np.clip((phi - line) / (PI / 2 - line), -.1, .9999)
    padding = np.maximum(.0, scalp.lift(angle, v))
    padding += (height + .057 * np.sin(TAU * t * 2. + phase)) * fade((t + .007) / .083)
    return scalp.skull(angle, phi, padding)


def swept_hair(ws, scalp):
    """Combed sections fan from the part to the occiput and nape."""
    rng, cards = ws.rng, ws.cards
    shade = COLORS[ws.name]
    for side in [-1., 1.]:
        for k in range(39):
            i = (k + rng.uniform(-.29, .29)) / 39.
            t = np.linspace(0., 1., 22)
            phase = rng.uniform(-PI, PI)
            p, n = sweep(scalp, side, max(.001, i), t, phase, rng.uniform(.079, .36))
            w = (.4 + .63 * np.sin(PI * t) ** .51) * rng.uniform(.73, 1.14)
            color = shade * rng.uniform(.84, 1.37)
            cards.lock(p, w, color, n, k % 2, arch=.25, cols=4, reverse=(k % 3 == 0))
            # Thinner locks run a separate course. Silver threads stay
            # grouped at the temples and part on Irene.
            t = np.linspace(0., rng.uniform(.31, .92), 14)
            p, n = sweep(scalp, side, max(.001, i), t, phase + .61, rng.uniform(.35, .63))
            silver = ((ws.name == "irene" and k in [3, 15, 16, 19, 22, 23, 24, 27, 35]) or
                      (ws.name == "thekla" and k % 4 != 2))
            color = SILVER * rng.uniform(.75, 1.1) if silver else shade * rng.uniform(.87, 1.43)
            cards.lock(p, rng.uniform(.22, .53), color, n, 3 if silver else 2, arch=.17)
        # Hairline wisps break up the temple silhouette near the ear.
        for k in range(14):
            t = np.linspace(0., 1., 9)
            theta = side * (rng.uniform(.83, 1.24) + t * rng.uniform(.06, .23))
            v = rng.uniform(.09, .24) * (1. - t) + .084
            p, n = scalp.strand(theta, v, .13 + .099 * np.sin(t * PI))
            p[:, 1] -= t ** 1.52 * rng.uniform(1.07, 2.55)
            cards.lock(p, .33, shade * rng.uniform(.88, 1.19), n, 2)


def curls(ws, scalp):
    """Build layered coils conforming to the underlying skull."""
    rng, cards = ws.rng, ws.cards
    young = ws.name == "niketas"
    base = COLORS[ws.name]
    # Sample in physical area on the cap. The nape and back occupy more
    # surface area than the strip above the forehead.
    total = 629 if young else 391
    theta, v = [], []
    while len(v) < total:
        u = rng.uniform(-PI, PI)
        bottom = scalp.line(u)
        if rng.uniform(0, 1.77) > (1. - np.sin(bottom)):
            continue
        phi = np.arcsin(rng.uniform(np.sin(bottom), 1.))
        if not young:
            from headwear import capline
            if phi > capline(u) - .028:
                continue
        theta.append(u)
        v.append((phi - bottom) / (PI / 2 - bottom))
    pos, normal = scalp.strand(np.array(theta), np.array(v))
    for k, (lon, elevation, p, n) in enumerate(zip(theta, v, pos, normal)):
        u = np.array([np.cos(lon), 0., -np.sin(lon)])
        vup = normalize(np.cross(n, u))
        u = normalize(np.cross(vup, n))
        tilt = rng.uniform(-PI, PI) - .53 * np.sin(lon)
        axis = u * np.cos(tilt) + vup * np.sin(tilt)
        up = np.cross(n, axis)
        sparse = (k % 5 == 0)
        t = np.linspace(0., 1., 9 if young else 7)
        r = rng.uniform(.86, 1.34) if young else rng.uniform(.58, .91)
        r *= .59 + .41 * fade(elevation / .096)
        start = rng.uniform(-PI, PI)
        phase = t * rng.uniform(3.51, 6.35) + start
        a = np.sin(phase) * (1.13 - .31 * t) - .63 * t + .33
        b = .84 * np.cos(phase) + 1.21 * t - .67
        h = rng.uniform(.54, 1.10) * np.sin(PI * t) - .19 + .12 * np.cos(phase + start)
        h += (.18 if sparse else 0.) - (a ** 2 + b ** 2) * .054
        center = p + r * field(a, b, h) @ np.stack([axis, up, n])
        w = r * (.19 + .53 * np.sin(PI * t) ** .57)
        color = base * rng.uniform(.84, 1.62)
        temple = abs(np.sin(lon)) ** 4 * (1 - elevation)
        variant = 3 if sparse else int(rng.uniform() < .68)
        if not young:
            if sparse and rng.uniform() < .47 + .44 * temple:
                color = SILVER * rng.uniform(.64, 1.05)
                variant = 3
            else:
                color += (SILVER - color) * rng.uniform(.015, .46) * temple
        # Turn some coils outward so their arcs catch side light in profile.
        tilt = rng.uniform(-.51, .51)
        cards.lock(center, w, color, normalize(n + axis * tilt), variant,
                   arch=rng.uniform(.24, .51), reverse=(k % 2 == 0))
    # Compact sideburns just in front of the tragus.
    for side in [-1., 1.]:
        for i in range(19):
            t = np.linspace(0, 1, 7)
            theta = side * (rng.uniform(1.06, 1.27) + rng.uniform(-.08, .09) * t)
            phi = .236 - t * rng.uniform(.42, .67)
            p, n = scalp.skull(theta, phi, .34 + .142 * np.sin(t * PI))
            w = (.43 + .21 * np.sin(t * PI)) * (1 - .58 * t)
            p[:, 2] += .21 * np.sin(t * 6.58 + i)
            color = base * rng.uniform(.72, 1.25)
            if not young and i % 3 == 0:
                color = SILVER * rng.uniform(.54, .89)
            cards.lock(p, w, color, n, i % 3)


def leading_curl(ws):
    """One broken forelock just to the left of the centre line."""
    rng = ws.rng
    knots = np.array([[-1.1, 6.4, 15.63], [.12, 6.26, 16.33], [.86, 5.18, 16.72],
                      [.44, 4.29, 16.78], [.81, 3.56, 16.95], [1.27, 3.15, 16.87],
                      [.92, 2.83, 16.92], [.27, 2.9, 16.87], [.14, 3.33, 16.84],
                      [.42, 3.65, 16.82]])
    for strand in range(8):
        p = path(knots, 22)
        t = np.linspace(0, 1, len(p))
        p += rng.normal(size=3) * np.array([.06, .053, .043]) + .06 * np.sin(t[:, None] * 7 + strand)
        p[:, 2] -= (.18 + .24 * (1 - t)) * (strand / 8)
        width = (.21 if not strand else .064) * (1 - t) ** .73 + .008
        ws.hair.tube(p, width, COLORS[ws.name] * rng.uniform(.67, 1.31), 4)
    for side in [-1., 1.]:
        p = path([[side * 5.4, 4.81, 13.59], [side * 5.3, 3.37, 14.31],
                  [side * 5.59, 2.79, 14.05], [side * 5.78, 2.31, 13.72],
                  [side * 5.46, 2.03, 13.97], [side * 5.27, 2.3, 14.21]], 16)
        ws.hair.tube(p, np.linspace(.283, .012, 16), COLORS[ws.name], 5)


def dress(out, body, sculpt):
    ws = Workshop(out, sculpt, body)
    scalp = Scalp(ws)
    scalp.foundation()
    baby_hairs(ws, scalp)
    lashes(ws)
    if out.name in ("ragna", "irene"):
        swept_hair(ws, scalp)
    elif out.name != "thekla":
        curls(ws, scalp)
    if out.name == "thekla":
        from lamplighter import locks
        locks(ws)
    elif out.name == "niketas":
        leading_curl(ws)
    else:
        from headwear import varangian, melodos, alchemist, whiskers
        {"ragna": varangian, "irene": melodos, "yusuf": alchemist}[out.name](ws, scalp)
        if out.name == "yusuf":
            whiskers(ws)
    ws.finish()
