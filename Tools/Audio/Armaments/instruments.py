"""The adze, the arbalest and the book. Dry performances at 48 kHz.

The instrument for each take is built from the same set of resonant parts,
excited differently by motion, blocking and impact. The listener positions,
cloth, hit accents and room come from the game.
"""
import numpy as np

from forge import SR, clock, cue, db, fx, mix, modes, n, orchestra as o, puff, tooth


def shaft(r, hz=141, grip=1):
    # Transverse modes of the ash handle ring under the iron ferrule. Two
    # hands choke the first bend. A blow near the butt adds a higher knock.
    wood = modes(r, hz, .068/grip, [(1, -1, .56), (2.741, 0, 1),
                 (5.35, -4, .66), (8.86, -9, .4), (13.2, -13, .31)], .019)
    return mix((0, 0, wood), (.002, -2, fx.knock(r, 166, 3110, .71*grip, .032)))


def poll(r, life=.096):
    # Narrow pick and wide adze vibrate on either side of the eye. Leaving
    # a hollow band above the low iron lets the universal parry cut through.
    return modes(r, o.hz('D3'), life, [(1, -1, .83), (1.47, -3, .53),
                 (3.85, 0, 1), (4.04, -5, .85), (7.44, -3, .71),
                 (11.1, -12, .32), (18.7, -15, .35)], .012, .00069)


@cue('mattock_arc', -25.2, 4, 9)
def across(r):
    # The sharp tooth whistles across the broader wake of the flat. The
    # crest is ~105 ms from the start, so it can lead even a charged blow.
    t = clock(.242)
    v = np.exp(-((t-.105)/.052)**2)
    air = fx.turb(r, .242, lambda u, f: fx.peak(f, 286+1080*np.exp(-((u-.111)/.063)**2), .23))
    whistle = air*v*fx.wob(r, .242, 43, 3)
    return mix((0, 0, fx.swish(r, .319, 84, 353, 72, .34, .74, -4)),
               (.004, -4, whistle), (.012, -10, fx.rustle(r, .14, 1570)),
               (.101, -11, poll(r, .057)))


@cue('mattock_toe', -24.6, 4, 10)
def tooth_hit(r):
    return mix((0, 0, poll(r)), (.001, -3, fx.crack(r, 931, .28, .006, 7, .019)),
               (.004, -2, shaft(r, 119)), (.015, -8, tooth(r, .131, 317, 2250)))


@cue('mattock_bed', -20.9, 3, 11)
def bed(r):
    # Face on paving. The slab speaks through its neighbours, then the chips
    # kick away in decreasing intervals. This also plays on an empty floor.
    crack = fx.crack(r, 1230, .33, .011, 13, .051)
    slab = modes(r, 76, .132, [(1, 0, 1), (1.69, -1, .66), (2.36, -3, .76),
                 (3.95, -3, .51), (6.25, -6, .31), (8.11, -12, .26)], .051, .001)
    return mix((0, -1, fx.stone(r, 178, 3400, .74, .041)),
               (.002, -2, crack), (.003, -1, poll(r, .116)), (.005, 0, slab),
               (.008, -2, fx.thud(r, 59, .098, 8, -9)),
               (.027, -7, fx.stone(r, 119, 1620, 1.7, .052)),
               (.044, -8, fx.hail(r, 45, .316, 610, 3530, 5.7, .39)),
               (.109, -7, fx.skitter(r, 7, 395, 1506, .084, 7.3, .63)))


@cue('mattock_haft', -24.9, 3, 10)
def haft(r):
    return mix((0, 0, shaft(r, 181, 1.25)), (.001, -3, fx.crack(r, 1570, .41, .006)),
               (.007, -7, poll(r, .042)), (.018, -6, fx.rustle(r, .14, 650)))


@cue('shoulder_drive', -24.1, 3, 9)
def drive(r):
    # Weight transfers to the other foot, the straps catch and the body
    # accelerates. No enemy reaction or simulated landing is baked in.
    return mix((0, -1, fx.smack(r, 4, 76, 687, .028)), (.002, -1, fx.thud(r, 82, .061, 9)),
               (.006, -3, fx.rustle(r, .239, 1430, .8, 42, 3.1)),
               (.014, -6, fx.chain(r, [.001, .022, .073, .118], [1, .72, .56, .38], 1.29)),
               (.019, 0, fx.swish(r, .31, 128, 647, 131, .41, .68, -5)),
               (.127, -4, fx.thud(r, 69, .054, 7)))


def tiller(r, life=.044):
    return modes(r, 238, life, [(1, -2, .88), (1.91, 0, 1), (3.51, -3, .77),
                 (6.24, -7, .51), (9.3, -13, .27)], .026, .00068)


def prod(r, hz, duration=.164):
    """A thick served string. Two stiff halves check against the stops.

    Partial spacing opens with stiffness. The load comes off the string
    over its first three oscillations and its centre hits the padded stock.
    """
    t = clock(duration)
    cycles = hz*t+hz*.0054*(1-np.exp(-t/.013))
    z = np.zeros_like(t)
    for h in range(1, 18):
        f = h*np.sqrt(1+.00079*h*h)
        bend = np.sin(np.pi*h*r.uniform(.17, .25))
        z += bend*h**-.67*np.sin(fx.TAU*f*cycles)*np.exp(-t*(16+2.9*h))
    return z*(-np.expm1(-t/.0008))*fx.settle(duration)


@cue('bolt_throw', -23.4, 5, 11)
def launch(r):
    hz = r.uniform(285, 307)
    t = clock(.144)
    vane = fx.swish(r, .144, 1720, 5280, 760, .175, .37, -16)
    vane *= 1+.51*np.sin(fx.TAU*(91*t-172*t*t))
    return mix((0, -2, fx.crack(r, 2220, .12, .004, 4, .008)),
               (.002, -1, tiller(r)), (.002, 0, prod(r, hz)),
               (.0037, -1, prod(r, hz*.974)), (.009, -3, fx.knock(r, 135, 3910, .72, .032)),
               (.011, -3, vane), (.014, -4, fx.thud(r, 106, .041, 4)))


@cue('bolt_crank', -28.4, 3, 8, 'foley')
def crank(r):
    # Each tooth throws a pawl. Ratchet spacing closes as the lever moves,
    # then opens under load. The latch event is deliberately separate.
    clicks = []
    for i, at in enumerate([.011, .060, .094, .123, .149, .183, .224]):
        clicks.append((at+r.uniform(-.002, .002), -4+.63*i,
                       fx.plate(r, 640+58*i, 5300, .012, .35, 12, 1.2)))
    fibres = fx.creak(r, .232, [(0, 17), (.5, 47), (1, 28)],
                      fx.body(r, 204, 2450, 19, .018, .016), .22, .74)
    return mix((0, -1, fibres), (.002, -2, tooth(r, .229, 439, 2800)),
               (.008, -5, tiller(r, .03)), *clicks)


@cue('bolt_latch', -25.7, 4, 10, 'foley')
def seat(r):
    # Brass nut locks now. The new bolt runs down the groove and its nock
    # taps home 94 ms later, at two thirds of a normal 34-tick recovery.
    return mix((0, 0, fx.plate(r, 476, 5750, .033, .29, 28, 1.24)),
               (.001, -1, tiller(r, .032)), (.007, -4, fx.knock(r, 711, 4760, .32, .024)),
               (.024, -6, tooth(r, .069, 1080, 4460)), (.094, -2, fx.knock(r, 342, 4170, .51, .036)),
               (.103, -6, fx.plate(r, 914, 5120, .021, .36, 12)))


@cue('bolt_stock', -25.4, 3, 9)
def stock(r):
    return mix((0, 0, fx.knock(r, 146, 2260, 1.01, .052)), (.002, -2, tiller(r)),
               (.012, -6, fx.plate(r, 576, 3610, .026, .45, 18)),
               (.017, -6, fx.rustle(r, .108, 756)))


@cue('bolt_socket', -25.3, 3, 9)
def socket(r):
    # Short, stiff shaft oscillating in the target, the iron socket and a
    # final stuttering tick from the flights.
    flex = modes(r, 319, .054, [(1, -1, 1), (2.53, 0, .61),
                 (5.18, -3, .62), (8.19, -6, .49)], .048)
    return mix((0, 0, fx.knock(r, 198, 3440, .49, .03)), (.002, -3, flex),
               (.004, -4, fx.plate(r, 570, 4660, .041, .32, 21)),
               (.014, -6, fx.skitter(r, 6, 1209, 3510, .021, 4.5)))


def sheet(r, duration):
    """A curled page under a thumb. A moving fold sweeps down as the page
    opens, with fine fibres letting go along the fold, then a flat slap."""
    sec = duration
    curl = fx.turb(r, sec, lambda t, f:
                   fx.peak(f, 632+3130*(1-np.minimum(1, t/sec))**1.4, .52)
                   +.43*fx.peak(f, 6320-1440*np.minimum(1, t/sec), .49), 512)
    arc = fx.ease(sec, [(0, 0), (.078, .81), (.23, .27), (.51, .87),
                        (.62, 1), (.76, .44), (.91, .73), (1, 0)])
    fibres = fx.hail(r, int(337*sec), sec, 1470, 8510, 2.9, .136, 1.02, 1)
    tap = fx.turb(r, .057, lambda t, f: fx.peak(f, 720, .74)+.4*fx.peak(f, 3140, .83), 256)
    tap *= fx.ease(.057, [(0, 0), (.03, 1), (.29, .34), (1, 0)])
    return mix((0, 0, curl*arc*fx.wob(r, sec, 74, 3.1)), (0, -4, fibres[:n(sec)]*arc),
               (sec*.76, -1, tap), (sec*.8, -7, fx.knock(r, 374, 2700, 1.04, .012)))


def pane(r, f, life=.113):
    # A leaded glass leaf. A weak split mode sustains a flutter just above
    # the root, a thin ringing edge and a very fast, hard contact.
    return modes(r, f, life, [(1, 0, 1), (1.0097, -7, .92), (2.188, -4, .71),
                 (3.947, -7, .37), (6.31, -11, .24), (9.44, -16, .27)], .0016, .00096)


@cue('codex_turn', -27.9, 5, 8, 'foley')
def turn(r):
    sec = r.uniform(.149, .169)
    spine = fx.creak(r, sec*.56, [(0, 40), (1, 24)],
                     fx.body(r, 212, 1870, 14, .032, .012), .36, .77)
    return mix((0, 0, sheet(r, sec)), (.006, -7, spine),
               (sec*.81, -9, fx.rustle(r, .076, 4230, .55, 57, 2.6)))


@cue('codex_trace', -29.4, 2, 7, 'combat', True)
def trace(r):
    # A fingernail on the page's glass inlay, tiny cut-outs where it
    # crosses the leading. Every component closes on the same circle.
    sec = .836
    t = clock(sec)
    ink = fx.steady(r, sec, lambda f: fx.peak(f, 1250, .38)+.48*fx.peak(f, 3120, .62))
    ink *= fx.wob(r, sec, 58, 3.6)
    glass = np.zeros_like(t)
    for tone, level in [(o.hz('D5'), 0), (o.hz('A5'), -5), (o.hz('D6')*1.01, -8)]:
        breath = np.sin(fx.TAU*7*t/sec+r.uniform(0, 6))*.36
        glass += db(level)*np.sin(fx.TAU*round(tone*sec)*t/sec+breath)*fx.wob(r, sec, 11, 1.6)
    ridge = fx.shards(r, r.uniform(0, sec, 79), r.uniform(.24, 1, 79),
                      1260, 5150, 3.9, .21, n(sec))
    return mix((0, -4, ink), (0, 0, glass), (0, -7, ridge))*fx.wob(r, sec, 8, 2)


@cue('codex_cast', -24.5, 4, 10)
def cast(r):
    # The finger flicks away. A short glass scrape turns into two tones
    # already present in the rubbed inscription, a fifth and an overtone.
    return mix((0, -2, fx.crack(r, 2480, .155, .006, 5, .014)),
               (.002, -1, pane(r, o.hz('D5'), .091)),
               (.006, 0, fx.swish(r, .212, 1064, 3950, 566, .122, .48, -10)),
               (.019, -2, pane(r, o.hz('A5'), .078)), (.031, -5, sheet(r, .109)),
               (.074, -7, fx.hail(r, 27, .131, 2320, 8240, 7)))


@cue('codex_clasp', -24.6, 3, 10)
def clasp(r):
    return mix((0, 0, fx.knock(r, 148, 1864, 1.23, .041)),
               (.001, -4, fx.crack(r, 1410, .28, .008, 7, .018)),
               (.003, -3, pane(r, o.hz('D4'), .088)), (.009, -4, sheet(r, .094)),
               (.018, -5, fx.plate(r, 763, 4700, .033, .32, 24)))


@cue('codex_shatter', -24.7, 3, 10)
def shards(r):
    # A single fan for a whole return volley. A projectile embedding in
    # stone uses a much shorter decay, exposing only the first fracture.
    fan = [(i*.029, -1-i, pane(r, o.hz(note), .064)) for i, note in
           enumerate(['A5', 'D6', 'C6', 'F#5', 'D5'])]
    return mix((0, -1, fx.crack(r, 1780, .19, .01, 6, .016)),
               (.004, 0, fx.hail(r, 41, .263, 1140, 7660, 9.4)),
               (.023, -6, fx.swish(r, .208, 970, 2379, 340, .24)), *fan)


@cue('codex_mark', -24.9, 3, 10)
def gild(r):
    # The page on the floor has three ink strokes. The last rises and
    # clears the attack at 500 ms. The actual impact supplies the flame.
    strokes = []
    for i, (at, note) in enumerate([(0, 'D4'), (.184, 'A4'), (.333, 'D5')]):
        strokes.extend([(at, -4+2*i, pane(r, o.hz(note), .041)),
                        (at+.002, -3+i, tooth(r, .108, 515+244*i, 3160))])
    return mix((0, -1, sheet(r, .142)), (.114, -4, puff(r, .361, 309, 1690, .27)[::-1]), *strokes)


@cue('codex_ignite', -21.7, 3, 11)
def burn(r):
    # The binding snaps open over hot coals and ignites. A last lower
    # echo of the struck pane survives briefly through the paper flame.
    ash = fx.hail(r, 106, .543, 642, 6850, 3.4, .27, 1.03, 12)
    flame = puff(r, .643, 129, 997, .106)
    return mix((0, -1, clasp(r)), (.004, 0, fx.thud(r, 67, .085, 9)),
               (.01, -2, fx.crack(r, 1080, .54, .014, 17, .09)),
               (.017, 0, flame), (.036, -3, ash), (.059, -5, sheet(r, .207)),
               (.073, -3, pane(r, o.hz('A4'), .097)))
