"""Offline skin shader for the articulated face.

Each triangle runs in its own UV space. The front camera supplies brows, lips,
pigment marks and freckle detail. Side cameras supply cheek compression and
temple detail. The neck and rear take their tone from a separate skin swatch.
The eye is a separate radial iris shader and the sclera stays on its own cage.
"""
from __future__ import annotations

import numpy as np
from PIL import Image
import cv2

from anatomy import FIT, bell, fade, sat
from portrait_gltf import ART, ORIGINAL


def texels(uv, points, indices, size):
    """Interpolate world attributes at pixel centres, maintaining UV seams."""
    buf = np.zeros((size, size, points.shape[1]), "f")
    tex = uv * size - .5
    grid = np.arange(size, dtype="f")
    for tri, verts in zip(tex[indices], points[indices]):
        lo = np.maximum(0, np.ceil(tri.min(axis=0)).astype(int))
        hi = np.minimum(size, np.floor(tri.max(axis=0)).astype(int) + 1)
        x0, y0 = lo
        x1, y1 = hi
        if x1 <= x0 or y1 <= y0:
            continue
        (ax, ay), (bx, by), (cx, cy) = tri
        x = grid[None, x0:x1] - ax
        y = grid[y0:y1, None] - ay
        det = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(det) < 1e-7:
            continue
        b = (x * (cy - ay) - y * (cx - ax)) / det
        c = (y * (bx - ax) - x * (by - ay)) / det
        h = (b >= -1e-5) & (c >= -1e-5) & (b + c <= 1.00001)
        buf[y0:y1, x0:x1][h] = verts[0] + (verts[1] - verts[0]) * b[h, None] + (verts[2] - verts[0]) * c[h, None]
    return buf


class Sensor:
    def __init__(self, hero, view):
        lamplighter = hero == "thekla"
        source = (ORIGINAL / "source/kandelaptes/albedo.png" if lamplighter
                  else ART / hero / "images" / (view + ".png"))
        self.tex = np.asarray(Image.open(source).convert("RGB"))
        assert self.tex.shape[:2] == ((1254, 1254) if lamplighter else (1448, 1086))

    def read(self, u, v):
        # Sample reference rays in batches below OpenCV's signed row limit.
        if not len(u):
            return np.empty((0, 3), "f")
        columns = 512
        end = (len(u) + columns - 1) // columns
        coords = np.zeros((end * columns, 2), dtype="f")
        coords[:len(u), 0] = u
        coords[:len(u), 1] = v
        return cv2.remap(self.tex, coords.reshape(end, columns, 2), None, cv2.INTER_LINEAR,
                         borderMode=cv2.BORDER_REPLICATE).reshape(-1, 3)[:len(u)].astype("f")


def mix(a, b, weight):
    return a + weight[:, None] * (b - a)


def shade(hero, cameras, world, rng):
    if hero == "thekla":
        from lamplighter import shade_lamplighter
        return shade_lamplighter(cameras[0], world, rng)
    person = FIT[hero]
    x, y, z, nx, ny, nz = world.T
    t = y - person.eye_y
    a = abs(x)
    depth = z - person.eye_z
    front, right, left = cameras
    cx, cy, half, tip, mouth, chin, top = person.front
    nose_y, lip_y, chin_y, crown_y = person.new
    scale = half / person.width[0]
    # Small independent corrections around the labial seam and the nostrils.
    mouth_scale = dict(ragna=1.04, irene=1.06, niketas=.97, yusuf=1.05)[hero]
    nose_scale = dict(ragna=1.11, irene=1.02, niketas=.91, yusuf=1.08)[hero]
    labial = bell(t + lip_y, 1.37) * bell(x, 3.55)
    nasal = bell(t + nose_y, .99) * bell(x, 2.11)
    u = (cx + scale * x * (1 + (mouth_scale - 1) * labial + (nose_scale - 1) * nasal)
         + bell(t + lip_y, 1.4) * bell(x - .1, 3.22) * dict(ragna=3, niketas=9, irene=2, yusuf=3)[hero])
    v = np.interp(-t, [-16., 0., nose_y, lip_y, chin_y, 21],
                  [cy - 16 * scale, cy, tip, mouth, chin, chin + (21 - chin_y) * scale]).astype("f")
    center = front.read(u, v)
    side = np.empty_like(center)
    for direction, im, marks in ((x < 0, right, person.right), (x >= 0, left, person.left)):
        ex, ey, tragus, low = marks
        rate = (low - ey) / chin_y
        hz = np.sign(ex - tragus)
        lateral = depth[direction]
        # The ear is 8-10 cm behind the front of the globe, depending on rig.
        behind = person.eye_z - dict(ragna=6.7, irene=5.12, niketas=5.32, yusuf=5.32)[hero]
        uu = ex + hz * lateral * np.where(lateral > 0, rate, abs(ex - tragus) / behind)
        vv = ey - rate * t[direction]
        side[direction] = im.read(uu, vv)

    # Exterior head tone. Attenuate directional shading while retaining the
    # fine skin variations of each actor. Lips and brows need stronger pigment.
    swatch = np.asarray(person.complexion, dtype="f")
    pore = rng.normal(0, 2.09, len(x)).astype("f")
    capillary = 3.7 * np.sin(17.5 * x + .29 * y) * np.sin(21.3 * z - y) + pore
    base = swatch + capillary[:, None] * np.array([1.06, .96, .91], dtype="f")
    base += (bell(t + 3, 3) * fade((a - 6.2) / 1.8))[:, None] * np.array([6., -4, -4], dtype="f")
    # The front camera is deliberately excluded from the ears and underside.
    # The sides do not contribute eye pigment to the skin or occlude the ears.
    front_weight = fade((depth + 5.67) / 4.03) * fade((7.03 - a) / 1.72)
    front_weight *= fade((chin - v + 15) / 70) * fade((v - top + 13) / 53)
    front_weight *= fade((6.89 - a - .37 * np.maximum(0, -t - 5.8)) / 1.08)
    # A selected hairstyle can be hidden independently at the barber.
    # Keep the skin underneath free of dark roots and profile-side flyaways.
    brow_edge = 5.38 - .48 * np.maximum(.0, t - 2.33)
    temples = fade((a - brow_edge) / 1.12) * fade((t + 1.53) / 2.44)
    front_weight *= 1 - temples
    front_weight *= 1 - fade((t - 3.31) / 1.83) * fade((abs(x) - 2.76) / 2.11)
    if hero == "niketas":
        front_weight *= 1 - bell(u - 600, 86) * fade((458 - v) / 42)
    if hero == "ragna":
        front_weight *= 1 - fade((-x - 4.95) / 1.04) * fade((t + 5.96) / 1.03)
    if hero == "yusuf":
        front_weight *= fade((v - 316) / 52)
    ear = fade((a - 6.85) / .94) * fade((-depth - 5.6) / 1.65) * bell(t + 2.45, 3.83)
    side_weight = fade((a - 3.05) / 2.66) * fade((depth + 10.75) / 2.74)
    side_weight *= fade((t + chin_y + .59) / 2.4) * fade((5.4 - t) / 2.8)
    side_weight *= fade((-depth + .23) / 1.57) * (1 - .63 * ear)
    side_weight *= 1 - fade((t - .1) / 2.1) * fade((-depth - 2.2) / 3.5)
    side_weight *= 1 - bell(a - person.width[0], 1.75) * bell(t, .93)
    # Remove any projected stray hair, goggles, and hoop from the ear itself.
    side_weight *= fade((a - 4.65) / 1.5 + .34)
    side_weight *= 1 - .85 * ear
    side_weight *= 1 - fade((-depth - 4.96) / 1.99) * fade((t + 4.39) / 2.01)
    side_weight *= 1 - fade((t - .96) / 2.0) * fade((a - 4.1) / 1.26)
    if hero == "ragna":
        side_weight *= 1 - fade((-depth - 3.79) / 1.83) * fade((t + 6.34) / 1.52)
    # The dark corners of a photographic eyeball must never stick to a lid.
    orbit = np.square((a - person.width[0]) / 1.52) + np.square((t + .027) / .51)
    ocular = fade((1.47 - orbit) / .61) * fade((depth + 3.7) / 2.15)
    labial_line = bell(t + lip_y, .71) * bell(x, 2.88)
    brow = bell(t - 1.42, .76) * bell(a - 3.40, 2.07)
    retain = sat(.76 + .22 * labial_line + .22 * brow + .09 * nasal)
    side_shade = mix(base, side, np.full_like(a, .65))
    if hero == "irene":
        # Use the single jaw mark from the frontal camera. Mask its grazing
        # projection on the right side so it cannot appear a second time.
        spot = bell(t + 7.96, .68) * fade((-x - 3.3) / .92)
        side_shade = mix(side_shade, base, spot)
    pigment = mix(base, side_shade, side_weight)
    pigment = mix(pigment, center, front_weight * retain)
    pigment = mix(pigment, base * np.array([.77, .64, .64], "f"), ocular)
    # Lip corners and the throat of the nostril are deeply recessed.
    cavity = sat(bell(t + lip_y, .234) * bell(x, 2.64) * fade((-depth + 1.31) / .75))
    cavity *= fade((depth + 2.87) / 1.75)
    pigment *= 1.0 - .38 * cavity[:, None]
    pigment *= np.array([.97, .948, .932], dtype="f")
    pigment *= 1 - .124 * (bell(t - .34, .51) * bell(a - person.width[0], 1.79)
                           * fade((depth + 3.7) / 2.15))[:, None]
    # Projected pores are integrated into each fighter's PBR response.
    micro = rng.normal(0, 2.65, (len(x), 2)).astype("f")
    sheen = 173 + capillary * 1.12 - 12 * nasal - 24 * labial_line - 9 * bell(t - 2.45, 1.45)
    return pigment, micro, sheen, front_weight


def material_skin(out, data, indices):
    hero = out.name
    angles = ("head-front",) if hero == "thekla" else ("head-front", "head-profile-right", "head-profile-left")
    cams = [Sensor(hero, k) for k in angles]
    size = 2048
    texture = np.empty((size, size, 3), dtype="f")
    texture[:] = FIT[hero].complexion
    normals = out.src.pixels(2).astype("f")
    orm = out.src.pixels(1)[:, :, :3].copy()
    assert normals.shape == texture.shape == orm.shape
    # Suppress the inherited beard relief. Preserve the finer pores over scalp.
    normals[:, :, :2] = 128 + (normals[:, :, :2] - 128) * .13
    rng = np.random.default_rng(1150 + sum(map(ord, hero)))
    coords = np.column_stack([data["POSITION"] * 100, data["NORMAL"]]).astype("f")
    # Rasterize a compact table of independent surface positions and normals.
    points = texels(data["TEXCOORD_0"], coords, indices, size)
    valid = (points[:, :, 1] > 80.)
    rows, cols = valid.nonzero()
    for i in range(0, len(rows), 65536):
        pixels = rows[i:i + 65536], cols[i:i + 65536]
        skin, detail, roughness, front = shade(hero, cams, points[pixels], rng)
        texture[pixels] = skin
        normals[pixels[0], pixels[1], :2] += detail
        orm[pixels[0], pixels[1], 0] = 248
        orm[pixels[0], pixels[1], 1] = roughness.clip(79, 232)
        orm[pixels[0], pixels[1], 2] = 0
    del points
    # Pad seams from valid UV neighbours for texture filtering and mip levels.
    border = (~valid).astype("uint8")
    dist, labels = cv2.distanceTransformWithLabels(border, cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
    target = (~valid) & (dist < 18)
    near = labels[target] - 1
    texture[target] = texture[rows[near], cols[near]]
    orm[target] = orm[rows[near], cols[near]]
    normals[target] = normals[rows[near], cols[near]]
    relief = texture.mean(axis=2)
    delta = relief - cv2.GaussianBlur(relief, (0, 0), 1.56)
    dy, dx = np.gradient(delta)
    normals[:, :, 0] -= .38 * dx
    normals[:, :, 1] += .38 * dy
    normals[:, :, 2] = np.sqrt(np.maximum(0, 127**2 - ((normals[:, :, :2] - 128)**2).sum(axis=2))) + 128
    maps = {
        "baseColorTexture": out.texture("skin", texture, 96),
        "normalTexture": out.texture("relief", normals, 88),
        "metallicRoughnessTexture": out.texture("orm", orm, 78),
    }
    maps["occlusionTexture"] = maps["metallicRoughnessTexture"]
    m = out.remap("Skin", maps)
    m["doubleSided"] = True
    m["pbrMetallicRoughness"]["baseColorFactor"] = [1, 1, 1, 1]
    return m


def material_eye(out):
    y, x = np.mgrid[-256:256, -256:256] / 255.5
    r = np.hypot(x, y)
    theta = np.arctan2(y, x)
    fib = (1 + .114 * np.sin(theta * 113 + 4 * r) + .092 * np.sin(theta * 53 + 9.2 * r)
           + .1 * np.sin(73 * theta + 13 * r) + .085 * np.cos(31 * theta + 2 * r))
    pigment = np.array(FIT[out.name].iris) * (fib * (1 + .17 * bell(r - .52, .15)))[:, :, None]
    pigment *= (1 - .86 * fade((r - .745) / .172))[:, :, None]
    pigment += np.array([23., 11., -1]) * bell(r - .48, .09)[:, :, None]
    pigment *= (1.03 * fade((r - .41) / .041) * (.62 + .38 * fade((y + .37) / .84)))[:, :, None]
    pigment += 4
    # A small corneal reflection survives minification in the HUD and in
    # distant gameplay shots, where screen-space reflections drop out.
    catch = bell(x + .29, .124) * bell(y + .226, .101)
    bounce = bell(x - .29, .076) * bell(y + .18, .083)
    pigment += (catch * 219. + bounce * 86.)[:, :, None] * np.array([.91, .965, 1.])
    pupil = out.texture("iris", pigment, 95)
    return {"pbrMetallicRoughness": {"baseColorTexture": pupil, "metallicFactor": 0, "roughnessFactor": .82}}
