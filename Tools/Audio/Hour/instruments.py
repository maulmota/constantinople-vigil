"""Eleven, then air. Bowed cobalt, two pallets and a tooth short of noon.

A tap excites two axes of a thin glass rim. A wet finger draws out the
fundamental. The brass escapement has a different, much shorter vocabulary.
Every collision and escapement cue starts on its own gameplay event.
"""
import numpy as np

from forge import SR, clock, cue, db, fx, mix, modes, n, orchestra as o


def glass(r, pitch, length=.34, bow=0.):
    """An imperfect circle. Paired flexural modes drift across the bow."""
    t = clock(length)
    hz = o.hz(pitch)
    force = -np.expm1(-t/(.0005+.069*bow))
    press = np.exp(-t/((.187+.45*bow)*length))*fx.settle(length)
    curve = 1 + .005*np.exp(-t/.024) + bow*.0023*np.sin(fx.TAU*4.26*t)
    phase = np.cumsum(curve)*(hz*fx.TAU/SR)
    split = r.uniform(1.24, 2.18)
    y = np.zeros_like(t)
    for mode, gain, decay in ((1,0,0), (2.006,-11,1), (2.73,-12,4.2),
                              (4.96,-14,6), (7.88,-19,11), (11.34,-27,20)):
        if mode*hz > 12300:
            break
        axis = phase*mode + r.uniform(-.16,.16)
        spread = split*mode**.58
        level = db(gain-decay*.6*bow)*np.exp(-t*decay/length)
        y += level*(np.sin(axis)+.44*np.sin(axis+fx.TAU*spread*t))
    rubbing = fx.turb(r,length,lambda u,f: fx.peak(f,hz*1.94,.33)+.19*fx.peak(f,3945,.49))
    rubbing *= fx.wob(r,length,19,3)*force*press
    return mix((0,0,y*force*press), (0,-31+12*bow,rubbing))


def leaf(r, pitch, life=.058):
    """Clamped brass tongue. The second mode leaves first."""
    return modes(r,o.hz(pitch),life,[(1,0,1),(2.017,-8,.71),(3.95,-8,.66),
                 (6.23,-4,.47),(8.45,-11,.44),(11.5,-16,.23)],.0025)


def pawl(r, upper):
    # Broad heel on one pallet, then the shorter and harder toe opposite it.
    pitch, low, high, give = ('A4',637,5270,.012) if upper else ('D4',368,3570,.022)
    return mix((0,-1,fx.knock(r,low,high,.52 if upper else .91,.015)),
               (.001,0,leaf(r,pitch,.027 if upper else .037)),
               (give,-6,fx.plate(r,low*.85,high,.013,.52,18)),
               (give+.004,-8,fx.thud(r,148 if upper else 111,.023,3)))


def teeth(r, seconds, count, back=False):
    """Accelerating release or the shudder of a stiff spring running down."""
    u = np.linspace(0,1,count)
    taps = [pawl(r, i) for i in (False,True)]
    return mix(*[(seconds*(p**1.54 if back else 1-(1-p)**1.62),
                  -13*p if back else -8*(1-p), taps[(i+int(back))%2])
                 for i,p in enumerate(u)])


def sign(r, pitch, length, bow=0.):
    return glass(r,pitch,length,bow)


def axle(r, life):
    """The hollow skirt transmits the weight of the shaft through the floor."""
    return modes(r,o.hz('D2'),life,[(1,-2,.87),(1.968,0,1),(3.126,-4,.83),
                 (4.08,-5,.68),(5.58,-8,.52),(8.26,-10,.41)],.008,.0038)


@cue('warn_hour_noon', -22.1, 3, 14, 'creature')
def noon(r):
    # Separate the city's two red strokes from the higher three-note invitation.
    # Its open fifth remains audible on small speakers without the bass spring.
    return mix((0,-5,fx.thud(r,114,.117,8)), (.006,-8,teeth(r,.13,4)),
               (.113,0,sign(r,'D5',.216,.29)), (.260,-2,sign(r,'Eb5',.194,.14)),
               (.374,-1,sign(r,'A5',.39,.48)), (.381,-5,leaf(r,'A4',.064)),
               (.263,-12,fx.swish(r,.43,356,1760,482,.61)))


@cue('hour_notch', -23.8, 4, 13, 'creature')
def notch(r):
    return mix((0,0,pawl(r,False)), (.012,-6,sign(r,'D5',.251,.18)),
               (.026,-7,leaf(r,'D3',.042)), (.009,-1,axle(r,.086)))


@cue('hour_first', -23.6, 4, 14, 'creature')
def first(r):
    return mix((0,0,pawl(r,False)), (.005,-5,sign(r,'F#5',.176)),
               (.029,-9,fx.knock(r,251,2123,.44,.027)))


@cue('hour_second', -23.1, 4, 14, 'creature')
def second(r):
    return mix((0,0,pawl(r,True)), (.005,-4,sign(r,'A5',.219)),
               (.016,-8,fx.stone(r,613,4411,.51,.014)))


@cue('hour_hold', -30.2, 2, 10, 'creature', True)
def hold(r):
    """A still dyad under the listener. No attack, cadence or ticking."""
    t = clock(.5)
    breath = fx.steady(r,.5,lambda f: fx.peak(f,878,.13)+.39*fx.peak(f,1752,.39))
    spun = np.sin(fx.TAU*588*t)+.22*np.sin(fx.TAU*586*t+.26)
    upper = np.sin(fx.TAU*882*t)+.27*np.sin(fx.TAU*884*t-.51)
    return mix((0,0,spun), (0,-4,upper), (0,-12,np.sin(fx.TAU*1178*t)),
               (0,-10,breath*fx.wob(r,.5,23,2.1)))


@cue('hour_flash', -20.6, 3, 14, 'creature')
def flash(r):
    return mix((0,-2,pawl(r,True)), (.004,0,leaf(r,'D3',.116)), (.015,-2,sign(r,'D6',.41)),
               (.027,-2,fx.plate(r,179,6430,.074,1.15)), (.003,-1,fx.thud(r,83,.093,5)),
               (.017,-6,fx.hail(r,42,.34,1800,6600,5)), (.02,-6,fx.swish(r,.49,401,3340,304,.16)))


@cue('hour_broken', -19.1, 3, 15, 'creature')
def broken(r):
    # Arrest the heavy axle. Then a little reversed train runs free. A sixth
    # descending to the tonic is the player's answer to the rising invitation.
    return mix((0,0,fx.knock(r,168,3750,1.2,.031)), (.005,-1,fx.thud(r,123,.078,4)),
               (.002,0,leaf(r,'D3',.054)), (.011,-4,fx.plate(r,356,3780,.027,1.14)),
               (.082,-2,teeth(r,.291,8,True)), (.091,-7,sign(r,'Bb5',.189)[::-1]),
               (.260,-5,sign(r,'A5',.19)), (.363,-3,sign(r,'D5',.476,.12)),
               (.366,-5,leaf(r,'D4',.084)), (.011,2,axle(r,.127)))


@cue('hour_close', -24, 2, 12, 'creature')
def close(r):
    # Edge-on at .80 seconds. Leave an actual breath before impact at 1.00.
    return mix((0,-5,teeth(r,.26,5)), (.027,-5,sign(r,'A4',.412,.54)),
               (.344,-4,sign(r,'Eb5',.274,.34)), (.414,-2,sign(r,'D5',.392,.68)[::-1]),
               (.095,-5,fx.swish(r,.737,234,1460,378,.69)), (.799,0,pawl(r,False)))


@cue('hour_reverse', -21.9, 2, 13, 'creature')
def reverse(r):
    # First a single drop, then decays running into their own onsets. The
    # opening three notes turn back through the rim, one octave wider.
    return mix((0,0,sign(r,'D6',.315)), (.005,-9,fx.stone(r,727,4520,.43,.011)),
               (.086,-8,leaf(r,'D5',.063)[::-1]), (.216,-5,sign(r,'Eb5',.325,.28)[::-1]),
               (.277,-8,teeth(r,.195,5,True)), (.428,-6,sign(r,'A4',.379,.43)[::-1]),
               (.621,-5,leaf(r,'D3',.051)[::-1]), (.77,-4,sign(r,'D4',.635,.72)),
               (.783,-10,fx.thud(r,120,.08,6)))


def wind(r, back):
    # A spring dragged against its case. Opening the long arm takes a single
    # slow turn. The second tell catches twice with the arm already extended.
    f = 292 if back else 173
    shell = fx.body(r,f,3500,29,.006,.024,2.5)
    slip = fx.creak(r,.34 if back else .51,[(0,13),(.57,41),(1,17)],shell)
    if back:
        return mix((0,0,pawl(r,True)), (.087,0,pawl(r,False)), (.099,-5,slip),
                   (.081,-4,glass(r,'A5',.169)), (.186,-5,glass(r,'D5',.323,.12)),
                   (.16,-5,leaf(r,'A3',.067)[::-1]), (.081,-4,axle(r,.075)))
    return mix((0,-1,pawl(r,False)), (.011,-5,slip), (.073,-4,leaf(r,'D3',.108)),
               (.226,-5,glass(r,'A4',.32,.16)), (.385,-8,glass(r,'D5',.39,.43)),
               (.405,-6,fx.plate(r,170,1901,.048,.86)))


@cue('warn_hour_sweep', -22.5, 4, 13, 'creature')
def outward(r):
    return wind(r,False)


@cue('warn_hour_return', -22.3, 4, 13, 'creature')
def inward(r):
    return wind(r,True)


@cue('warn_hour_sight', -22.8, 3, 13, 'creature')
def slit(r):
    # A narrow aperture opens at the end of the tracking interval.
    return mix((0,-1,fx.plate(r,513,4530,.056,.59)), (.013,-5,leaf(r,'A3',.052)),
               (.031,-3,glass(r,'F#5',.254,.71)[::-1]), (.299,0,pawl(r,True)),
               (.301,-3,glass(r,'F#5',.503,.31)), (.303,-7,glass(r,'F#6',.214,.1)))


@cue('hour_thrust', -21.4, 4, 12)
def thrust(r):
    return mix((0,0,leaf(r,'D4',.042)), (.004,-1,fx.plate(r,327,5950,.050,.48)),
               (.004,-3,glass(r,'F#6',.25)), (.011,-4,fx.hail(r,31,.176,1190,7530,4.3)),
               (0,-1,fx.swish(r,.245,785,3110,509,.21)), (.002,-1,fx.thud(r,122,.058,4)))


@cue('hour_throw', -24.1, 4, 11)
def throw(r):
    return mix((0,0,leaf(r,'A3',.047)), (.003,-1,fx.plate(r,185,3450,.029,.93)),
               (.002,-2,fx.thud(r,106,.056,5)), (.008,-7,fx.rustle(r,.15,621,.74,51,2)))


@cue('hour_needle', -24.1, 3, 12, 'combat', True)
def needle(r):
    """Wind through the pierced point and the brass arm singing behind it."""
    duration = .69
    wind = fx.steady(r,duration,lambda f: fx.peak(f,368,.84)+.46*fx.peak(f,1315,.64))
    blade = fx.steady(r,duration,lambda f: fx.peak(f,217,.049)+.82*fx.peak(f,543,.037)
                      +.72*fx.peak(f,1149,.033)+.62*fx.peak(f,1934,.04)+.34*fx.peak(f,3436,.062))
    rim = fx.steady(r,duration,lambda f: fx.peak(f,1473,.013)+.47*fx.peak(f,2937,.019))
    return mix((0,0,wind*fx.wob(r,duration,18,1.53)),
               (0,-2,blade*fx.wob(r,duration,26,1.24)), (0,-9,rim*fx.wob(r,duration,9,1.6)))


@cue('hour_stop', -23.5, 4, 10)
def stop(r):
    return mix((0,0,fx.plate(r,251,4300,.039,.57)), (.001,-2,pawl(r,True)),
               (.006,-3,axle(r,.052)), (.014,-7,glass(r,'A5',.185)))


def sole(r, high):
    return mix((0,0,fx.heel(r,2.6,83,1760,.043,2.6)), (.003,-4,fx.thud(r,105,.046,4)),
               (.029,-4,pawl(r,high)), (.034,-6,leaf(r,'A3' if high else 'D3',.046)),
               (.071,-10,fx.rustle(r,.141,503,.87,37,4)))


@cue('hour_heel', -29.5, 4, 6, 'step')
def heel(r):
    return sole(r,False)


@cue('hour_toe', -29.8, 4, 6, 'step')
def toe(r):
    return sole(r,True)


@cue('hour_light', -22.7, 5, 9)
def light(r):
    return mix((0,0,fx.plate(r,271,4730,.033,.57)), (.005,-2,leaf(r,'A3',.055)),
               (.009,-8,glass(r,r.choice(['D5','F#5','A5']),.178)),
               (.012,-8,fx.hail(r,13,.112,1030,5032,4.6)))


@cue('hour_heavy', -19.8, 5, 10)
def heavy(r):
    return mix((0,0,fx.plate(r,138,4907,.067,.91)), (.005,-1,axle(r,.088)),
               (.003,-2,leaf(r,'D3',.066)), (.021,-7,glass(r,r.choice(['A4','D5','F#5']),.256)),
               (.023,-9,fx.hail(r,28,.192,844,5830,5.5)))


@cue('hour_rise', -21.4, 2, 12, 'creature')
def rise(r):
    return mix((0,-3,axle(r,.148)), (.008,-1,teeth(r,.42,7)),
               (.161,-6,fx.swish(r,.749,160,825,596,.73)),
               (.3,-4,leaf(r,'D3',.104)), (.452,-3,glass(r,'D4',.63,.23)),
               (.757,-6,glass(r,'Eb4',.491,.32)), (.876,-4,glass(r,'A4',.751,.56)))


@cue('hour_fall', -20.2, 2, 12, 'creature')
def fall(r):
    # One last incomplete turn. The spring leaves the empty housing.
    return mix((0,-2,axle(r,.185)), (.015,-2,fx.plate(r,128,3961,.113,.86)),
               (.127,-6,teeth(r,.583,10,True)), (.247,-7,glass(r,'A4',.51,.21)),
               (.481,-4,fx.thud(r,83,.113,7)), (.491,-5,fx.hail(r,80,.787,862,6713,4.4)),
               (.587,-8,glass(r,'Eb4',.645,.24)), (.926,-9,leaf(r,'D3',.12)))
