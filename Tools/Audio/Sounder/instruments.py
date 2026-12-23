"""A black prow, paired ash sweeps, a shuttered glass eye and the pilot's pipe.

Everything is struck, drawn or blown at 48 kHz. The director places the
recordings and decides when water reaches the listener. No stereo spectacle
or second wave is printed into the dry effects.
"""
import numpy as np

from forge import SR, clock, cue, db, fx, mix, modes, n, orchestra as o, puff, tooth


def pipe(r, beats, pulse, bright=.5):
    """One breath across a sequence of (pitch, duration) fingerings.

    Use the same D ratios as the gallery. Let the embouchure sag into the last
    finger, and roughen only the breath at each change of fingering. The tiny
    unstable pitch at the attack settles before the bearings diverge.
    """
    length = sum(duration for _, duration in beats)*pulse
    t = clock(length)
    freq = np.full(len(t), o.hz(beats[0][0]))
    lips = np.ones_like(t)
    at = 0
    for i, (pitch, duration) in enumerate(beats):
        if i:
            width = min(duration*pulse*.3, .031)
            bend = np.clip((t-at)/width+.5, 0, 1)
            freq += (o.hz(pitch)-o.hz(beats[i-1][0]))*bend*bend*(3-2*bend)
            lips *= 1-.22*np.exp(-((t-at)/.014)**2)
        at += duration*pulse
    arch = np.interp(t, [0, .026, .066, length*.72, length], [-36, 7, 0, 0, -27])
    cents = arch + r.uniform(-2, 2) + np.minimum(1, t*2.8)*np.sin(
        fx.TAU*r.uniform(4.9, 5.3)*t+r.uniform(-1, 1))*8.1
    breath = fx.wob(r, length, 17, .29)
    phase = np.cumsum(freq*(2**(cents/1200))*(.986+.014*breath))*(fx.TAU/SR)
    colour = np.sin(phase)+(.18+.17*bright)*np.sin(2*phase+.08)
    colour += (.24+.19*bright)*np.sin(3*phase+.27)+.105*np.sin(4*phase+.31)
    colour += .09*bright*np.sin(5*phase+.48)+.052*bright*np.sin(7*phase+.59)
    air = fx.turb(r, length, lambda u,f: fx.peak(f,1220+430*bright,.59)+
                  .45*fx.peak(f,2910+330*bright,.42), 512)
    attack = min(.084, .045/length)
    env = fx.ease(length, [(0,0),(attack, .94),(.36,1),(.81,.85),(.94,.53),(1,0)])
    return ((air*(.29+.61*np.exp(-t/.035)) + colour*env)*lips*breath)*env


def thwart(r, note='D3', force=1):
    """The long ash blade flexes in the pin. A buried low knock through the hull."""
    pitch = o.hz(note)*r.uniform(.98, 1.02)
    timber = modes(r,pitch,.127,[(1,0,1),(2.67,-5,.67),(5.21,-8,.46),(8.54,-8,.31),
                                  (12.66,-14,.20),(17.2,-19,.18)],.024,.0017)
    pin = fx.knock(r,240,2400,.84/force,.047,True)
    return mix((0,0,pin),(.002,-1,timber),(.009,-6,fx.thud(r,pitch*.64,.073,8)))


def haul(r, seconds=.408):
    strain = fx.creak(r,seconds,[(0,9),(.38,20),(.85,45),(1,18)],
                      fx.body(r,135,2070,19,.016,.029),.24,1.36)
    return mix((0,0,strain),(.008,-6,tooth(r,seconds,340,1650,.55)),
               (.015,-7,fx.rustle(r,seconds,720,.56,27,3.4)))


def blade(r, seconds=.47, lift=False):
    """Catch under the surface, then separated rivulets on the blade's return."""
    water = fx.slosh(r,seconds,int(330*seconds),1.4,7.6,539,1.3,2,.39)
    drip = fx.bubbles(r, fx.when(r,int(136*seconds),seconds,.82 if lift else 1.3),.78,3.4)
    if lift:
        return mix((0,0,water[::-1]),(seconds*.55,-6,drip),(.018,-8,haul(r,seconds*.63)))
    return mix((0,0,water),(.023,-6,drip),(.001,-4,fx.thud(r,73,.061)))


def shutter(r, pitch='A4', force=1):
    """Two brass leaves with a short amber lens resonance between the pins."""
    ring = modes(r,o.hz(pitch),.15,[(1,-2,1),(1.62,0,.57),(2.47,-3,.6),
                                    (3.95,-7,.43),(5.16,-10,.32),(7.24,-16,.22)],
                 .003,.0008)
    return mix((0,-1,fx.plate(r,340,5220,.043,.57/force,33,1.6)),
               (.002,0,ring),(.021,-5,fx.knock(r,493,4210,.54,.022)))


def flag(r):
    return mix((0,0,fx.rustle(r,.174,2620,.82,35,4)),
               (.021,-4,fx.crack(r,1420,.4,.006,4,.019)),
               (.13,-5,fx.rustle(r,.122,1720,.69,41,3.2)))


def whistle(r, notes):
    """Three tongued notes on a bone whistle. Each finger is set in the
    gap before the next breath. Only a little air carries across the gaps."""
    sec = .437
    hiss = fx.turb(r, sec, lambda t, f: fx.peak(f, 1820, .66)
                   +.56*fx.peak(f, 3780, .39), 512)*fx.wob(r, sec, 25, 1.5)
    out = fx.lv(hiss, -22)*fx.ease(sec, [(0, 0), (.024, 1), (.91, .62), (1, 0)])
    for note, at, length, level in zip(notes, (0, .101, .204), (.085, .087, .231), (-1, 0, -.4)):
        t = clock(length)
        hz = o.hz(note)*r.uniform(.999, 1.001)
        phi = fx.TAU*hz*t+r.uniform(0, fx.TAU)
        # A round, stopped note with a short puff at the labium.
        air = fx.turb(r, length, lambda u, f: fx.peak(f, 2.7*hz, .25)
                      +.52*fx.peak(f, 6.1*hz, .39), 512)
        tone = np.sin(phi)+.108*np.sin(2*phi+.38)+.049*np.sin(3*phi-.31)+.022*np.sin(4*phi)
        env = fx.ease(length, [(0, 0), (min(.2, .013/length), 1), (.72, .87), (1, 0)])
        note_air = fx.lv(air, -14)*(1+2.1*np.exp(-t/.012))
        fx.drop(out, at, db(level)*env*(tone*fx.wob(r, length, 15, .39)+note_air))
    return out


def feather(r, port):
    # Leave the ceremonial pipe in the score and on the prow. The signal
    # uses three separate fingerings, each at a fixed pitch.
    notes = ('A4','C5','D5') if port else ('A4','G4','F#4')
    pin = fx.knock(r,355,4170,.67,.047)
    x = modes(r,o.hz('A3'),.053,[(1,0,1),(2.65,-2,.71),(4.91,-9,.43),(8.37,-13,.35)])
    return mix((0,0,pin),(.001,-1,x),(.012,-5,flag(r)),
               (.024,-2,whistle(r,notes)),(.29,-10,haul(r,.236)))


@cue('warn_sounder_port', -22.4, 4, 14, 'creature')
def port(r):
    return feather(r,True)


@cue('warn_sounder_starboard', -22.4, 4, 14, 'creature')
def starboard(r):
    return feather(r,False)


@cue('warn_sounder_breaker', -23, 4, 12, 'creature')
def brace(r):
    # The unguardable code has the first 150 ms to itself.
    return mix((0,-14,fx.thud(r,57,.083,11)),
               (.153,0,haul(r,.62)),(.161,-1,thwart(r,'D2',1.19)),
               (.224,-4,blade(r,.55,True)),(.382,-3,puff(r,.56,128,437,.52)))


@cue('warn_sounder_scull', -22.7, 4, 12, 'creature')
def cross(r):
    return mix((0,0,haul(r,.59)),(.006,-2,thwart(r,'C3')),
               (.018,-3,fx.swish(r,.61,190,1230,233,.67,.58,-6)),
               (.27,-6,fx.rustle(r,.495,1260,.63,17,3.6)))


@cue('sounder_bite', -21.4, 6, 11)
def catch(r):
    # Broad wooden contact is always at the actual wet blade, even if the
    # hull or the fighter has moved during the presentation interval.
    return mix((0,0,thwart(r,'D3',1.28)),(.002,-2,fx.crack(r,1320,.41,.008,8,.032)),
               (.008,-1,blade(r,.372)),(.023,-5,fx.slosh(r,.307,101,.76,3.61,1360,spray=1)))


@cue('sounder_drive', -25, 4, 9)
def drive(r):
    return mix((0,0,haul(r,.317)),(.004,-2,fx.thud(r,92,.051,5)),
               (.017,-5,fx.knock(r,160,2520,1.8,.067,True)))


@cue('sounder_breaker', -20.4, 4, 11)
def breaker(r):
    return mix((0,0,fx.thud(r,53,.142,8,0)),(.012,-1,thwart(r,'A2',1.3)),
               (.031,-3,fx.slosh(r,.73,332,1.9,8.4,487,spray=3)),
               (.055,-3,puff(r,.46,196,1130,.36)),(.14,-6,haul(r,.259)))


@cue('sounder_scull', -23.6, 4, 10)
def sweep(r):
    return mix((0,-2,haul(r,.317)),(.009,0,fx.swish(r,.477,180,941,93,.48,.71,-4)),
               (.051,-4,fx.slosh(r,.364,91,.69,4.35,1730,spray=2)))


@cue('sounder_plant', -26.5, 4, 9, 'foley')
def pin(r):
    # The oars sink into the paving after the final draw. Leave the long
    # recovery free of new calls, clocks and victory chords.
    return mix((0,-2,fx.stone(r,146,1640,1.4,.058)),(.003,0,thwart(r,'A2',.83)),
               (.044,-6,fx.bubbles(r,fx.when(r,37,.212,.84),1.4,6.2)))


def overlap(x, seconds=.166):
    k = n(seconds)
    u = np.linspace(0,np.pi/2,k)
    x[-k:] = x[-k:]*np.cos(u)+x[:k]*np.sin(u)
    return x[k:]


def flow(r, duration, hz, small, large):
    # Draw from the middle of a stationary stream. Non-periodic water at
    # the end is blended into the lead before the circular mastering pass.
    seconds = duration+.75
    x = fx.turb(r,seconds,lambda t,f: fx.peak(f,hz,.87)+.25*fx.peak(f,hz*2.9,.81))
    x *= fx.wob(r,seconds,6,1.78)*fx.wob(r,seconds,38,1.29)
    drops = fx.bubbles(r,np.sort(r.uniform(0,seconds,int(seconds*365))),small,large)
    return overlap(mix((0,0,x),(0,-4,drops))[n(.208):n(.208+duration+.166)])


@cue('sounder_wake', -25.9, 4, 8, 'combat', True)
def wash(r):
    return flow(r,1.39,421,1.4,7.1)


@cue('sounder_foam', -29.8, 4, 7, 'combat', True)
def foam(r):
    return flow(r,1.13,1390,.68,3.7)


@cue('sounder_keel', -32, 3, 5, 'foley', True)
def keel(r):
    return flow(r,1.49,206,2.6,9.2)


@cue('sounder_shell_light', -22.9, 6, 9)
def glint(r):
    return mix((0,0,shutter(r,'A4')), (.003,-3,thwart(r,'C3',.83)),
               (.013,-6,fx.bubbles(r,fx.when(r,23,.177),.74,3.8)))


@cue('sounder_shell_heavy', -19.8, 5, 10)
def hull(r):
    return mix((0,0,fx.plate(r,140,4870,.08,.81,53,1.8)),(.003,-2,shutter(r,'D4',1.34)),
               (.009,-3,thwart(r,'D3',1.2)),(.026,-5,blade(r,.269)))


@cue('sounder_shiver', -29, 4)
def shiver(r):
    return mix((0,0,fx.plate(r,720,7110,.054,.42,21,1.25)),
               (.036,-4,fx.hail(r,26,.216,890,4200,6,.19)))


@cue('sounder_rise', -21.2, 3, 12, 'creature')
def launch(r):
    return mix((0,0,blade(r,.628,True)),(.032,-4,haul(r,.55)),
               (.315,-4,thwart(r,'D2')),(.53,-3,shutter(r,'D4')),
               (.643,-4,pipe(r,[('A3',1.5),('G3',.5),('F#3',2),('Eb3',1),('D3',2)],.144,.18)),
               (.685,-3,blade(r,.728)))


@cue('sounder_phase', -22.2, 3, 12, 'creature')
def storm(r):
    return mix((0,0,shutter(r,'Eb4',1.14)),(.003,-3,fx.thud(r,69,.09)),
               (.052,-4,haul(r,.439)),(.127,-3,blade(r,.51,True)),
               (.324,-6,fx.chain(r,[.01,.033,.079,.103],[1,.71,.5,.3],1.43)))


@cue('sounder_sink', -20.8, 3, 12, 'creature')
def settle(r):
    return mix((0,0,hull(r)),(.048,-5,fx.crack(r,930,.58,.013,19,.098)),
               (.056,-4,haul(r,.407)),(.195,-2,fx.thud(r,51,.147,10)),
               (.263,0,blade(r,.821)),(.415,-4,thwart(r,'D2',.72)),
               (.489,-6,fx.slosh(r,1.32,331,1.41,10.1,340,spray=-1)),
               (.863,-8,fx.bubbles(r,fx.when(r,83,.973),2.31,7.15)))
