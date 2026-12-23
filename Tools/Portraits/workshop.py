"""Small mesh workshop for hair, jewelry and cloth, in eye-local centimetres.

Every element is a triangle mesh, batched by physical finish. Joints and
bind transforms come from the body. Colour arguments are in artist sRGB,
converted to linear before writing glTF vertex data.
"""
from __future__ import annotations

from functools import lru_cache

import numpy as np
from scipy.interpolate import CubicSpline, PchipInterpolator
from scipy.spatial import cKDTree

from anatomy import fade
from portrait_gltf import normalize

PI = np.pi
TAU = 2 * PI
X = np.array([1., 0., 0.])
Y = np.array([0., 1., 0.])
Z = np.array([0., 0., 1.])


def lin(srgb):
    a = np.clip(np.asarray(srgb) / 255., 0., 1.)
    return np.where(a < .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)


def path(points, count):
    """Interpolate knots by arc length to keep small bends smooth."""
    p = np.array(points, dtype=float)
    s = np.r_[0., np.linalg.norm(np.diff(p, axis=0), axis=1).cumsum()]
    return CubicSpline(s / s[-1], p, bc_type="natural")(np.linspace(0, 1, count))


def basis(axis):
    z = normalize(np.array(axis))
    x = normalize(np.cross(Y if abs(z[1]) < .9 else Z, z))
    return x, np.cross(z, x), z


def normal_map(h, strength):
    # Values are periodic on both axes of the UV tile.
    x = (np.roll(h, 1, 1) - np.roll(h, -1, 1)) * strength
    y = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    return 128 + 127 * normalize(np.stack([x, y, np.ones_like(h)], axis=-1))


@lru_cache(maxsize=1)
def fiber_atlas():
    """Four density profiles of tapered fibres, from dense core to flyaways.

    Coverage is stored separately from strand colour for the masked material.
    The background below transparent texels is mid-value so hardware mips
    keep their proper colour even at high viewing angles.
    """
    rng = np.random.default_rng(7929)
    width, height = 256, 640
    tex = np.zeros((height, width * 4, 4), dtype="f")
    t = np.linspace(0., 1., height)[:, None]
    x = np.linspace(-1., 1., width)[None, :]
    for variant, count in enumerate([121, 75, 37, 17]):
        tile = tex[:, variant * width:(variant + 1) * width]
        tile[:, :, :3] = 169
        # Bundles contain coherent subgroups with different lengths and taper.
        for j in range(count):
            if j % 6 == 0:
                root = rng.uniform(-.81, .81)
                fall = root * rng.uniform(.34, 1.) + rng.uniform(-.16, .16)
                phase = rng.uniform(0., TAU)
                wobble = rng.uniform(.024, .105)
            start = rng.uniform(.002, .076)
            end = rng.uniform(.73, .997)
            life = fade((t - start) / .084) * fade((end - t) / .15)
            u = (root + rng.normal(0, .074)) * (1 - t) + (fall + rng.normal(0, .099)) * t
            u += wobble * np.sin(phase + TAU * t * rng.uniform(.76, 1.26))
            u += .011 * np.sin(t * TAU * rng.uniform(1.9, 5.) + rng.uniform(0, TAU))
            radius = rng.uniform(.0065, .029) * (1. - .072 * variant)
            dist = (x - u) / radius
            alpha = fade((1.07 - abs(dist)) / .57) * life
            tone = rng.uniform(92., 250.) + 21 * np.sin(phase + TAU * t)
            tone = tone * (.86 + .14 * (1. - np.clip(np.abs(dist), 0, 1)))
            tile[:, :, 0] += alpha * (tone - tile[:, :, 0])
            tile[:, :, 3] += alpha * (255. - tile[:, :, 3])
        tile[:, :, 1] = tile[:, :, 2] = tile[:, :, 0]
        tile[:, :, 3] *= fade((.993 - abs(x)) / .14)
    return tex


def material(out, name, metal=0., rough=.6, finish="plain", gain=1.):
    p = {"metallicFactor": metal, "roughnessFactor": rough,
         "baseColorFactor": [gain, gain, gain, 1.]}
    m = {"pbrMetallicRoughness": p, "doubleSided": True}
    if finish == "plain":
        return m
    if finish == "fibres":
        p["baseColorTexture"] = out.texture("hair_fibres", fiber_atlas(), 93)
        m.update(alphaMode="MASK", alphaCutoff=.38)
        return m
    rng = np.random.default_rng(1101 + sum(map(ord, finish)))
    h = 384 if finish == "hair" else 256
    y, x = np.mgrid[:h, :h] * TAU / h
    noise = rng.normal(size=(h, h))
    if finish == "hair":
        # Fine fibres along the direction of the comb and a subtler secondary
        # wave. A few split strands bridge the broader locks.
        u = x + .013 * np.sin(y + np.sin(x)) + .0028 * np.sin(6 * y - 9 * x)
        relief = np.zeros_like(x)
        for freq in rng.integers(5, 91, 44):
            relief += np.sin(freq * u + rng.uniform(-PI, PI)) / 7.5
        relief += .24 * np.sin(13 * x + .8 * np.sin(y + 3.0))
        value = 197 + 76 * relief + noise * 4.5
        strength = .31
    elif finish == "curls":
        u = x + .22 * np.sin(y * 4 + np.sin(x * 3)) + .155 * np.cos(10 * y + 3 * x)
        v = y + .121 * np.sin(8 * x + 3 * y) + .084 * np.cos(6 * x - y)
        relief = .59 * np.sin(u * 11 + np.cos(v * 7)) + .35 * np.sin(v * 17 + 6 * u)
        relief += .32 * np.cos(u * 24 - v * 15) + .31 * np.sin(43 * u + .34 * relief)
        relief += .21 * np.sin(86 * u) + noise * .12
        value = 168 + 72 * relief
        strength = .48
    elif finish == "flax":
        # Rough linen with irregular carbon stains and raised crossing threads.
        a = np.sin(x * 51 + .52 * np.cos(7 * y + 8 * x))
        b = np.cos(y * 37 + .34 * np.sin(9 * y - 12 * x))
        relief = a * .62 + b * .64 + .45 * a * b + noise * .37
        soot = .31 * np.sin(2 * x + 3 * y) + .27 * np.cos(5 * x - 2 * y)
        soot += .23 * np.sin(10 * x - 7 * y) + .19 * np.cos(16 * x + 15 * y)
        value = 202 + 18 * relief + 26 * noise - 26 * fade((soot + .32 + .13 * noise) / .78)
        strength = .27
    elif finish == "silk":
        # Interlaced warp and weft with the darker threads passing underneath.
        warp = np.sin(47 * x + .14 * np.sin(y * 6.))
        weft = np.sin(55 * y + .16 * np.sin(x * 4.))
        relief = .43 * (warp + weft) + .45 * np.sin(23 * x + 27 * y)
        relief += .25 * np.sin(9 * (x - y) + 2. * np.cos(4 * x))
        value = 239 + 10 * relief + noise * 5.
        strength = .15
    else:
        relief = np.zeros_like(x)
        for scale, gain_octave in [(1, .29), (4, .19), (13, .13), (36, .08)]:
            for _ in range(6):
                relief += gain_octave * np.cos(x * rng.integers(-scale, scale + 1) +
                                               y * rng.integers(-scale, scale + 1) + rng.uniform(0, TAU))
        relief += .23 * noise
        value = 229 + 26 * relief + 9 * noise
        strength = .074 if finish == "brass" else .23
    base = np.repeat(value[:, :, None], 3, axis=2)
    p["baseColorTexture"] = out.texture(finish + "_grain", base, 94)
    m["normalTexture"] = out.texture(finish + "_relief", normal_map(relief, strength), 89)
    return m


class Batch:
    """One material group with indexed geometry, UVs, normals and skinning."""

    def __init__(self, workshop, name, **params):
        self.ws = workshop
        self.name = name
        self.mat = material(workshop.out, name, **params)
        self.gain = params.get("gain", 1.)
        self.parts = []
        self.count = 0
        self.plait = None

    def add(self, points, normals, uv, rgb, triangles):
        shape = points.shape
        color = np.broadcast_to(np.array(rgb), shape)
        self.parts.append((points.reshape(-1, 3), normalize(normals.reshape(-1, 3)),
                           np.asarray(uv).reshape(-1, 2), color.reshape(-1, 3),
                           np.asarray(triangles).reshape(-1, 3) + self.count))
        self.count += self.parts[-1][0].shape[0]

    def sheet(self, points, color, uv=None, normals=None, outward=None):
        """Points laid out [along, across, xyz]. Winding follows across x along."""
        p = np.asarray(points)
        rows, cols, _ = p.shape
        idx = np.arange(rows * cols).reshape(rows, cols)[:-1, :-1].ravel()
        triangles = idx[:, None, None] + np.array([[0, 1, cols], [1, cols + 1, cols]])
        ng = np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0))
        if outward is not None and np.sum(ng * outward) < 0:
            triangles = triangles[:, :, [0, 2, 1]]
            ng = -ng
        if normals is None:
            normals = ng
        if uv is None:
            a, b = np.meshgrid(np.linspace(0, 1, cols), np.linspace(0, 1, rows))
            uv = np.stack([a, b], axis=-1)
        self.add(p, normals, uv, color, triangles)

    def tube(self, points, radius, rgb, sides=6, *, facing=None, flat=1., tile=1.):
        """Sweep a round or flattened section using an untwisted local frame."""
        p = np.array(points, dtype=float)
        n = len(p)
        w = np.broadcast_to(radius, (n,))
        tan = normalize(np.gradient(p, axis=0))
        if facing is None:
            first = basis(tan[0])[0]
            # Transport a radial direction along the curve. A fixed Frenet
            # frame flips at a point of inflection and twists the hair UVs.
            rad = [first]
            for d in tan[1:]:
                a = rad[-1] - (rad[-1] @ d) * d
                length = np.linalg.norm(a)
                rad.append(a / length if length > .0001 else basis(d)[0])
            u = np.array(rad)
        else:
            normal = np.broadcast_to(np.asarray(facing), p.shape)
            u = normalize(normal - (tan * normal).sum(axis=1, keepdims=True) * tan)
        v = np.cross(tan, u)
        angle = np.linspace(0, TAU, sides + 1)[None, :, None]
        du = u[:, None, :] * np.cos(angle)
        dv = v[:, None, :] * np.sin(angle)
        shell = p[:, None, :] + w[:, None, None] * (du * flat + dv)
        ng = normalize(du / flat + dv)
        tex_u, tex_v = np.meshgrid(np.linspace(0, tile, sides + 1), np.linspace(0, 1, n))
        uv = np.stack([tex_u, tex_v], axis=-1)
        color = np.asarray(rgb)
        if color.ndim == 2:
            color = color[:, None, :]
        self.sheet(shell, color, uv=uv, normals=ng)

    def lock(self, points, radius, rgb, normal, variant=0, arch=.25, cols=3, reverse=False):
        """Curve a strip both along the flow and across the width of a lock.

        The normals point out from the flow line to avoid bright paper edges
        in the side view. A two-sided alpha cutout supplies the finest hairs.
        """
        p = np.array(points)
        tangent = normalize(np.gradient(p, axis=0))
        facing = np.broadcast_to(np.asarray(normal), p.shape)
        u = normalize(np.cross(tangent, facing))
        outward = normalize(np.cross(u, tangent))
        width = np.broadcast_to(radius, (len(p),))[:, None, None]
        across = np.linspace(-1., 1., cols)[None, :, None]
        rise = arch * (.45 - across ** 2) * outward[:, None, :]
        surface = p[:, None, :] + width * (u[:, None, :] * across + rise)
        ng = normalize(outward[:, None, :] + (2 * arch * across) * u[:, None, :])
        tex_u, tex_v = np.meshgrid((variant + np.linspace(.009, .991, cols)) / 4.,
                                   np.linspace(.004, .996, len(p)))
        if reverse:
            tex_u = tex_u[:, ::-1]
        uv = np.stack([tex_u, tex_v], axis=-1)
        color = np.asarray(rgb)
        if color.ndim == 2:
            color = color[:, None, :]
        self.sheet(surface, color, uv=uv, normals=ng)

    def hoop(self, center, axis, radius, gauge, color, sides=24, wires=6):
        u, v, n = basis(axis)
        a = np.linspace(0, TAU, sides + 1)[:, None]
        strand = center + radius * (u * np.cos(a) + v * np.sin(a))
        self.tube(strand, gauge, color, wires, facing=n)

    def lathe(self, center, axis, profile, rgb, sides=24):
        """Turn a radial/depth section around a local Z axis.

        Profile goes from the large outside radius to the small inside
        radius on the viewer's side and from back to front on an outer rim.
        """
        c = np.array(center)
        u, v, n = basis(axis)
        a = np.linspace(0, TAU, sides + 1)[:, None]
        orbit = u * np.cos(a) + v * np.sin(a)
        p = np.stack([c + h * n + r * orbit for r, h in profile])
        color = np.array(rgb)
        if color.ndim == 2:
            color = color[:, None, :]
        self.sheet(p, color)

    def oval(self, center, radius, rgb, sides=12, rows=7, *, axis=Z):
        u, v, n = basis(axis)
        a, b = np.meshgrid(np.linspace(-PI, PI, sides + 1), np.linspace(-1.566, 1.566, rows + 1))
        local = np.stack([np.sin(a) * np.cos(b), np.sin(b), np.cos(a) * np.cos(b)], axis=-1)
        rot = np.stack([u, v, n])
        shell = np.array(center) + (local * radius) @ rot
        normal = normalize((local / radius) @ rot)
        self.sheet(shell, rgb, normals=normal)

    def submit(self):
        if not self.parts:
            return
        p, n, uv, color, faces = [np.concatenate(group) for group in zip(*self.parts)]
        assert np.isfinite(p).all() and np.max(np.abs(p)) < 80
        # Drop collapsed segments at the tip of a lock. A zero-area triangle
        # has no valid tangent frame in the Unreal converter.
        a, b, c = p[faces].transpose(1, 0, 2)
        faces = faces[np.linalg.norm(np.cross(b - a, c - a), axis=1) > 1e-7]
        weak = np.linalg.norm(n, axis=1) < .2
        assert not weak.any(), (self.name, "invalid normals", weak.sum())
        joints, weights = self.ws.bind(p, self.plait)
        data = {
            "POSITION": (p + Y * self.ws.sculpt.person.eye_y) * .01,
            "NORMAL": n, "COLOR_0": lin(color) / self.gain,
            "TEXCOORD_0": uv, "JOINTS_0": joints, "WEIGHTS_0": weights,
        }
        self.ws.out.append(self.name, data, faces, self.mat)
        if self.plait and self.name == "Hair":
            self.ws.out.g["meshes"][-1]["extras"] = {
                "plait": {"offset": self.plait[0], "rings": self.plait[1], "stride": 8}}


class Workshop:
    def __init__(self, out, sculpt, body):
        self.out, self.sculpt, self.name = out, sculpt, out.name
        self.local = body - Y * sculpt.person.eye_y
        self.rng = np.random.default_rng(1384 + sum(map(ord, out.name)))
        self.batches = []
        self.hair = self.batch("Hair", rough=.70, finish="hair", gain=.62)
        self.cards = self.batch("Strands", rough=.79, finish="fibres", gain=.74)

    def batch(self, name, **params):
        group = Batch(self, name, **params)
        self.batches.append(group)
        return group

    def begin_plait(self, curve):
        # Find the corresponding section along the curved braid for each
        # vertex. A section has one weight profile across its entire width.
        guide = path(curve, 4096)
        self.guide = cKDTree(guide)
        self.progress = -guide[:, 1]
        for batch in (self.hair, self.cards):
            batch.plait = (batch.count, len(curve))

    def bind(self, p, plait):
        # No new animation curves. The braid follows the head near its root
        # and progressively follows the upper body where it lies on the back.
        n = len(p)
        joints = np.zeros((n, 4), "u1")
        weights = np.zeros((n, 4), "f")
        joints[:, 0] = self.out.src.joints.index("head")
        weights[:, 0] = 1
        if self.name == "thekla":
            # Retain the two original wisp bones for long temple locks only.
            blend = fade((abs(p[:, 0]) - 7.25) / 2.36) * fade((3.91 - p[:, 1]) / 6.63)
            joints[:, 1] = np.where(p[:, 0] > 0, self.out.src.joints.index("sway_wisp_hair_l"),
                                    self.out.src.joints.index("sway_wisp_hair_r"))
            weights[:, 0] = 1. - blend
            weights[:, 1] = blend
        if plait:
            assert self.name == "ragna"
            start, _ = plait
            _, ids = self.guide.query(p[start:])
            # Calibrated against all class clips, especially the side dodge
            # where head and upper spine differ by more than 90 degrees.
            # Keep the short braids on the skull and the tip on the mantle.
            knots = [-1.64, .24, 1.15, 2., 2.87, 4.4, 5.72, 6.31, 7.49, 8.8, 10.31, 11.91, 13.54, 16.15, 20.09]
            h = [1., .878, .786, .654, .506, .268, .106, .053, 0., 0., 0., 0., 0., 0., 0.]
            n = [0., 0., .072, .216, .362, .565, .638, .629, .546, .425, .332, .253, .182, .09, 0.]
            d = np.clip(self.progress[ids], knots[0], knots[-1])
            head = np.clip(PchipInterpolator(knots, h)(d), 0., 1.)
            neck = np.clip(PchipInterpolator(knots, n)(d), 0., 1. - head)
            joints[start:, 1] = self.out.src.joints.index("neck_01")
            joints[start:, 2] = self.out.src.joints.index("spine_03")
            weights[start:, 0] = head
            weights[start:, 1] = neck
            weights[start:, 2] = np.maximum(0., 1. - head - neck)
        return joints, weights

    def finish(self):
        for batch in self.batches:
            batch.submit()
