"""Additional performances on the original instruments, in the score's tuning.
These all run on the original bar grid, including the asymmetric boss metre.
"""
from functools import lru_cache

import numpy as np
from scipy import signal
import soundfile as sf

from forge import (fx, orchestra as o, LIBRARY, rng, SR, n, clock,
                   wood, hoof, blade, marble_chord, gallop)
from movements import answer


def at_rate(x, rate, source=SR):
    return signal.resample_poly(x, rate, source, axis=0)


def cantus(r, notes, scale, drift):
    """A single breath. Glottal pulses through two changing sets of formants.
    notes is a list of (pitch, seconds). No speech or sung text."""
    length = sum(d for _, d in notes)
    t = np.arange(o.n(length+.36))/o.SR
    attack = min(.36*length, r.uniform(.16, .28))
    env = o.smooth([(0, 0), (attack, .77), (.46*length, 1), (.88*length, .75),
                    (length+.33, 0)], t)
    pitch, at = [], 0
    for note, d in notes:
        pitch += [(at+.07, o.hz(note)), (at+d-.079, o.hz(note))]
        at += d
    f = o.smooth(pitch, t)
    breath = np.interp(t, np.arange(0, length+1, .07), r.normal(0, 1, len(np.arange(0, length+1, .07))))
    vib = 10*np.sin(fx.TAU*r.uniform(4.8, 5.7)*t+.5*breath)*np.minimum(1, t/.68)
    cents = drift + 2.6*breath + vib - 63*np.exp(-t/.069) - 36*np.maximum(0, t-length)
    phase = (np.cumsum(f*2**(cents/1200))/o.SR) % 1
    # Shaped open and closed parts of one cycle, followed by aspiration.
    source = np.where(phase < .46, 1-np.cos(np.pi*phase/.46),
                      2*np.cos(np.pi*.5*np.clip((phase-.46)/.163, 0, 1)))
    glottis = np.diff(source, prepend=0)*o.SR/f
    glottis += r.normal(size=len(t))*(.17+.51*(1-env))*(.55+.35*source)
    def mouth(peaks):
        y = np.zeros_like(t)
        for center, width, gain in peaks:
            b, a = signal.iirpeak(center*scale, center/width, fs=o.SR)
            y += gain*signal.lfilter(b, a, glottis)
        return y
    closed = mouth([(351, 83, 1), (812, 98, .47), (2437, 170, .19), (2960, 205, .1)])
    opened = mouth([(702, 99, 1), (1106, 107, .64), (2511, 175, .27), (3110, 220, .14)])
    vowel = o.smooth([(0, 0), (.29*length, r.uniform(.59, .91)), (.75*length, .52),
                      (length+.3, .07)], t)
    x = (closed*(1-vowel) + opened*vowel + .29*(source-.6))*env*(1+.034*breath)
    return x / max(.05, np.std(x))


def lamp(index, seven=False):
    """Twelve separate singers. 1 is alone on the first Watch, the last
    desks are a far antiphon. The lamp mask can mute each independently."""
    o.rng = r = rng('apse' if seven else 'lamp', index)
    bar, form = (o.B7, o.BFORM) if seven else (o.BAR, o.FORM)
    line = o.Bus(bar * len(form))
    desk = (1, 2, 3, 1, 4, 2, 1, 3, 2, 4, 3, 1)[index]
    scale = r.uniform(.95, 1.035) if desk <= 2 else r.uniform(1.07, 1.18)
    drift = r.normal(0, 3.6)
    for b, bars, chord in o.runs(form):
        # Leave spaces for breathing and exchange between the two galleries.
        if index and (b + index * 3) % 8 in (1, 4, 5):
            continue
        start = b*bar + r.uniform(-.105, .135) + (.25 if index % 2 else 0)
        length = bars*bar - r.uniform(.24, .54)
        pitch = o.CHORDS[chord][desk]
        if seven:
            # In seven the sides answer across the gallery on beats 1, 4
            # and 6. Sing within the boss chords, including the Bb inversion.
            side = index % 3
            start += (0, 3, 5)[side]*o.E8
            chord_tones = o.CHORDS[chord]
            if not side:
                notes = [(pitch, 2.61*o.E8), (chord_tones[2 if desk == 1 else 3], 1.64*o.E8)]
            elif side == 1:
                notes = [(pitch, 2.92*o.E8)]
            else:
                notes = [(pitch, 1.58*o.E8)]
            if bars >= 2:
                shift = (0, 3, 5)[side]
                pickup = (b+1)*bar + shift*o.E8 + r.uniform(-.057, .078)
                response = [(chord_tones[3 if desk == 2 else 2], o.E8*(2.4 if side<2 else 1.5))]
                line.add(pickup, cantus(r, response, scale, drift), .71)
        elif not index and chord == 'D' and bars > 1:
            # A solo fifth walks down in shorter articulated notes.
            notes = [('D4', 1.3*o.BEAT), ('A3', 1.3*o.BEAT), ('Bb3', .54*o.BEAT),
                     ('A3', 1.35*o.BEAT), ('D4', 1.37*o.BEAT)]
        elif length > 3:
            notes = [(pitch, 1.58), (o.CHORDS[chord][2 if desk != 2 else 3], 1.32)]
        else:
            notes = [(o.CHORDS[chord][3] if index == 0 else pitch, length)]
        line.add(start, cantus(r, notes, scale, drift))
    line.shape(o.eq(110, 4100)).through(o.hall(3.38, .033, 71 + index, 3300), .63, .32).warm(.62)
    return signal.resample(line.x.mean(1), round(bar*len(form)*16000))


def boss(name):
    """One quiet answering part in 3+2+2 against the existing boss ensemble."""
    o.rng = r = rng(name, 0)
    out = o.Bus(o.B7 * len(o.BFORM))
    # Reuse physical objects within this 48 kHz performance.
    def add(t, x, level, pan):
        out.add(t, fx.lv(x, level), 1, pan)

    if name == 'warden':
        chains = [fx.chain(r, fx.when(r, 8, .126), 1, 2.2) for _ in range(5)]
        bow = [fx.bowl(r, fx.D*k, .67, 9) for k in (1., .75, 2/3, .8889, 1.067)]
        for i, chord in enumerate(o.BFORM):
            t = i*o.B7
            if i % 2 == 0:
                add(t, bow[list(o.CHORDS).index(chord)], -8, -.35)
            for k in ([0, 3, 5] if i % 4 == 3 else [3, 5]):
                add(t+k*o.E8+r.uniform(-.012, .012), chains[(i+k) % 5], -2-k*.76, .28 if k == 3 else -.44)
    elif name == 'empress':
        for i, chord in enumerate(o.BFORM):
            t = i*o.B7
            triad = [o.CHORDS[chord][k] for k in (4, 3, 2)]
            for k, (beat, note) in enumerate(zip([0, 3, 5], triad)):
                if i % 4 == 2 and k == 0:
                    continue
                add(t + beat*o.E8, marble_chord(r, o.hz(note), .4), -5 - k*1.7, [-.57, .57, 0][k])
                if i % 4 == 1:
                    out.add(t+beat*o.E8+.03, o.pluck(note, .45, 1.7, 'kanun'), .85, .44 - .31*k)
    elif name == 'quadriga':
        hooves = [hoof(r, r.uniform(.98, 1.28)) for _ in range(6)]
        metal = [blade(r, r.uniform(186, 253), .125) for _ in range(4)]
        for i in range(len(o.BFORM)):
            t = i*o.B7
            for k in ([0, .75, 1.5, 2, 3, 3.5, 5, 5.75, 6.5] if i % 4 > 1 else [0, .75, 2, 3, 5]):
                add(t + k*o.E8+r.uniform(-.011, .011), hooves[int(r.integers(6))],
                    -4 if k in [0, 3, 5] else -10, -.36 if k < 3 else .36)
            if i % 2 == 1:
                add(t + 5*o.E8, metal[i//2 % 4], -7, .19)
    elif name == 'echo':
        for i, chord in enumerate(o.BFORM):
            t = i*o.B7
            low, high = (o.CHORDS[chord][k] for k in (2, 3))
            if i % 4 == 2:
                continue
            # A pair folds into the downbeat and answers in the other ear.
            for k, pitch in enumerate((high, low)):
                x = o.pluck(pitch, .54 + k*.15, 1.12, 'kanun')
                x[:30] *= np.linspace(0, 1, 30)
                at = t + (3 if k else 0)*o.E8
                out.add(at-len(x)/o.SR, x[::-1], .85, .69 if k else -.69)
                out.add(at, x, .72, -.52 if k else .52)
            add(t, blade(r, o.hz(low), .31), -10, -.12)
    else:
        raise ValueError(name)
    out.shape(o.eq(90, 6400, [(260, -2.5, .5)])).through(o.hall(2.5, .023, 91, 3900), .66, .44)
    out.glue(1.5).warm(.72)
    out.x *= fx.amp(-25-o.lufs(out.x, SR))
    return out.mix(answer(name)).x


def swift(r, pitch, duration):
    """A little uneven cluster of whistles crossing overhead."""
    t = clock(duration)
    bend = r.uniform(18, 35)
    curve = fx.ease(duration, [(0, .69), (.15, 1), (.54, .83), (.76, 1.03), (1, .76)])
    freq = pitch*(curve + .032*np.sin(fx.TAU*bend*t) + .009*r.normal(size=len(t)))
    phase = np.cumsum(freq)*fx.TAU/SR
    x = np.sin(phase)+.16*np.sin(2*phase+.21)+.085*np.sin(3*phase)
    air = fx.hp(fx.lp(r.normal(size=len(t)), 6400), 1400)
    return (x+.41*air)*fx.ease(duration, [(0, 0), (.18, 1), (.57, .33), (.76, .55), (1, 0)])


@lru_cache(maxsize=2)
def room(name):
    ir, sr = sf.read(LIBRARY / 'sfx' / f'room_{name}.ogg')
    assert sr == SR and ir.shape[1] == 2
    return ir / np.sqrt((ir**2).sum(0).mean())


def wake():
    """A hanging beam, cut to true silence. Warm morning air, the first
    shutters, swifts, a cart on cobbles and hammers answering across the water.
    The original orchestral response is a separate, music-controlled layer."""
    r = rng('morning', 0)
    sec = 12.6
    out = np.zeros((n(sec), 2))
    field = np.zeros_like(out)

    def place(at, x, level, pan, wet=.3):
        amp = np.array([np.sqrt(.5*(1-pan)), np.sqrt(.5*(1+pan))])
        dry = fx.lv(x, level)
        i = n(at)
        count = min(len(dry), len(out)-i)
        out[i:i+count] += dry[:count, None]*amp
        field[i:i+count] += dry[:count, None]*wet * (.4+.6*amp)

    place(0, wood(r), -10, -.05, .17)
    place(.008, fx.knock(r, 203, 3900, 1.15, .06), -14, .14, .25)
    # A much smaller return off the far wall.
    place(.131, fx.lp(wood(r), 1260), -25, .57, .18)
    for c in range(2):
        reflection = signal.fftconvolve(field[:n(.84), c], room('nave')[:, c])
        out[:len(reflection), c] += reflection
    out[n(.73):n(1.17)] *= np.cos(np.linspace(0, np.pi/2, n(1.17)-n(.73)))[:, None]**2
    out[n(1.17):] = 0
    field.fill(0)

    # Broad, gently moving morning air, loose canvas and distant water.
    for pan in (-.85, .8):
        wind = fx.turb(r, 9.76, lambda t, f: fx.peak(f, 338 + 91*np.sin(.8*t), 1.3)
                       + .16*fx.peak(f, 2790, 1.05), 2048)
        wind *= fx.wob(r, 9.76, .86, 2.)*fx.ease(9.76, [(0, 0), (.16, 1), (.65, .93), (1, 0)])
        place(2.24, wind, -33, pan, .13)
    for t, p in ((2.52, -.57), (4.21, -.65), (7.56, .67)):
        place(t, fx.slosh(r, 1.91, 383, .68, 3.91, 860, spray=4), -36, p, .23)
    place(2.68, fx.creak(r, .67, [(0, 16), (.62, 48), (1, 19)], fx.body(r, 266, 2120, 24, .027, .05),
                         .41, 1.63), -32, .42, .38)
    place(3.36, fx.knock(r, 215, 1790, 1.13), -26, .41, .36)
    place(3.44, fx.knock(r, 241, 1650, 1.29), -31, .39, .36)
    for at, f, side in [(2.56, 2720, -.59), (3.64, 3460, .62), (4.39, 2820, -.43), (7.64, 3070, .31), (9.11, 2830, .04)]:
        for i in range(r.integers(2, 5)):
            x = swift(r, f*r.uniform(.87, 1.09), r.uniform(.077, .181))
            place(at+i*.197, x, r.uniform(-39, -32), side+i*.055, .21)
    place(3.75, fx.rustle(r, .79, 1160, .86, 14, 3), -34, .71, .26)
    for i in range(11):
        pan = -.7 + i*.115
        t = 4.72 + i*.344
        beat = gallop(r, .155, [(0, 0), (.59, -3)])
        place(t, fx.lp(beat, 1680), -32 - abs(i-5)*1.1, pan, .36)
        if i % 2 == 0:
            place(t+.04, fx.chain(r, [0, .058, .067], [1, .7, .47], 1.21), -39, pan, .31)
    for i, t in enumerate([5.41, 6.18, 7.06, 8.43, 8.97]):
        place(t, blade(r, 321+r.uniform(-8, 8), .164), -33-i*.6, .74, .44)
        place(t+.003, fx.knock(r, 262, 2650, .74), -35, .74, .44)
    for i, (t, k) in enumerate([(3.22, 2), (5.39, 3), (6.82, 2), (8.89, 4)]):
        place(t, fx.lp(fx.bell(r, fx.D*k, 1.18, 6, 1.21), 3250), -29-i*.88, -.54+.35*i, .63)
    for c in range(2):
        out[:, c] += signal.fftconvolve(field[:, c], room('narthex')[:, c])[:len(out)]
    out = signal.sosfilt(signal.butter(2, 43, fs=SR, btype='highpass', output='sos'), out, axis=0)
    out[-n(1.85):] *= np.cos(np.linspace(0, np.pi/2, n(1.85)))[:, None]**2
    out[n(1.2):n(2.22)] = 0
    return out
