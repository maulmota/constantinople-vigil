"""Vigil's new dry instruments. Everything here is made from matter.

The two original offline instruments are read as libraries, never executed as
publishers. All random generators are private to a take, so adding a cue cannot
retune an existing one. No audio service, external samples or runtime Python.
"""
from pathlib import Path
from importlib.util import module_from_spec, spec_from_file_location
import sys
import zlib

sys.dont_write_bytecode = True

import numpy as np
import soundfile as sf
from scipy import signal

TOOLS = Path(__file__).resolve().parent
PROJECT = TOOLS.parents[1]
ORIGINAL = PROJECT.parent / 'Threejs'
LIBRARY = ORIGINAL / 'public' / 'audio'


def instrument(name):
    spec = spec_from_file_location('vigil_' + name, ORIGINAL / 'tools' / 'audio' / (name + '.py'))
    mod = module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


fx = instrument('sfx')
orchestra = instrument('score')
# Render new performances at 48 kHz. Preserve the 500 Hz gesture grid in
# the original instruments, and leave their source and published tracks alone.
orchestra.SR, orchestra.HOP = 48000, 96
SR, D = fx.SR, fx.D
mix, n, db, clock = fx.mix, fx.n, fx.amp, fx.clock
CUES = {}


def rng(name, take):
    return np.random.default_rng([1150, zlib.crc32(name.encode()), take])


def source(cue, r):
    files = fx.CUES[cue]['count']
    path = LIBRARY / 'sfx' / f'{cue}_{r.integers(1, files + 1)}.ogg'
    x, sr = sf.read(path)
    assert sr == SR and x.ndim == 1
    return x


def cue(name, level, count=4, priority=8, bus='combat', loop=False):
    def register(make):
        CUES[name] = (make, level, count, priority, bus, loop)
        return make
    return register


def render(name, take):
    make, level, _, _, _, loop = CUES[name]
    r = rng(name, take)
    x = make(r)
    if not loop:
        x = fx.near(r, x, -13, .019, 4900)
    x = fx.tidy(x, dict(low=31, top=11800, loop=loop))
    # Leave the trim in the directory, separate from the PCM.
    x = fx.fit(x, -18)
    return x, db(level - fx.loudness(x))


def modes(r, f, decay, partials, detune=.006, attack=.00045):
    """Freely vibrating modes, struck off-centre. A moving node changes the take."""
    t = clock(min(4.5, decay * 6))
    out = np.zeros_like(t)
    strike = r.uniform(.2, .8)
    for i, (p, gain, life) in enumerate(partials):
        f0 = f * p * r.uniform(1 - detune, 1 + detune)
        if f0 > 15000:
            continue
        amp = db(gain) * (.58 + .42 * abs(np.sin(np.pi * (i + 1) * strike)))
        pair = r.uniform(.48, 3.1)
        slope = decay * life * r.uniform(.88, 1.1)
        m = min(len(t), n(slope * 7.5))
        z = t[:m]
        out[:m] += amp * np.exp(-z / slope) * (
            np.sin(fx.TAU * f0 * z + r.uniform(-.5, .5)) +
            .42 * np.sin(fx.TAU * (f0 + pair) * z + r.uniform(-.5, .5)))
    return out * (-np.expm1(-t / attack)) * fx.settle(len(out) / SR)


def blade(r, f, decay):
    return modes(r, f, decay, [(1, -3, .65), (1.081, -6, .75), (2.58, 0, 1),
                                (3.13, -4, .76), (4.87, -3, .68), (6.7, -4, .4),
                                (8.1, -11, .25), (10.9, -18, .34)], .024)


def tooth(r, length, low, high, friction=1):
    """Gritting/scraping contact with a little resonance under the moving grit."""
    x = fx.rustle(r, length, high * .78, .69, 69, 4.5)
    y = fx.turb(r, length, lambda t, f: fx.peak(f, low * (1.6 - .7*t/length), .46), 512)
    y *= fx.ease(length, [(0, 0), (.12, 1), (.47, .59), (1, 0)]) * fx.wob(r, length, 42, 3)
    z = fx.hail(r, max(4, int(length * 84 * friction)), length, low*1.4, high, 5.8, .15)
    return mix((0, -3, x), (0, 0, y), (.004, -6, z))


def puff(r, length, base, peak_hz, at=.16):
    x = fx.turb(r, length, lambda t, f: fx.peak(f, base + (.97-t/length)*peak_hz, .95)
                + .23*fx.peak(f, peak_hz*2.5, 1.1), 512)
    return x*fx.ease(length, [(0, 0), (at, 1), (.57, .44), (1, 0)])*fx.wob(r, length, 33, 2.7)


def piston(r):
    return mix((0, 0, fx.knock(r, 210, 2700, .92)), (.014, -3, fx.plate(r, 580, 6800, .04, .35)),
               (.045, -11, fx.rustle(r, .07, 1700)))


def hoof(r, size=1):
    return mix((0, 0, fx.knock(r, 270/size, 2800, .8, .033)),
               (r.uniform(.009, .021), -3, fx.plate(r, 330/size, 3500, .044, .64, 24)),
               (.003, -2, fx.thud(r, 92/size, .052, 5)), (.028, -10, fx.hail(r, 7, .12, 780, 3800)))


def gallop(r, rate, beats):
    return mix(*[(i*rate + r.uniform(-.008, .008), level, hoof(r, r.uniform(.9, 1.35)))
                 for i, level in beats])


def wood(r):
    # A board on two ropes, with the long and cross-grain modes excited separately.
    return mix((0, 0, modes(r, 173, .136, [(1, 0, 1), (1.54, -7, .85), (2.67, -2, .54),
                                                (5.32, -7, .47), (8.81, -8, .26), (12.7, -13, .11)])),
               (0, -3, fx.knock(r, 225, 4600, .73, .052)),
               (.003, -4, fx.thud(r, 81, .064, 6)), (.001, -7, fx.crack(r, 2100, .3, .005, 3, .011)),
               (.023, -14, fx.creak(r, .19, [(0, 59), (1, 12)], fx.body(r, 265, 1900, 13, .05, .012))))


# A short physical detail follows the original material body. These are selected
# independently, so six dry attacks times four tails give 24 pairs per material.
@cue('fleck_water', -28)
def wet_rope(r):
    drops = fx.bubbles(r, fx.when(r, 47, .29, 1.1), .52, 1.8)
    return mix((0, 0, fx.knock(r, 170, 2900, 1, .037, True)),
               (.003, -3, tooth(r, .133, 380, 3150)), (.03, -6, drops),
               (.073, -4, fx.slosh(r, .26, 53, .45, 2.8, 1700, spray=0)))


@cue('fleck_ash', -28)
def charcoal(r):
    return mix((0, 0, fx.crack(r, 2630, .32, .0037, 7, .044)),
               (.008, -3, puff(r, .36, 1750, 3550)), (.08, -5, fx.hail(r, 75, .36, 1820, 7800)))


@cue('fleck_gold', -29)
def coins(r):
    return mix(*[(i*.043, -2.5*i, mix((0, 0, fx.skitter(r, 5, 1340, 5950, .06, 12, .12)),
                       (.001, -1, blade(r, r.uniform(580, 820), .052)))) for i in range(4)])


@cue('fleck_bronze', -28)
def bronze(r):
    return mix((0, 0, blade(r, r.uniform(233, 311), .18)), (.003, -4, fx.plate(r, 520, 9100, .14, .3)),
               (.041, -11, fx.chain(r, [0, .018, .047], [1, .8, .4], 1.08)))


@cue('fleck_glass', -30)
def splinters(r):
    return mix((0, 0, modes(r, r.uniform(1520, 1840), .097,
                                 [(1, -5, .8), (1.27, 0, .9), (1.665, -6, 1), (3.44, -11, .69)])),
               (.009, -2, fx.hail(r, 45, .25, 2730, 8900, 18, .11)),
               (.135, -5, fx.skitter(r, 7, 1720, 6600, .06, 17, .15)))


@cue('fleck_marble', -27)
def chips(r):
    return mix((0, 0, fx.stone(r, 145, 1800, .88, .03)), (.006, -3, tooth(r, .184, 730, 4700)),
               (r.uniform(.05, .088), -4, fx.skitter(r, 7, 580, 2490, .086, 7, .4)),
               (.16, -7, fx.hail(r, 26, .34, 2200, 8500)))


@cue('fleck_flesh', -28)
def leather(r):
    return mix((0, 0, fx.smack(r, 2.6)), (.007, -2, fx.rustle(r, .153, 1480, .83, 64)),
               (.052, -6, fx.plate(r, 470, 4200, .042, .4, 12)))


@cue('spear_edge', -28, 5)
def spear(r):
    return mix((0, -1, fx.knock(r, 215, 2650, 1.1)), (.003, 0, blade(r, r.uniform(510, 630), .083)),
               (.007, -4, tooth(r, .108, 880, 4500)), (.026, -8, fx.knock(r, 171, 1300, 1.3)))


@cue('arrow_wood', -29, 5)
def shaft(r):
    out = fx.knock(r, 330, 3180, .83)
    t = clock(.148)
    wobble = 1 + .8 * np.sin(fx.TAU*(r.uniform(31, 43)*t-27*t*t))
    return mix((0, 0, out), (.008, -2, tooth(r, .065, 920, 3600)),
               (.013, -3, fx.swish(r, .148, 980, 1620, 820, .22)*wobble))


@cue('bow_horn', -28, 5)
def bow(r):
    # A hard horn belly and vibrating silk after release. Three partials glide down.
    t = clock(.16)
    z = r.uniform(184, 222)*t + 1.9*(1-np.exp(-t*36))
    string = sum(np.sin(fx.TAU*m*z)*np.exp(-t*(15+7*m))/m**.65 for m in (1, 2, 3, 5, 8, 12))
    return mix((0, -2, fx.crack(r, 2900, .16, .003, 3, .012)), (.002, 0, string),
               (.015, -3, fx.swish(r, .16, 930, 3240, 1510, .15)), (.04, -9, fx.rustle(r, .085, 5550)))


@cue('staff_wick', -28)
def lamp(r):
    return mix((0, 0, puff(r, .24, 970, 2100)), (.004, -2, fx.hail(r, 32, .205, 2330, 7750)),
               (.036, -5, fx.bowl(r, 4*D, .117, 3)))


@cue('axe_arc', -25, 5)
def axe_arc(r):
    return mix((0, 0, fx.swish(r, .335, 109, 437, 87, .3, .63, -4)),
               (.013, -4, fx.swish(r, .27, 410, 1670, 680, .34, .38)),
               (.017, -9, fx.creak(r, .092, [(0, 41), (1, 26)], fx.body(r, 330, 2400, 14))),
               (.115, -8, fx.rustle(r, .21, 1110)))


@cue('axe_edge', -24, 5)
def axe_edge(r):
    return mix((0, 0, fx.knock(r, 134, 2800, .86, .048)), (.006, -3, fx.crack(r, 1190, .225, .009, 8, .042)),
               (.009, -5, blade(r, r.uniform(225, 277), .087)), (.03, -6, tooth(r, .155, 345, 2430)),
               (.085, -9, fx.hail(r, 11, .134, 520, 2300, 3.5)))


@cue('oath_brace', -23, 3)
def brace(r):
    return mix((0, -6, fx.rustle(r, .18, 970)), (.041, -3, fx.chain(r, [0, .017, .032, .077], [1, .5, .71, .5])),
               (.115, 0, fx.plate(r, 150, 3500, .091, .71)), (.12, -5, fx.thud(r, 61, .075)),
               (.128, -6, fx.bowl(r, D, .34, 4, .5)))


@cue('shipbreaker', -21, 3, 12)
def keel(r):
    return mix((0, 0, axe_edge(r)), (.002, -2, fx.thud(r, 56, .091)), (.003, -3, fx.stone(r, 145, 3600, .8)),
               *[(t, -4 - i*2, mix((0, 0, chips(r)), (.005, -1, bronze(r)), (.017, -4, puff(r, .53, 89, 490))))
                 for i, t in enumerate([.013, .096, .198])])


@cue('sabre_arc', -26, 6)
def sabre_arc(r):
    return mix((0, 0, fx.swish(r, .169, 380, 2390, 540, .35, .43, -8)),
               (.021, -5, fx.swish(r, .12, 1380, 4620, 2450, .31, .24)),
               (.059, -9, blade(r, r.uniform(570, 735), .063)))


@cue('sabre_edge', -26, 6)
def sabre_edge(r):
    return mix((0, -2, fx.crack(r, 2630, .19, .0045, 4, .015)),
               (.002, 0, blade(r, r.uniform(540, 686), .098)), (.003, -2, tooth(r, .121, 1380, 5530)))


@cue('mirror_guard', -24, 4, 11)
def mirror(r):
    return mix((0, 0, fx.plate(r, 300, 7200, .081, .38)), (.005, -4, blade(r, D*3, .176)),
               (.014, -5, splinters(r)), (.087, -10, fx.bowl(r, D*4, .151, 5, .52)))


@cue('mace_arc', -26)
def mace_arc(r):
    return mix((0, 0, fx.swish(r, .235, 192, 540, 105, .32, low=-6)),
               (.024, -8, fx.chain(r, [0, .015, .073, .115], [1, .42, .8, .44], .67)),
               (.075, -9, fx.bell(r, D*3, .097, 1.3, .79)))


@cue('mace_edge', -25, 5)
def mace(r):
    return mix((0, 0, fx.plate(r, 150, 6900, .075, .47)), (.004, -2, fx.bell(r, D*4, .127, .86, .78)),
               (.009, -4, fx.thud(r, 77, .065)), (.047, -11, fx.plate(r, 350, 5000, .054, .6)))


@cue('peal', -22, 4, 10)
def peal(r):
    return mix((0, 0, fx.bell(r, 4*D, .249, .73, .85)), (0, -1, fx.plate(r, 345, 5700, .076, .48)),
               (.006, -2, fx.bowl(r, 3*D, .218, 1.9, .47)), (.012, -5, fx.swish(r, .404, 105, 560, 170, .23)))


@cue('great_bell', -21, 4, 11)
def great(r):
    return mix((0, 0, fx.bell(r, D*3, .319, 1.14, .82)), (.002, -1, fx.plate(r, 248, 5900, .098, .7)),
               (.003, -3, fx.thud(r, 74, .061)), (.016, -5, fx.bell(r, D*4, .21, 1, .84)),
               (.028, -8, fx.swish(r, .36, 220, 1350, 532, .18, low=-4)))


@cue('vespers', -24, 3, 9)
def vespers(r):
    return mix(*[(i*.174, -1.5*i, fx.bowl(r, f*D, .36-.04*i, 4., .76)) for i, f in enumerate((3, 4, 5, 6))],
               (.03, -8, fx.swish(r, .632, 166, 1160, 220, .64, .64)))


@cue('valve', -34, 5, 5, 'foley')
def pump(r):
    return mix((0, 0, piston(r)), (.018, -3, puff(r, .169, 680, 2220)),
               (.08, -6, fx.creak(r, .102, [(0, 33), (1, 26)], fx.body(r, 560, 3020, 14))))


@cue('siphon', -24, 5)
def lance(r):
    return mix((0, 0, piston(r)), (.013, -2, fx.swish(r, .289, 132, 672, 176, .21, low=-5)),
               (.017, -4, puff(r, .31, 980, 3190)), (.035, -6, fx.hail(r, 56, .27, 1870, 5100)),
               (.036, -5, fx.thud(r, 94, .074, 9)))


@cue('wildfire', -27, 2, 9, 'combat', loop=True)
def wildfire(r):
    # Two pumps overlap. Circular synthesis permits uninterrupted sustained fire.
    sec = 1.6
    fuel = fx.steady(r, sec, lambda f: fx.peak(f, 270, 1.1) + .26*fx.peak(f, 1720, .77))
    heat = fx.steady(r, sec, lambda f: fx.peak(f, 4300, .76))
    pulses = (1 + .26*np.sin(fx.TAU*5*clock(sec)) + .13*np.sin(fx.TAU*10*clock(sec)))
    spit = fx.shards(r, r.uniform(0, sec, 184), r.uniform(.05, 1, 184)**2, 470, 4520, 5, canvas=n(sec))
    return mix((0, 0, fuel * pulses*fx.wob(r, sec, 28, 2)), (0, -8, heat * fx.wob(r, sec, 39, 3)),
               (0, -7, spit))


@cue('brine', -24)
def brine(r):
    return mix((0, -2, piston(r)), (.025, 0, fx.slosh(r, .63, 186, .46, 3.4, 1650, spray=1)),
               (.029, -3, fx.swish(r, .43, 380, 2020, 490, .24)))


@cue('steam', -23)
def steam(r):
    return mix((0, 0, fx.crack(r, 1760, .22, .005, 6, .031)),
               (.005, -3, fx.thud(r, 87, .056)), (.011, -3, puff(r, .64, 1220, 3900, .055)),
               (.024, -6, fx.slosh(r, .53, 95, .31, 1.8, 1780, spray=1)))


@cue('flame_pot', -22)
def pot(r):
    return mix((0, 0, fx.stone(r, 310, 5280, .69, .018)), (.002, -1, fx.thud(r, 72, .071)),
               (.021, -4, fx.hail(r, 143, .49, 510, 4570, 4.4)), (.049, -3, puff(r, .564, 179, 980)),
               (.126, -5, fx.skitter(r, 6, 440, 2300, .072, 6)))


# Material-only calls. The early gestures stay well inside the earliest
# wind-up. No pitched cry for any member of the host, even the chariot's scream.
@cue('warn_moth', -25, 5, 10, 'creature')
def wings(r):
    return mix(*[(i*.062, g, mix((0, -3, fx.hail(r, 18, .04, 2850, 7600, 17, .15)),
                                  (.004, 0, fx.swish(r, .093, 840, 2870, 910, .3, .64))))
                 for i, g in enumerate([-3, -5, -2, -4, 0])],
               (0, -9, fx.bowl(r, 4*D, .107, 6, .3)))


@cue('rise_moth', -27, 3, 6, 'creature')
def rise_moth(r):
    return mix((0, -2, splinters(r)[::-1]), (.031, -1, puff(r, .534, 1240, 2160)),
               (.171, 0, wings(r)))


@cue('lamp_drink', -26, 3, 9, 'creature')
def drink(r):
    return mix((0, 0, fx.swish(r, .59, 125, 2600, 290, .7)),
               (.05, -5, splinters(r)[:n(.37)][::-1]),
               (.351, -6, fx.bowl(r, D*2, .17, 2.3)), (.404, -1, puff(r, .183, 1020, 3500)))


def marble_drag(r, sec):
    return mix((0, 0, tooth(r, sec, 173, 1520, 2)), (.008, -4, fx.creak(r, sec,
               [(0, 18), (.42, 55), (1, 17)], fx.body(r, 112, 2180, 31, .017, .035), .5, 1.6)),
               (.033, -8, fx.hail(r, 42, sec*.84, 950, 3750, 7, .4)))


@cue('warn_mourner', -24, 4, 10, 'creature')
def mourner(r):
    return mix((0, 0, fx.stone(r, 130, 2900, .53, .023)), (.031, -2, marble_drag(r, .385)),
               (.193, -5, fx.bubbles(r, [0, .007, .022], .85, 2.5)), (.318, -3, chips(r)))


@cue('rise_mourner', -26, 3, 6, 'creature')
def rise_mourner(r):
    return mix((0, -2, fx.slosh(r, .415, 69, .62, 5.5, 730)), (.081, 0, marble_drag(r, .51)),
               (.415, -3, fx.stone(r, 140, 1930, 1.2, .032)))


@cue('lament', -23, 4, 9, 'creature')
def lament(r):
    return mix((0, 0, fx.crack(r, 890, .44, .012, 10, .05)), (.012, -1, fx.thud(r, 62, .095)),
               (.027, -4, chips(r)), (.052, -4, marble_drag(r, .486)),
               (.054, -6, fx.slosh(r, .415, 57, .64, 5.5, 790)))


def marble_chord(r, f, life=.285):
    return modes(r, f, life, [(1, -1, 1), (2.08, 0, .69), (4.28, -5, .5), (6.59, -12, .32),
                              (9.99, -14, .29), (11.8, -14, .18)], .008)


@cue('warn_empress', -23, 4, 11, 'creature')
def empress(r):
    return mix((0, -4, marble_drag(r, .34)),
               *[(i*.125, -3+i, marble_chord(r, D*k, .216)) for i, k in enumerate([2.667, 2.5, 2])],
               (.279, -5, coins(r)))


@cue('porphyry', -20, 3, 12, 'creature')
def throne(r):
    return mix((0, 0, fx.stone(r, 132, 1900, .92, .042)), (.002, -2, fx.thud(r, 57, .125)),
               (.02, -2, marble_drag(r, .918)), (.17, -5, fx.hail(r, 91, .759, 180, 970, 5, .8)),
               (.23, -4, empress(r)), (.45, -5, marble_chord(r, D, .51)), (.63, -5, coins(r)))


@cue('column_fall', -21, 4, 10)
def column(r):
    return mix((0, 0, fx.stone(r, 115, 2800, .75, .052)), (.006, -2, fx.thud(r, 52, .118)),
               (.025, -3, fx.crack(r, 1320, .46, .01, 11, .105)), (.083, -5, chips(r)),
               (.12, -3, fx.skitter(r, 6, 148, 760, .142, 9, .75)), (.194, -6, marble_drag(r, .392)))


@cue('vein', -23, 4, 10)
def vein(r):
    return mix((0, -1, fx.crack(r, 2340, .18, .006, 15, .082)), (.018, 0, coins(r)),
               (.027, -3, fx.swish(r, .396, 230, 1770, 379, .27)), (.052, -5, chips(r)))


@cue('warn_quadriga', -23, 4, 11, 'creature')
def horses(r):
    return mix((0, 0, gallop(r, .117, [(0, 0), (.67, -3), (2.12, -2), (2.83, 0)])),
               (.043, -4, fx.chain(r, fx.when(r, 19, .389, 1.1), 1, 1.47)),
               (.12, -6, fx.plate(r, 261, 5280, .136, .51)))


@cue('chariot', -21, 4, 11, 'creature')
def chariot(r):
    rhythm = [(0, 0), (.62, -2), (1.62, -5), (2, -1), (3.35, -1), (3.88, -4), (4.6, -5),
              (5.2, -1), (6.45, -2), (6.92, -4), (7.6, -5), (8.1, 0)]
    return mix((0, 0, gallop(r, .102, rhythm)), (.048, -6, gallop(r, .103, rhythm)),
               (.12, -6, tooth(r, .865, 375, 4360, 2)),
               (.17, -4, fx.swish(r, .877, 120, 497, 130, .61, .77, -3)),
               (.214, -4, fx.chain(r, fx.when(r, 46, .669, 1.04), 1, 1.17)))


@cue('hoof', -32, 6, 5, 'step')
def hoofstep(r):
    return mix((0, 0, hoof(r, 1.12)), (.078, -5, hoof(r, .94)))


@cue('axle', -22, 4, 11, 'creature')
def axle(r):
    # Jam a spinning blade against the rim. Resonances rise in friction.
    sec = .698
    sweep = fx.turb(r, sec, lambda t, f:
        fx.peak(f, 490 + 540*t, .08) + .68*fx.peak(f, 1140+1250*t, .11)
        + .28*fx.peak(f, 3600, .68))
    sweep *= fx.wob(r, sec, 30, 3)*fx.ease(sec, [(0, 0), (.08, .6), (.49, 1), (1, 0)])
    return mix((0, 0, fx.plate(r, 175, 5590, .14, .52)), (.027, -5, tooth(r, .543, 910, 4980, 2)),
               (.02, -4, sweep), (.058, -7, blade(r, D*2, .31)))


@cue('wreck', -20, 3, 12, 'creature')
def wreck(r):
    return mix((0, 0, column(r)), (.012, -2, fx.plate(r, 115, 7100, .24, .74)),
               (.049, -3, fx.chain(r, fx.when(r, 34, .66, 1.3), 1, 2)),
               (.126, -4, bronze(r)), (.216, -6, fx.skitter(r, 8, 228, 1790, .145, 8)))


@cue('warn_echo', -24, 5, 11, 'creature')
def echo(r):
    # The warning sucks *towards* the attack. The action uses the copied kit.
    return mix((0, -2, splinters(r)[:n(.355)][::-1]), (.004, -4, fx.stone(r, 426, 4250, .38)),
               (.007, 0, fx.swish(r, .476, 230, 1470, 320, .75, .57, -5)),
               (.332, -3, fx.bowl(r, D*3, .105, 4.2, 1)))


@cue('looking_glass', -21, 3, 12, 'creature')
def looking_glass(r):
    return mix((0, -2, fx.slosh(r, .65, 137, .41, 3.92, 790)[::-1]), (0, -1, echo(r)),
               (.203, -4, fx.bell(r, D, .234, 3.2)[::-1]), (.42, -1, fx.thud(r, 60, .093)),
               (.455, -5, splinters(r)), (.61, -4, splinters(r)[::-1]), (.95, -3, fx.bowl(r, D, .432, 4)))


@cue('danger', -27, 4, 14, 'creature')
def unguardable(r):
    # A pair of short, dry strokes reads through both a choir and a splash.
    return mix((0, -2, fx.knock(r, 579, 4100, .56, .036)), (.079, 0, fx.knock(r, 362, 3190, .68, .034)),
               (.076, -5, fx.plate(r, 610, 5800, .056, .41)))


@cue('miss', -33, 5, 5, 'foley')
def recovery(r):
    return mix((0, 0, fx.rustle(r, .206, 1280)), (.056, -1, fx.creak(r, .091,
                [(0, 55), (1, 19)], fx.body(r, 250, 1980, 18, .05, .015), .45, 1.15)),
               (.086, -4, fx.knock(r, 246, 1890, 1.8, .012)))


@cue('critical', -27, 4, 11)
def critical(r):
    return mix((0, 0, blade(r, D*4, .174)), (.002, -4, fx.crack(r, 3360, .17, .004, 3, .009)),
               (.033, -4, fx.bowl(r, D*5, .126, 2, .3)))


@cue('vault', -36, 5, 3, 'ambient')
def vault(r):
    # Suspension settling high above the floor. Only a few links turn at once.
    return mix((0, -1, fx.chain(r, [0, .034, .086], [1, .7, .38], .54)),
               (.123, -4, fx.creak(r, .36, [(0, 27), (1, 8)], fx.body(r, 315, 2710, 13), .39)),
               (.14, 0, fx.bowl(r, D*r.choice([1.5, 2, 3]), .76, 7, .32)))


@cue('tide', -32, 4, 4, 'ambient')
def tide(r):
    return mix((0, -2, fx.swish(r, 1.44, 146, 428, 106, .37, .85, -3)),
               (.194, -2, fx.slosh(r, 1.27, 240, .54, 5.8, 1170, spray=0)),
               (.61, -3, fx.bubbles(r, fx.when(r, 57, .967, 1.03), .91, 4.6)))


@cue('embers_high', -36, 4, 3, 'ambient')
def peristyle(r):
    return mix((0, -3, puff(r, 1.17, 350, 1830, .39)), (.122, 0, fx.hail(r, 107, 1.185, 730, 7400, 3, .18, 1.07)),
               (.53, -6, fx.plate(r, 317, 6400, .143, .87)))


@cue('narthex_work', -38, 4, 3, 'ambient')
def narthex(r):
    return mix((0, -4, fx.rustle(r, .437, 940)), (.112, -2, fx.knock(r, 245, 2700, 1.35)),
               (.166, 0, coins(r)), (.482, -3, fx.knock(r, 285, 2400, 1.54)))
