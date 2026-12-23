"""Registration and secondary hair for the existing lamplighter, Thekla.

Her own 1254-square studio source supplies the skin. The eyes are closed in
that plate, so each lid side is sampled separately and the iris remains a
separate articulated surface. Hair follows the edge of the existing headcloth.
"""
import numpy as np

from anatomy import FIT, fade, bell, sat
from portrait_gltf import normalize
from workshop import X, Y, Z, PI, TAU, path


def shade_lamplighter(cam, world, rng):
    person = FIT["thekla"]
    x, y, z, nx, ny, nz = world.T
    t = y - person.eye_y
    a = abs(x)
    depth = z - person.eye_z
    cx, cy, half, nose, mouth, chin, top = person.front
    tip, lips, jaw, _ = person.new
    # Preserve her broad lower cheeks but roll the dark smile crease around
    # the corner of the mouth as it descends toward the jowls.
    width = np.interp(t, [-15., -jaw, -lips, -tip, 0, 3., 10.],
                      [40.5, 43., 46.8, 42.9, half / person.width[0], 46., 44.])
    u = cx + x * width
    v = np.interp(-t, [-13., -4.62, -2.03, 0, tip, lips, jaw, 17.],
                  [-68., 245., 385., cy, nose, mouth, chin, 1222.])
    v += 11. * bell(t + lips, 1.31) * bell(a - 2.42, 1.36)
    orbit = bell(a - person.width[0], 1.97) * bell(t, .96)
    v -= (22. * np.tanh(t / .14) - 3.4) * orbit
    sample = cam.read(u, v)
    # Mid-frequency age marks need to survive the menu camera's mip levels.
    # Keep the glabella, under-eye crease and lip perimeter in the pigment.
    uvtone = (cam.read(u + 5., v + 4.) + cam.read(u - 5., v - 4.)
              + cam.read(u - 4., v + 5.) + cam.read(u + 4., v - 5.)) * .25
    sample += .52 * (sample - uvtone)
    sample *= np.array([.93, .906, .894])
    pore = rng.normal(0., 2.21, len(x))
    swatch = np.asarray(person.complexion)[None] + pore[:, None] * np.array([1.15, 1., .91])
    fade_ear = fade((a - 6.85) / 1.12)
    swatch += (fade_ear * bell(t + 2.37, 4.21))[:, None] * np.array([6.2, -5.6, -6.3])
    weight = fade((depth + 5.52) / 3.49) * fade((7.13 - a) / 1.41)
    weight *= fade((v - top) / 66) * fade((chin - v + 27) / 88)
    weight *= 1. - fade((t - .69) / 2.7) * fade((a - 4.14) / 1.59)
    weight *= 1. - .63 * bell(t + tip + .15, .43) * bell(a - 1.18, .77)
    weight *= 1. - .92 * bell(a - 3.33, 1.59) * bell(t, .316)
    # Preserve the dark mark from the original painting on her right cheek.
    weight += .32 * bell(x + 5.94, .72) * bell(t + 2.41, 1.12) * fade((depth + 5.) / 3.21)
    color = swatch + (sample - swatch) * sat(weight)[:, None]
    # Fanned crow's feet and paired forehead folds in the camera-facing area.
    crease = np.zeros(len(x))
    for i, slope in enumerate([-.45, -.16, .18, .4]):
        c = .026 + (a - 4.89) * slope + .044 * np.sin(a * 4.18 + i)
        crease += .119 * bell(t - c, .054) * bell(a - 5.34, .78)
    for i in range(3):
        c = 3.14 + .61 * i + .053 * np.sin(x * 2.26 + i) + .023 * x ** 2
        crease += .139 * bell(t - c, .064) * bell(a, 3.1)
        crease -= .053 * bell(t - c - .12, .075) * bell(a, 3.1)
    # Closely spaced secondary line alongside the nasolabial fold.
    c = 2.12 + .389 * (-t - 4.39)
    crease += .127 * bell(a - c, .121) * bell(t + 6.61, 2.06)
    crease -= .058 * bell(a - c - .3, .19) * bell(t + 6.52, 2.12)
    crease += .122 * orbit + .13 * bell(a - 3.3, 1.62) * bell(t + 1.31, .17)
    color *= 1. - (crease * fade((depth + 5.9) / 3.75))[:, None]
    neck = fade((z - 6.4) / 4.2) * bell(t + 13.14, 1.67)
    color *= 1. - (neck * (.083 + .093 * np.sin(4.2 * (t + 13. + .049 * x ** 2))))[:, None]
    rough = 164 + 3.2 * pore - 18 * bell(a, 2.) * bell(t + 3., 1.71)
    return color, rng.normal(0., 3.15, (len(t), 2)), rough, weight


def locks(ws):
    """Silver temple locks with a dark root behind the rolled kerchief edge."""
    rng = ws.rng
    grey = np.array([162., 152., 135.])
    dark = np.array([91., 82., 69.])
    silver = np.array([218., 211., 201.])
    for side in [-1., 1.]:
        # A soft pad beneath the cloth conceals the air behind the ears.
        pad = np.array([[2.27, 6.13, 15.11], [5.16, 5.07, 14.04], [7.62, 3.06, 13.26],
                        [8.74, 1.31, 12.06], [9.73, -.57, 10.36], [10.12, -2.3, 8.6],
                        [10.04, -4.97, 5.15], [9.12, -7.37, 2.54], [7.21, -9.57, .15]])
        pad[:, 0] *= side
        for i in range(31):
            t = np.linspace(0., 1., 19)
            centre = path(pad, len(t))
            n = normalize((.27 + .73 * t[:, None]) * side * X + (.94 - t[:, None]) * Z + .14 * Y)
            tilt = rng.uniform(-.36, .73)
            offset = np.sin(t * rng.uniform(8., 15.) + rng.uniform(0, TAU))
            centre += n * (.081 + .34 * offset + tilt)[:, None]
            centre[:, 1] += rng.uniform(-.65, 1.11) + .28 * np.sin(13 * t + i)
            centre[:, 2] += rng.uniform(-.37, .76)
            w = (.17 + .64 * np.sin(PI * t) ** .63) * (1. - .84 * t ** 5)
            shade = (dark if i % 3 else grey) * rng.uniform(.82, 1.27)
            if i < 7:
                ws.hair.tube(centre, w * .83, shade, 6, facing=n, flat=.87)
            ws.cards.lock(centre, w, shade * 1.24, n, i % 3, reverse=i % 2)
        for i in range(53):
            # The wisps turn through the warm key light on the cheek side.
            q = np.array([[.21, 6.88, 16.26], [2.86, 5.56, 15.83], [5.65, 4.13, 14.93],
                          [7.78, 2.83, 13.91], [8.96, .75, 12.45], [10.21, -1.92, 10.11],
                          [10.47, -4.78, 7.37], [10.24, -7.78, 5.42], [9.67, -10.78, 2.91]])
            q[:, 0] *= side
            t = np.linspace(0., 1., 25)
            n = normalize((.15 + .85 * np.sin(t[:, None] * 1.83)) * X * side
                          + np.cos(t[:, None] * 1.82) * Z + Y * (.1 - .14 * t[:, None]))
            p = path(q, len(t))
            phi = rng.uniform(0., TAU) + t * rng.uniform(11, 19)
            p[:, 1] += rng.uniform(-.69, 1.28) + .39 * np.sin(phi + .79)
            p += n * (rng.uniform(-.52, .42) + .38 * np.sin(phi) + .138 * np.cos(1.83 * phi))[:, None]
            p[:, 2] += rng.uniform(-.18, .74) + .25 * np.cos(phi + 1.03)
            shade = [grey, silver, dark, grey][i % 4] * rng.uniform(.76, 1.21)
            w = rng.uniform(.14, .44) * (.22 + .78 * np.sin(PI * t) ** .58)
            ws.cards.lock(p, w, shade, n, i % 4, cols=2, reverse=i % 2)
            if i % 6 == 0:
                ws.hair.tube(p, .092 * np.sin(PI * t) + .015, shade, 4, facing=n)
        for i in range(33):
            # Short curls fall loosely above the ear, with a few longer ones.
            t = np.linspace(0., 1., 17)
            phi = t * rng.uniform(6.2, 10.7) + rng.uniform(0., TAU)
            p = np.stack([side * (rng.uniform(7.96, 8.99) + .87 * np.sin(phi) + .84 * t),
                          rng.uniform(2.79, 4.33) - t * rng.uniform(4.7, 9.22),
                          rng.uniform(11.87, 13.27) + .81 * np.cos(phi) - 3.12 * t], axis=-1)
            ws.cards.lock(p, .034 + .18 * np.sin(t * PI), silver if i % 3 else dark,
                          side * X + .43 * Z, 2, cols=2)
        for i in range(32):
            # Fine, curling strands flow into the kerchief fall and naturally
            # soften the clipped tips at the low-poly lining of the cloth.
            t = np.linspace(0., 1., 18)
            phase = t * rng.uniform(7., 15.) + rng.uniform(0., TAU)
            taper = np.sin(t * PI) ** .57
            p = np.stack([side * (rng.uniform(8.55, 9.94) + 1.21 * taper + 1.07 * np.sin(phase) - 1.71 * t),
                          rng.uniform(1.16, 2.41) - rng.uniform(10.5, 14.05) * t + .24 * np.cos(phase),
                          rng.uniform(10.8, 13.13) - t * rng.uniform(6.46, 11.77) + .82 * np.cos(phase)], axis=-1)
            tint = (silver if i % 3 else grey) * rng.uniform(.74, 1.13)
            if i % 4 == 0:
                ws.hair.tube(p, .022 + .053 * taper, tint, 4, facing=Z)
            ws.cards.lock(p, .041 + .32 * taper, tint, side * X + Z, 2 + i % 2, cols=2)
        for i in range(27):
            t = np.linspace(0., 1., 21)
            phase = t * rng.uniform(8., 13.) + rng.uniform(0., TAU)
            q = np.array([[.31, 6.22, 15.86], [2.11, 5.47, 15.84], [4.69, 4.59, 15.69],
                          [6.2, 3.19, 15.2], [7.62, 2.46, 14.68], [8.65, .94, 13.84],
                          [9.37, -.89, 12.4], [10.24, -2.99, 11.21]])
            q[:, 0] *= side
            p = path(q, len(t))
            p[:, 1] += rng.uniform(-.54, .51) + .38 * np.cos(phase)
            p[:, 2] += .52 * np.sin(phase) + rng.uniform(-.1, .48)
            p[:, 0] += (.24 + .91 * t) * np.sin(phase + .47)
            normal = normalize((.19 + .68 * t[:, None]) * side * X + Z)
            w = rng.uniform(.009, .049) * (.19 + .81 * np.sin(PI * t))
            shade = (silver if i % 3 != 1 else grey) * rng.uniform(.79, 1.19)
            if i % 3 == 0:
                ws.hair.tube(p, w, shade, 3, facing=normal)
            ws.cards.lock(p, w * 4.4, shade, normal, 2, cols=2)
