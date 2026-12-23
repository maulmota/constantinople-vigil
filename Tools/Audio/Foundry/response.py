"""The unstruck note. Twenty bars in Vigil's D tuning, grouped 3 + 2 + 2."""
import numpy as np

from forge import fx, mix, orchestra as o, rng, SR
from .instruments import cracked


# The three short notes in the lane warning become a long bowed question.
# A pair of low horns answers from the opposite side. In the last four bars
# they swap parts and the answer resolves before the missing final stroke.
LINES = (
    (0, 'bow',  -.37, 'D4:3 A4:2 Eb4:2 | F#4:1 G4:1 F#4:1 D4:2 r:2'),
    (2, 'horn',  .34, 'C3:2 Eb3:1 G3:2 C4:2 | A3:3 Eb3:1 D3:2 r:1'),
    (6, 'bow',  -.31, 'r:3 G4:2 Eb4:2 | F#4:1 Eb4:1 D4:3 r:2'),
    (12, 'horn', .35, 'C3:3 G3:2 Eb3:2 | r:3 G3:1 Bb3:1 C4:1 r:1'),
    (16, 'horn', .27, 'D3:3 A3:2 Eb3:2 | F#3:1 G3:1 F#3:1 D3:2 r:2'),
    (18, 'bow', -.29, 'Eb4:2 G4:1 Bb4:2 Eb5:2 | A4:2 G4:1 F#4:1 Eb4:1 D4:1 r:1'),
)


def performance():
    assert SR == o.SR == 48000 and len(o.BFORM) == 20
    o.rng = r = rng('bellfounder', 0)
    performance = o.Bus(o.B7*len(o.BFORM))
    for bar, voice, pan, text in LINES:
        horn = voice == 'horn'
        at, x = o.line(voice, o.sevens(bar, text), o.E8, players=2 if horn else 3, centre=pan,
                       width=.38, breath=.034, vib=5 if horn else 10, attack=.072, slide=.038,
                       light=1.56 if horn else 1.84, ornament=False)
        # Balance each answer by its active phrase, not the intervening rest.
        level = -28.8 if bar in (6, 12) else -25
        performance.add(at, x, fx.amp(level-o.lufs(x, SR)))
    performance.shape(o.eq(92, 4750, [(281, -2.8, .55)], lift=(930, 5.5)))
    performance.x *= fx.amp(-26-o.lufs(performance.x, SR))

    # The small smith on the left strikes a maple handle against the anvil;
    # the right player deadens the casting with leather between hammer blows.
    # The middle leaves the original horns clear and moves the hammer offbeat.
    handles = [mix((0, 0, fx.knock(r, 254, 3530, .72, .05)),
                   (.007, -4, fx.stone(r, 427, 2400, .7, .03))) for _ in range(5)]
    plates = [fx.plate(r, 379, 3870, .074, .69, 37) for _ in range(5)]
    patterns = (
        ((0, -14), (2.5, -20), (3, -11), (5, -14)),
        ((0, -15), (3, -12), (4.5, -21), (5, -12), (6.5, -20)),
        ((0, -14), (2, -18), (3, -11), (5.5, -16)),
        ((0, -13), (3, -12), (3.5, -18)),
    )
    for bar, chord in enumerate(o.BFORM):
        t = bar*o.B7
        root, fifth = o.CHORDS[chord][1:3]
        middle = 4 <= bar < 16
        for k, (beat, level) in enumerate(patterns[bar % 4]):
            h = (bar*2+k) % 5
            metal = beat in (3, 5.5, 6.5)
            strike = plates[h] if metal else handles[h]
            performance.add(t+beat*o.E8+r.uniform(-.008, .008),
                            fx.lv(strike, level-7), pan=.48 if metal else -.46)
        # A partial on the downbeat binds the small anvil to the low drum.
        # No triplet of high iron here. That sound is reserved for danger.
        if bar % 4 != 3:
            note = fifth if bar % 2 else root
            x = cracked(r, note, .15 if middle else .207, .36)
            performance.add(t + (.5*o.E8 if middle else .007), fx.lv(x, -22), pan=.14)
        if bar % 4 in (1, 2):
            skin = o.hit('ka', .54)
            performance.add(t+4*o.E8, fx.lv(skin, -23), pan=-.19)
        if bar % 4 == 2:
            performance.add(t+5*o.E8, fx.lv(o.hit('dum', .71), -18), pan=.13)
    # EQ and the entire diffuse tail wrap on the exact 2,352,000-frame grid.
    performance.shape(o.eq(78, 5450, [(240, -1.7, .65), (2430, -2.1, .53)]))
    performance.through(o.hall(2.48, .033, 211, 3710), .73, .38).glue(1.37).warm(.69)
    assert len(performance.x) == 49*SR and np.isfinite(performance.x).all()
    return performance.x
