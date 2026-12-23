"""A felt hood on a small pendant, the breath caught underneath it and a moving wick.

All performances are dry. The room and bearing belong to the listener. Each
transition is its own strike. None of the warnings contains a later contact.
"""
import numpy as np

from forge import D, SR, clock, cue, fx, mix, modes, n


def trim(x, seconds):
    y = x[:n(seconds)]
    return y*fx.settle(len(y)/SR)


def veil(r, duration, lo, hi, attack=.026, fall=.41, grit=.8):
    """Changing aperture of a fold in the charred coat."""
    def colour(t, f):
        u = np.minimum(1, t/duration)
        base = lo*(hi/lo)**u
        return fx.peak(f, base, .49) + .32*grit*fx.peak(f, 3.73*base, .64)

    t = clock(duration)
    wave = fx.turb(r, duration, colour, 512)
    return (wave*(-np.expm1(-t/attack))*np.exp(-t/(duration*fall))
            *fx.wob(r,duration,23,2.1)*fx.settle(duration))


def breath(r, duration, upward=True):
    """Breath between the wick and cowl, with a soft high edge."""
    drift = r.uniform(.97, 1.04)
    def colour(t, f):
        u = np.clip((t/duration-.14)/.62,0,1)
        u = .5-.5*np.cos(np.pi*u)
        if not upward:
            u = 1-u
        return (.84*fx.peak(f, (490+110*u)*drift, .76)
                + .26*fx.peak(f, (1340+450*u)*drift, .38)
                + .19*fx.peak(f, (2930+680*u)*drift, .32)
                + .08*fx.peak(f, (5450-550*u)*drift, .41)*np.exp(-t/.137))

    t = clock(duration)
    wave = fx.turb(r,duration,colour,1024)
    return (wave*(-np.expm1(-t/.057))*np.exp(-t/(duration*.53))
            *fx.wob(r,duration,13,1.81)*fx.settle(duration))


def reed(r, hz, duration, bend=0, soft=.032):
    """An air column with an unsteady lower lip and a breath of overblow."""
    t = clock(duration)
    attack = -np.expm1(-t/soft)
    gate = attack*np.exp(-t/(duration*.53))*fx.settle(duration)
    wind = fx.wob(r,duration,5.5,1.6)
    pitch = (1-.026*np.exp(-t/.031)+.0015*np.sin(fx.TAU*4.85*t)
             + .0016*(wind-1)+bend*(t/duration)**1.31)
    phase = np.cumsum(pitch)*(fx.TAU*hz/SR)
    tone = np.sin(phase)+.146*np.sin(2*phase+.31)+.12*np.sin(3*phase-.15)*np.exp(-t/.13)
    hiss = fx.turb(r,duration,lambda u,f: fx.peak(f,hz*2.3,.68),512)
    return (tone*wind+fx.lv(hiss,-13))*gate


def wick(r, hz, span=.092):
    """Tiny flutter from a frayed edge. Stop it on the felt."""
    return trim(mix((0,0,fx.crack(r,hz,.55,.0037,6,.019)),
                    (.007,-1,veil(r,span,hz*.84,hz*.4,.008,.3))),span)


def hood(r, hz, seconds, hand):
    """The iron lip hums only until it has seated around the flame."""
    ring = modes(r,hz,.141,[(1,0,1),(1.49,-13,.77),(2.078,-5,.7),(2.91,-9,.56),
                            (4.27,-8,.45),(5.88,-18,.39),(8.4,-21,.34)],.004,.002)
    t = clock(seconds)
    clamp = np.exp(-np.maximum(0,t-hand)/.018)
    return ring[:len(t)]*clamp*fx.settle(seconds)


@cue('name_snuff',-20.8,3,15,'creature')
def shut(r):
    # Impact, short paired modes, then the abrupt lock and collapse of air.
    lock = r.uniform(.093,.112)
    return trim(mix((0,0,hood(r,D*1.5,.33,lock)),(.002,-5,fx.thud(r,114,.034,6)),
                    (.01,-6,veil(r,.19,720,230,.015,.36)),
                    (lock,-7,wick(r,1740)),(lock,-8,breath(r,.241,False))),.38)


@cue('name_fall',-23.6,2,12,'creature')
def fall(r):
    return trim(mix((0,-8,wick(r,2460)),(.006,-4,breath(r,.70,False)),
                    (.037,0,reed(r,4*D,.67,-.21,.069))),.745)


@cue('name_catch',-21.1,3,15,'creature')
def catch(r):
    return trim(mix((0,-6,wick(r,2550)),(.004,-7,breath(r,.32)),
                    (.012,0,reed(r,3*D,.139,.013,.012)),
                    (.109,-1,reed(r,4*D,.246,.005,.016))),.36)


@cue('name_drop',-22.1,2,13,'creature')
def drop(r):
    return trim(mix((0,-5,breath(r,.33,False)),(.001,0,reed(r,3*D,.265,-.31,.012)),
                    (.186,-6,wick(r,970)),(.197,-7,fx.thud(r,119,.026,9))),.36)


@cue('name_home',-20.4,2,15,'creature')
def home(r):
    # Complete the rising fourth. No cymbal, toll or new hymn on the return.
    return trim(mix((0,-6,wick(r,1760)),(.006,-8,breath(r,.64)),
                    (.011,-2,reed(r,D*3,.257,.002,.017)),
                    (.153,0,reed(r,D*4,.72,.004)),
                    (.174,-6,reed(r,D*6,.508,-.002,.051)),
                    (.203,-13,veil(r,.654,510,1820,.048,.47,.52))),.91)


@cue('name_lost',-23.5,2,12,'creature')
def lost(r):
    x = veil(r,.46,205,1610,.023,.29,.39)[::-1]
    return trim(mix((0,-2,x),(.021,0,breath(r,.435,False)),
                    (.274,-2,reed(r,D,.219,-.19,.021))),.49)


@cue('name_lamp',-24.1,2,12,'creature')
def lamp(r):
    # The carrier can distinguish the destination from the little loose feet.
    return trim(mix((0,-3,breath(r,.55)),(.027,0,reed(r,4*D,.52,.019,.042)),
                    (.097,-16,veil(r,.36,1600,2450,.023,.57,.42))),.55)


@cue('name_step',-29.1,2,10,'creature')
def spark(r):
    return trim(mix((0,-10,wick(r,1950)),(.008,-5,veil(r,.24,620,1050,.02,.34)),
                    (.013,0,reed(r,D*2,.18,-.012,.017))),.28)

def cane(r, f, decay):
    return modes(r, f, decay, [(1,-1,1),(2.54,0,.61),(4.95,-7,.54),
                               (7.99,-11,.49),(12.6,-18,.34)],.014,.0007)


def char(r, seconds, scale=1.):
    """Drag linen through ash. The corners shed in uneven clusters."""
    wave = veil(r,seconds,800*scale,341*scale,.017,.37,.77)
    for at in r.uniform(0,seconds*.73,r.integers(4,9)):
        fx.drop(wave,at,fx.lv(wick(r,r.uniform(970,1820)*scale,.055),-18))
    return wave*fx.settle(seconds)


@cue('keeper_sole',-28.2,3,7,'step')
def sole(r):
    return trim(mix((0,0,fx.thud(r,89,.041,12)),(.006,-3,char(r,.31,.72)),
                    (.028,-7,cane(r,151,.031))),.35)


@cue('keeper_light',-22.8,3,9)
def small(r):
    return trim(mix((0,-1,cane(r,187,.036)),(.007,0,char(r,.211,1.46)),
                    (.023,-4,fx.thud(r,151,.025,8))),.24)


@cue('keeper_heavy',-20.4,3,10)
def heavy(r):
    return trim(mix((0,0,fx.thud(r,86,.049,6)),(.003,-4,cane(r,132,.057)),
                    (.018,-3,char(r,.34)),(.047,-7,wick(r,1230))),.37)


@cue('keeper_open',-23.2,1,11,'creature')
def slit(r):
    return trim(mix((0,-2,veil(r,.94,160,1720,.165,.78)),
                    (.158,-3,char(r,.711,.7)),(.317,-2,char(r,.604,1.24)),
                    (.164,-4,reed(r,D,.89,.013,.091)),(.61,-6,breath(r,.476))),1.1)


@cue('keeper_fall',-22.3,2,12,'creature')
def end(r):
    # Keep this shorter than one pulse of the Dawn phrase.
    return trim(mix((0,0,char(r,.39)),(.03,-3,veil(r,.47,524,129)),
                    (.09,-1,cane(r,97,.059)),(.17,0,fx.thud(r,69,.066,12)),
                    (.209,-5,breath(r,.322,False))),.56)


@cue('warn_keeper_sweep',-22.6,2,13,'creature')
def sweep_tell(r):
    # A low haft is gathered in one hand then the other.
    return trim(mix((0,-1,cane(r,146,.067)),(.011,0,veil(r,.417,280,720,.062,.71)),
                    (.159,-3,cane(r,219,.062)),(.19,-5,char(r,.31))),.56)


@cue('warn_keeper_tamp',-21.5,2,14,'creature')
def tamp_tell(r):
    # Three pinched, rising catches stand apart from a pair of parry taps.
    layers = [(.03,-5,veil(r,.512,490,2090,.076,.61))]
    for i, (at,hz) in enumerate(((0,333),(.103,416),(.178,554))):
        layers.extend([(at,-4+i*2,hood(r,hz,.31,.076)),
                       (at+.009,-6,wick(r,hz*4.2,.078))])
    return trim(mix(*layers),.55)


@cue('warn_keeper_oil',-22.9,2,13,'creature')
def oil_tell(r):
    # One ladle tipped. Actual drops are released by the host later.
    return trim(mix((0,-2,cane(r,194,.062)),(.017,-1,veil(r,.455,186,620,.07,.6)),
                    (.02,0,fx.slosh(r,.487,59,1.7,5.2,672,1.7,spray=-15)),
                    (.143,-6,reed(r,3*D,.325,-.056))),.53)


@cue('warn_keeper_loss',-21.9,2,14,'creature')
def loss_tell(r):
    return trim(mix((0,0,hood(r,D,.37,.185)),(.054,-7,char(r,.586,.74)),
                    (.243,0,reed(r,1.5*D,.487,-.117,.044)),
                    (.261,-4,veil(r,.453,225,1030,.05,.37))),.75)


@cue('keeper_sweep',-21.6,2,12,'combat')
def sweep(r):
    # The hood's air leads the shaft. Its moving position is sampled in game.
    return trim(mix((0,0,veil(r,.387,180,678,.145,.54)),
                    (.067,-6,reed(r,D*.82,.298,.34,.062)),
                    (.073,-3,veil(r,.305,1940,492,.079,.76)),
                    (.149,-5,wick(r,1090))),.39)


@cue('keeper_tamp',-20.4,3,13,'combat')
def tamp(r):
    return trim(mix((0,-3,cane(r,85,.051)),(.002,0,fx.thud(r,65,.071,3)),
                    (.008,-1,hood(r,169,.26,.059)),(.035,-4,char(r,.417)),
                    (.079,-5,veil(r,.35,713,127,.02,.3))),.48)


@cue('keeper_pour',-24.3,2,10,'combat')
def pour(r):
    # Tipped brass lip, then thick strands tearing apart under their own weight.
    brass = modes(r,r.uniform(136,151),.041,[(1,0,1),(1.89,-6,.85),(3.39,-6,.62),
                                           (5.18,-8,.51),(8.79,-10,.35),(13.21,-11,.28)],.008,.00051)
    t = clock(.17)
    drag = veil(r,.17,594,182,.007,.62,.69)
    tear = veil(r,.17,1820,397,.004,.44,.48)
    pressure = .47+.53*np.exp(-t/.048)
    for off in np.cumsum(r.uniform(.004,.022,11)):
        pressure += r.uniform(.4,1.6)*np.exp(-np.abs(t-off)/r.uniform(.001,.005))
    wet = np.tanh(3.1*drag*pressure)
    return trim(mix((0,-2,brass),(.001,-3,fx.thud(r,87,.032,4)),
                    (.001,0,wet),(.002,-3,tear*pressure)),.17)


@cue('keeper_oil',-22.6,3,12,'combat')
def oil(r):
    return trim(mix((0,-4,wick(r,1610)),(.002,0,fx.thud(r,98,.04,4)),
                    (.004,-3,fx.slosh(r,.16,55,1.3,4,830,spray=-9)),
                    (.024,-1,veil(r,.34,1300,480,.029,.38)),
                    (.055,-7,wick(r,2370,.142))),.38)


@cue('keeper_loss',-20.5,2,12,'combat')
def blow(r):
    return trim(mix((0,0,fx.thud(r,62,.12,8)),(0,-3,wick(r,1500)),
                    (.012,-1,veil(r,.537,239,1364,.054,.42)),
                    (.018,-4,reed(r,D,.41,-.19,.049)),
                    (.127,-3,char(r,.38,.9))),.58)
