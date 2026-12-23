"""The practice post and the Bellfounder's dry, original 48 kHz instruments.

Importing this module registers the takes with forge. Each take gets its own
deterministic RNG and the same early reflections and level calibration as the
other combatants. Positions, the nave and the player's faders belong to C++.
"""
import numpy as np

from forge import clock, cue, db, fx, mix, modes, n, orchestra as o, puff, tooth


def fibre(r, seconds, tension):
    """Strands break in groups as a coil unwinds. The last few only scrape."""
    slip = fx.creak(r, seconds, [(0, 54), (.31, 37), (1, 13)],
                    fx.body(r, 570, 3470, 14, .044, .011), .36, .47)
    short = fx.hail(r, int(190*seconds), seconds, 1680, 7170, 3.8, .13, 1.63, 13)
    brush = fx.rustle(r, seconds, 2650*tension, .83, 53, 3.6)
    return mix((0, -3, slip), (.001, -3, short), (.003, 0, brush))


def cedar(r, low=False):
    # The shaft is long enough to flex against its stone socket. A high
    # strike favours the cross-grain modes. Keep the fundamental short.
    note = r.choice(('D3', 'D3', 'A2') if low else ('A3', 'D4', 'D4', 'D3'))
    pitch = o.hz(note)*r.uniform(.981, 1.019)
    bar = modes(r, pitch, r.uniform(.051, .074) if low else r.uniform(.032, .052),
                [(1, -1, 1), (1.51, -8, .74), (2.72, -3, .64), (4.97, -8, .39),
                 (7.76, -11, .28), (11.6, -14, .17)], .014)
    bite = fx.knock(r, pitch*1.54, 4300, r.uniform(.51, .89), .041)
    foot = fx.stone(r, 154, 2050, 1.15, .026)
    return mix((0, 0, bite), (.001, -1 if low else -3, bar), (r.uniform(.009, .021), -6 if low else -12, foot))


@cue('hit_wood_light', -22.5, 8)
def rap(r):
    return mix((0, 0, cedar(r)), (.001, -5, fibre(r, r.uniform(.072, .138), .91)),
               (.006, -8, fx.crack(r, 2250, .29, .003, 3, .016)))


@cue('hit_wood_heavy', -18.8, 7, 10)
def hew(r):
    return mix((0, 0, cedar(r, True)), (.001, -4, fx.crack(r, 1290, .34, .008, 9, .038)),
               (.005, -3, fx.thud(r, 76, .071, 5)), (.012, -6, fibre(r, .159, .76)),
               (r.uniform(.053, .084), -11, fx.knock(r, 179, 1960, 1.32, .044)))


@cue('fleck_wood', -29, 6)
def uncoil(r):
    return mix((0, 0, fibre(r, r.uniform(.135, .245), 1.23)),
               (r.uniform(.035, .073), -6, fx.skitter(r, 5, 720, 3590, .057, 5, .34)))


@cue('hit_wood_arrow', -22, 7, 9)
def bury(r):
    # A lodged shaft rolls under tension, then loses motion against straw.
    # Separate the rear flutter from the dry, close horn at release.
    t = clock(.235)
    p = fx.TAU*(r.uniform(294, 342)*t + .99*(1-np.exp(-t*49)))
    bend = (np.sin(p)+.32*np.sin(2.78*p)+.21*np.sin(5.23*p))*np.exp(-t*18)
    bend *= (.63+.37*np.cos(fx.TAU*(r.uniform(24, 30)*t-22*t*t)))*(-np.expm1(-t*600))
    return mix((0, 0, fx.knock(r, 320, 3300, .48)), (.001, -2, cedar(r)),
               (.003, -2, fibre(r, .082, 1.24)), (.009, -5, bend),
               (.025, -8, fx.rustle(r, .129, 1780, .58, 21, 2)))


@cue('hit_wood_fire', -23, 6)
def singe(r):
    heat = fx.hail(r, 37, .293, 1220, 7920, 3.4, .07, 1.18, 9)
    return mix((0, -1, cedar(r)), (.002, -3, fibre(r, .124, 1.4)),
               (.011, 0, puff(r, .172, 630, 1720, .12)), (.039, -5, heat),
               (r.uniform(.093, .163), -9, fx.crack(r, 3100, .15, .003, 3, .027)))


@cue('hit_wood_brine', -22, 4)
def soaked(r):
    return mix((0, 0, fx.lp(cedar(r, True), 1600)), (.002, -2, fx.knock(r, 215, 2100, .7, .024, True)),
               (.006, -1, fx.slosh(r, .171, 52, .64, 3.9, 1020, spray=0)),
               (.031, -7, fibre(r, .141, .58)))


@cue('hit_wood_glint', -23.5, 5)
def gilded(r):
    # This is the bright response to bronze, glass and light against wood.
    # The weapon's own edge supplies the attack.
    ring = modes(r, o.hz(r.choice(('A4', 'D5'))), .078,
                 [(1, -1, 1), (2, -3, .71), (3.04, -9, .61), (4.2, -9, .33)])
    return mix((0, 0, cedar(r)), (.003, -3, fibre(r, .115, 1.18)),
               (.008, -6, ring), (.021, -9, fx.hail(r, 15, .158, 2730, 6180, 9, .14)))


# The split lip is always the same casting. A second, weaker set of modes
# beats against the first. The crack opens further under the hard mallet,
# killing the high modes long before the hum has died away.
CASTING = (
    # ratio to strike pitch, level, decay, split in Hz
    (.499, -6, 1.24, 1.33), (1, -1, 1, 2.73), (1.194, -9, .71, 4.71),
    (1.506, -11, .77, 3.1), (2.002, 0, .57, 5.8), (2.523, -12, .34, 7.4),
    (2.708, -12, .31, 9.7), (3.018, -8, .29, 13.4), (4.178, -13, .24, 17.2),
    (5.44, -16, .19, 23.1), (6.869, -18, .125, 28.6), (8.48, -22, .084, 33.7),
    (11.7, -24, .068, 49.2), (14.37, -29, .053, 57.8),
)


def cracked(r, pitch, life, hardness=1):
    """A single strike with no room tail or automatic second stroke."""
    t = clock(min(3.25, life*5.9))
    ring = np.zeros_like(t)
    node = r.uniform(.21, .74)
    for i, (ratio, level, decay, split) in enumerate(CASTING):
        freq = o.hz(pitch)*ratio
        if freq > 11300:
            continue
        k = min(len(t), n(7.2*life*decay))
        u = t[:k]
        phase = r.uniform(-.42, .42)
        amp = db(level+min(12, i)*(hardness-1))*(.71+.29*abs(np.sin(np.pi*(i+1)*node)))
        cycles = fx.TAU*freq*u + phase
        ring[:k] += amp*np.exp(-u/(life*decay))*(
            np.sin(cycles)+.53*np.sin(cycles+fx.TAU*split*u+.43))
    return ring*(-np.expm1(-t*(610+690*hardness)))*fx.settle(len(t)/fx.SR)


def mallet(r, sharp=1):
    return mix((0, 0, fx.knock(r, 213, 2870, .92/sharp, .046)),
               (.001, -3, fx.plate(r, 330, 6210, .051, .54/sharp, 33, 1.24)),
               (.004, -3, fx.thud(r, 87, .042, 4)))


def tongue(r, pitch, life=.09):
    return mix((0, -4, mallet(r, 1.14)), (.001, 0, cracked(r, pitch, life, 1.18)))


@cue('foundry_yoke', -30, 4, 5, 'foley')
def yoke(r):
    return mix((0, -4, fx.plate(r, 190, 2650, .061, .71)),
               (.031, 0, fx.creak(r, .185, [(0, 14), (.43, 32), (1, 9)],
                                  fx.body(r, 247, 3210, 27, .0044, .061), .4, .79)),
               (r.uniform(.072, .125), -5, cracked(r, 'A3', .103, .7)))


@cue('foundry_rise', -21, 2, 12, 'creature')
def lift(r):
    return mix((0, -3, yoke(r)), (.012, -1, fx.thud(r, 72, .087)),
               (.092, -4, tooth(r, .521, 302, 3900)), (.36, -5, tongue(r, 'D3', .17)),
               (.663, -7, tongue(r, 'A3', .143)), (.892, 0, cracked(r, 'Eb3', .362, .78)),
               (.897, -3, mallet(r, .73)))


@cue('warn_foundry_toll', -22.6, 4, 12, 'creature')
def call(r):
    # Three lanes, one ascending fifth and a fall onto the unresolved Eb.
    # The octave below belongs to his answering mallet, never to this cue.
    return mix((0, 0, tongue(r, 'D4')), (.245, -1, tongue(r, 'A4', .083)),
               (.411, 0, tongue(r, 'Eb4', .146)), (.12, -10, yoke(r)))


@cue('warn_foundry_rim', -22.4, 4, 13, 'creature')
def answer(r):
    # Open window. A small upward semitone rub against the fifth, then the
    # rim sings under tension. No impact or countdown is baked into the swell.
    sec = 1.286
    t = clock(sec)
    vib = np.sin(fx.TAU*5.7*t)
    rub = np.sin(fx.TAU*o.hz('Eb4')*t+.19*vib) + .47*np.sin(fx.TAU*o.hz('A4')*t-.27*vib)
    rub += .28*np.sin(fx.TAU*(o.hz('Eb5')+4.1)*t)
    rub *= fx.ease(sec, [(0, 0), (.18, .23), (.45, .36), (.89, .94), (1, 0)])
    return mix((0, 0, tongue(r, 'A4', .113)), (.173, -1, tongue(r, 'Eb5', .124)),
               (0, -5, rub), (.29, -10, tooth(r, .83, 1030, 3790, .37)[::-1]))


@cue('warn_foundry_sweep', -23, 4, 12, 'creature')
def drag(r):
    return mix((0, 0, fx.plate(r, 420, 5500, .058, .42)), (.008, -3, tongue(r, 'A3', .109)),
               (.014, -2, tooth(r, .425, 870, 3510, 1.5)), (.023, -3, fx.swish(r, .59, 1410, 810, 159, .39)),
               (.267, -7, cracked(r, 'D3', .106, .67)))


@cue('warn_foundry_crush', -23.6, 4, 12, 'creature')
def brace(r):
    # Leave the first 130 ms to the universal two-stroke red code.
    return mix((0, -5, fx.thud(r, 95, .062, 5)), (.151, 0, cracked(r, 'A3', .162, .79)),
               (.153, -1, mallet(r)), (.211, -3, yoke(r)),
               (.38, -4, fx.swish(r, .51, 176, 829, 285, .74, .41)))


@cue('foundry_toll', -19.9, 4, 12, 'creature')
def toll(r):
    return mix((0, -2, mallet(r)), (.002, 0, cracked(r, 'D3', .627)),
               (.005, -3, fx.thud(r, 61, .077, 7)), (.012, -11, fx.hail(r, 11, .166, 553, 2180)))


@cue('foundry_echo', -19.3, 4, 12, 'creature')
def retort(r):
    # An octave brighter, the broken rim swings back and exposes its edge.
    return mix((0, -3, mallet(r, 1.35)), (.001, 0, cracked(r, 'D4', .47, 1.31)),
               (.003, -3, cracked(r, 'D3', .378, .82)), (.008, -4, fx.thud(r, 71, .094, 5)),
               (.031, -9, tooth(r, .256, 520, 3370)))


@cue('foundry_choke', -24, 4, 14, 'creature')
def choke(r):
    # Pin the clapper against the rim. No victory chime in the earned rest.
    x = mix((0, 0, fx.knock(r, 420, 2810, .68, .018)), (.002, -2, cracked(r, 'D3', .022, .42)),
            (.009, -3, fx.thud(r, 91, .021, 4)), (.018, -7, fibre(r, .054, .69)))
    return x[:n(.111)]*fx.settle(.111)


@cue('foundry_sweep', -22.4, 4, 10, 'creature')
def scythe(r):
    return mix((0, -2, mallet(r)), (.002, 0, fx.swish(r, .343, 255, 1090, 105, .226, .67, -3)),
               (.023, -4, fx.swish(r, .295, 1190, 2190, 315, .283, .53)),
               (.061, -6, cracked(r, 'A3', .136, .74)))


@cue('foundry_crush', -19.5, 4, 11, 'creature')
def hammer(r):
    return mix((0, 0, mallet(r, 1.17)), (.001, -1, fx.stone(r, 149, 3820, .77, .051)),
               (.007, 0, fx.thud(r, 58, .097, 5)), (.014, -2, cracked(r, 'A2', .216, 1.24)),
               (.041, -5, fx.hail(r, 27, .357, 460, 3800, 6, .24, 1.2, 10)),
               (.118, -9, fx.skitter(r, 6, 510, 2300, .097, 8)))
