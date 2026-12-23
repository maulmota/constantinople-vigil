"""Fit each existing skin to its own front, side and three-quarter studies.

Coordinates are centimetres in the GLB rest frame. Y is up, +Z is forward.
X < 0 is the character's anatomical right. Scales below are design values for
the base rig before the character-wide scale, not measurements of a real person.
"""
from dataclasses import dataclass

import numpy as np
from scipy.interpolate import PchipInterpolator


@dataclass(frozen=True)
class Person:
    eye_y: float
    eye_z: float
    eye_half: float
    # Original anchor levels down from the eye, then corresponding target levels.
    old: tuple
    new: tuple
    # Width profile from centre line to ear, measured in centimetres.
    width: tuple
    # Three face cameras. The side cameras use pupil, chin and tragus marks.
    front: tuple
    right: tuple
    left: tuple
    complexion: tuple
    iris: tuple
    hand_gain: tuple

    @property
    def eye_separation(self):
        return self.width[0] * 2


FIT = {
    # Front marks in pixels: midline x, eye height, half eye separation,
    # nose tip, lip seam, chin and upper limit for unobstructed forehead.
    # Each profile has eye front, eye height, tragus x and underside of chin.
    "ragna": Person(
        152.29, 15.43, 3.54, (3.93, 7.15, 11.1, 10.86), (3.68, 6.86, 11.03, 11.19),
        (3.22, 4.82, 6.94, 8.56),
        (563, 574, 136, 728, 865, 1040, 294),
        (872, 559, 514, 982), (190, 556, 522, 984),
        (198, 143, 119), (91, 109, 118), (1.03, 1.02, 1.01)),
    "niketas": Person(
        163.29, 14.95, 3.65, (4.35, 8.07, 13.45, 12.16), (4.04, 7.14, 11.83, 11.25),
        (3.26, 5.03, 6.77, 8.56),
        (558, 567, 139, 741, 872, 1069, 362),
        (864, 583, 489, 1055), (217, 559, 586, 1027),
        (185, 134, 103), (79, 52, 38), (.90, .83, .74)),
    "irene": Person(
        159.4, 13.59, 3.36, (3.57, 6.72, 10.9, 11.25), (3.68, 6.91, 11.46, 11.17),
        (3.22, 4.97, 6.98, 8.68),
        (546, 563, 145, 727, 876, 1080, 280),
        (882, 542, 490, 1031), (219, 568, 592, 1019),
        (194, 139, 106), (111, 91, 53), (.97, .91, .82)),
    "yusuf": Person(
        163.29, 14.95, 3.65, (4.35, 8.07, 13.45, 12.16), (3.75, 7.26, 12.36, 11.24),
        (3.25, 4.96, 7.08, 8.97),
        (553, 528, 132, 679, 822, 1060, 353),
        (864, 522, 486, 1050), (243, 514, 613, 1038),
        (145, 89, 60), (62, 40, 29), (.55, .404, .32)),
    # The original lamplighter's portrait has lower cheeks, a soft chin and
    # a lined brow. Keep the temples where the articulated kerchief expects.
    "thekla": Person(
        152.29, 15.43, 3.54, (3.93, 7.15, 11.1, 10.86), (3.91, 7.05, 11.13, 10.86),
        (3.33, 4.96, 7.20, 8.86),
        (629, 495, 157, 652, 790, 989, 182), (), (),
        (183, 126, 93), (95, 64, 35), (1., 1., 1.)),
}


def sat(value):
    return np.clip(value, 0., 1.)


def fade(value):
    t = sat(value)
    return t * t * (3 - 2 * t)


def bell(value, width):
    return np.exp(-np.square(value / width))


class Sculpt:
    def __init__(self, hero):
        self.hero = hero
        self.person = f = FIT[hero]
        nose, mouth, chin, crown = f.old
        tip, lip, jaw, top = f.new
        # Keep lower neck rings planted under the original collar.
        self.vertical = PchipInterpolator(
            [-30, -20, -chin, -mouth, -nose, -1.0, 0., 1.1, 5.0, crown, 16],
            [-30, -20, -jaw, -lip, -tip, -1.0, 0., 1.1, 5.0, top, 16],
        )
        eye, canthus, temple, ear = f.width
        half = f.eye_half
        ex, tx, ax = {
            "ragna": (5.33, 8.29, 10.18), "irene": (5.02, 7.85, 9.88),
            "niketas": (5.49, 8.57, 10.7), "yusuf": (5.49, 8.57, 10.7),
            "thekla": (5.33, 8.29, 10.18)
        }[hero]
        self.horizontal = PchipInterpolator([0, half, ex, tx, ax, 14], [0, eye, canthus, temple, ear, 12])

    def surface(self, p, group="Skin"):
        """Move the lid margins and tear ducts with the face, keep irises round."""
        f = self.person
        x, y, z = p.T
        t = y - f.eye_y
        a = abs(x)
        s = np.sign(x)
        # Connect altered jaw to the original neck as it enters the costume.
        influence = fade((t + 18.0) / 6.7)
        X = x + (s * self.horizontal(a) - x) * influence
        Y = y + (self.vertical(t) - t) * fade((t + 19.5) / 6.3)
        Z = z.copy().astype(float)
        side = np.abs(X)
        face = fade((z - (f.eye_z - 7.6)) / 4.9)
        corner = a - f.eye_half
        orbit = bell(corner, 1.88) * bell(t, .90) * face
        upper = fade((t + .24) / .43)
        eye = group in ("Chestnut", "Cornea", "Sclera")
        if eye:
            # Move all three layers with the orbit. The narrow rim of iris
            # overlaps the sclera aperture under oblique views.
            X = x + s * (f.width[0] - f.eye_half)
            Y = y + .027 * s
            if group != "Sclera":
                X += (x - s * f.eye_half) * .039 - s * .027
                Y += t * .05 + .032
                Z += .035
            elif self.hero in ("ragna", "thekla"):
                edge = fade((abs(corner) - .83) / .86)
                X -= s * corner * .088 * edge
                Z -= edge * .198
            return np.column_stack((X, Y, Z))

        def mask(cx, cy, sx, sy):
            return bell(a - cx, sx) * bell(t - cy, sy) * face

        # The right ear flares a little more on the inherited mesh.
        ear = fade((a - 6.4) / 1.65) * fade((9.4 - z) / 3.3) * bell(t + 2, 4.0)
        X += .14 * ear
        Z += (.23 + .19 * s) * ear
        # Open the existing eyelid, never scale the eyeballs. The small
        # longitudinal offset keeps the wet lash margin sitting over the sclera.
        lift = {"ragna": .14, "irene": .175, "niketas": .14, "yusuf": .082, "thekla": .168}[self.hero]
        Y += orbit * (lift * upper - .018 * (1 - upper) + .036 * s)
        Y += .098 * corner * bell(corner, 2.4) * bell(t + .02, .73) * face
        Z -= orbit * (.035 + .041 * upper)
        mouth = t + f.old[1]
        # The base cages have very different chin, lip and cheek volumes.
        if self.hero == "ragna":
            X -= s * (.33 * mask(4.9, -5.6, 2.2, 2.9) + .23 * mask(2.66, -7, 1.4, 1.55))
            X += s * (.05 * mask(1.51, -3.92, 1.3, 1.14) + .23 * mask(5.9, -9, 1.6, 2.2))
            X += .075 * mask(.0, -1.74, 1.04, 1.55)
            Z -= 1.27 * mask(4.33, -5.5, 2.55, 3.42) + .47 * mask(3.0, -8.6, 2.55, 2)
            Z -= .52 * mask(0, -.85, 1.22, 1.13)
            Z += .11 * mask(.4, -1.83, 1.1, .55) + .15 * mask(0, -3.78, 1.4, 1.18)
            Z += .32 * mask(0, -6.8, 1.96, 1.1) + .17 * mask(.0, -9.67, 2.1, 1.27)
            Y += .17 * mask(2.85, -7.1, 1.36, 1.36)
            # The brow and upper cheeks of the original taper very suddenly.
            Z -= .34 * mask(4., -3.94, 2.0, 1.94) + .27 * mask(0, -3.29, 1.61, 1.54)
            Z += .11 * mask(.26, -8.02, 1.84, .56)
            Z += .137 * mask(4.81, -.16, .71, .84)
            # Reduce the broad original neck without a hard collar join.
            X *= 1 - .13 * bell(t + 12.8, 2.9) * (1 - face)
            Y -= .29 * mask(5.68, -8.8, 1.33, 1.75)
        elif self.hero == "thekla":
            # The previous cage concentrated the jowl in a sharp corner.
            # Broaden it below the lip, with a low fold running to the jaw.
            X -= s * (.22 * mask(6.18, -6.07, 1.86, 2.94) + .17 * mask(3., -7.1, 1.85, 1.2))
            X += s * .21 * mask(4.39, -9.17, 1.1, 1.38)
            Y -= .36 * mask(4.55, -7.84, 1.92, 2.13)
            Y -= .27 * mask(6.37, -8.4, 1.81, 1.54)
            Y += .172 * mask(2.54, -7.22, 1.41, 1.32)
            Z -= 1.13 * mask(4.42, -5.35, 2.51, 3.21) + .56 * mask(3.54, -8.32, 2.1, 2.14)
            Z += .29 * mask(0, -7.1, 1.52, 1.12) + .34 * mask(.12, -9.76, 2.14, 1.16)
            Z -= .21 * mask(0., -8.54, 2.13, .52)
            Z -= .43 * mask(0., -1.26, 1.25, 1.81)
            Z += .23 * mask(.0, -3.84, 1.63, .99)
            Z += .23 * mask(3.46, -1.11, 1.63, .43) - .16 * mask(3.33, -1.54, 1.53, .37)
            Z += .156 * mask(4.87, -.09, .74, .78)
            fold = 2.11 + .38 * (-t - 4.44)
            Z -= .22 * mask(fold, -6.32, .38, 2.21)
            Z += .22 * mask(fold + .87, -6.82, .85, 2.63)
            # Relax the large under-chin step into shallow neck folds.
            X *= 1 - .08 * bell(t + 12.63, 2.72) * (1 - .84 * face)
            Z += .073 * np.cos((t + 13 + .07 * a) * 4) * bell(t + 13., 1.77) * fade((z - 6) / 5)
        elif self.hero == "niketas":
            X -= s * (.278 * mask(1.88, -4.71, 1.05, 1.87) + .24 * mask(5.2, -6.82, 2., 2.28))
            X += s * (.18 * mask(6.11, -2.17, 1.68, 1.87) + .27 * mask(5.55, -10., 1.87, 2.54))
            X *= 1 - .085 * bell(t + 12.95, 3.0) * (1 - face)
            Z += .27 * mask(4.76, -2.3, 2.2, 2.0) - .38 * mask(4.8, -6.41, 1.7, 2.36)
            Z -= .52 * mask(.0, -2.98, 1.32, 2.85) + .61 * mask(.0, -10.75, 3.05, 2.22)
            Z -= .22 * mask(0., -5.7, 1.8, 1.42)
            Z += .24 * mask(0., -7.41, 2.04, .67)
            Z -= .41 * mask(.0, -3.5, 1.33, 2.7) + .27 * mask(3.8, 1.6, 2.3, 1.55)
            Z -= .31 * mask(0., -7.08, 2.06, .75)
            X -= .19 * s * mask(3.88, -11.39, 2.62, 2.02)
            Y += .084 * mask(2.8, -8, 1.39, 1.46)
            Y -= .24 * mask(1.56, -4.53, 1.24, 1.21)
        elif self.hero == "irene":
            X += s * (.20 * mask(1.87, -6.67, 1.22, 1.41) + .197 * mask(4.2, -7.44, 2.38, 2.84))
            X += s * (.25 * mask(5.35, -4.24, 2.17, 1.8) + .23 * mask(3.84, -9.16, 2.4, 1.58))
            Z -= .61 * mask(0, -2.8, 1.3, 2.26)
            Z += .29 * mask(.0, -4.11, 1.55, 1.05) + .48 * mask(4.63, -2.84, 2.44, 2.22)
            Z += .26 * mask(2.92, -7.38, 1.65, 2.64) + .41 * mask(.0, -9.66, 2.15, 1.44)
            Z -= .21 * mask(.1, -7.35, 1.91, .84)
            Z -= .27 * mask(0, -5.55, 1.72, .9) + .16 * mask(4., -3.5, 2.39, 1.72)
            Y += .056 * mask(2.61, -6.9, 1.75, .83)
            Y -= .118 * mask(1.4, -3.89, 1.18, .92)
        else:  # Yusuf
            X += s * (.29 * mask(1.87, -4.62, 1.38, 1.62) + .20 * mask(3.3, -7.65, 1.91, 1.37))
            X += s * (.165 * mask(5.23, -3.13, 1.73, 2.13) + .277 * mask(4.43, -11, 2.9, 2.5))
            Z -= .86 * mask(.0, -2.1, 1.61, 2.85) + .56 * mask(0., -4.91, 2.16, 1.49)
            Z += .41 * mask(5.4, -3.24, 2.6, 2.26) + .22 * mask(3.45, -7.05, 2.7, 2.03)
            Z += .20 * mask(.0, -8.0, 2.5, 1.55)
            Y += .205 * mask(1.27, -4.68, 1.55, 1.9)
            Y -= .162 * mask(2.52, -8.18, 1.35, 1.31)

        # Close the resting lips and keep compressed corners out of the teeth.
        Y -= .09 * np.tanh(mouth / .26) * bell(mouth, 1.00) * bell(side, 3.15) * face
        return np.column_stack((X, Y, Z))
