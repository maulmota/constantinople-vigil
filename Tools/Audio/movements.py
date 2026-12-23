"""New 48 kHz variations composed against Vigil's D, Cm, Gm, Eb cycle.

The alternate lead replaces the principal theme for one complete circuit.
Upper notes yield at the end of each phrase for the warning and hit buses.
"""
import numpy as np

from forge import rng, orchestra as o, SR, fx

# Six four-bar phrases per movement. Ornament marks match the original lyra.
GALLERY = [
    'r:.5 D4:.5 F#4:.5 G4:.5 A4:1 D5:1 | C5:.5 Bb4:.5 A4:1 F#4:.5 G4:.5 A4:1 | G4:1 Eb4:1 C4:.5 D4:.5 Eb4:1 | F#4:1:m D4:2 r:1',
    'A3:1 D4:.5 Eb4:.5 F#4:1.5 A4:.5 | Bb4:1:m A4:.5 G4:1.5 D4:1 | Eb4:.5 G4:.5 Bb4:1 G4:1 Eb4:1 | F#4:1 A4:1 D4:2',
    'D5:1.5 C5:.5 Bb4:1 D5:1 | G4:1 A4:.5 Bb4:.5 D5:1.5 r:.5 | C5:1 G4:1 Eb4:.5 G4:.5 C5:1 | Bb4:2 A4:1 G4:1',
    'Bb4:1 G4:.5 Eb4:.5 G4:1 Bb4:1 | C5:1.5:m Bb4:.5 G4:1 Eb4:1 | D4:.5 F#4:.5 A4:1 G4:.5 F#4:.5 Eb4:1 | D4:3 r:1',
    'r:1 A4:.5 G4:.5 F#4:1 D4:1 | A3:.5 D4:.5 F#4:.5 G4:.5 A4:1 r:1 | D5:1 A4:.5 F#4:.5 G4:.5 A4:.5 Bb4:1 | A4:2 D4:1.5 r:.5',
    'Eb4:1 G4:.5 Bb4:.5 Eb5:1 D5:1 | C5:1.5 Bb4:.5 G4:1 C5:1 | D5:1.5:m Bb4:.5 A4:1 G4:1 | F#4:.5 Eb4:.5 D4:2 r:1',
]
HARBOUR = [
    'A4:2.5 G4:.5 F#4:.5 Eb4:.5 | D4:1.5 A3:.5 D4:1 r:1 | C4:1 G4:2 Eb4:1 | F#4:1.5 Eb4:.5 D4:2',
    'D4:.5 F#4:.5 G4:1 A4:2 | G4:1 D4:1 G4:.5 A4:.5 Bb4:1 | G4:1.5 Eb4:.5 Bb3:1 Eb4:1 | D4:2.5 r:1.5',
    'G3:1 D4:1.5 G4:.5 A4:.5 Bb4:.5 | D5:2 A4:1 G4:1 | C5:1.5 G4:.5 Eb4:1 C4:1 | D4:1 G4:2 r:1',
    'G4:1.5 Bb4:.5 Eb5:1 D5:1 | C5:2 Bb4:.5 G4:.5 Eb4:1 | A4:1.5:m G4:.5 F#4:1 Eb4:1 | D4:3 r:1',
    'D5:1 A4:2 F#4:1 | G4:.5 F#4:.5 Eb4:1 D4:1.5 r:.5 | A3:.5 D4:.5 F#4:1 A4:1 D5:1 | C5:1 Bb4:.5 A4:.5 F#4:2',
    'G4:.5 Bb4:.5 G4:1 Eb4:2 | C4:1 Eb4:1 G4:1 C5:1 | Bb4:2 A4:1 G4:1 | F#4:1 Eb4:1 D4:2',
]
COALS = [
    'D4:.5 A4:.5 D4:.5 A4:1 Bb4:.5 A4:1 | D5:1 F#4:.5 G4:.5 A4:1 r:1 | C5:.5 G4:.5 C5:.5 G4:1 Eb4:.5 C4:1 | D4:1 A3:.5 D4:.5 F#4:1 A4:1',
    'A4:1.5 D5:.5 A4:.5 F#4:.5 D4:1 | Bb3:.5 G4:.5 D4:.5 G4:1 A4:.5 Bb4:1 | Eb5:1 Bb4:1 G4:.5 Eb4:.5 Bb3:1 | D4:1 F#4:.5 G4:.5 A4:1 r:1',
    'Bb4:.5 D5:.5 A4:.5 D5:1 G4:.5 D5:1 | G4:1 D4:.5 G4:.5 A4:.5 Bb4:.5 D5:1 | C5:1 G4:.5 C5:.5 G4:1 Eb4:1 | D4:.5 G4:.5 Bb4:1 G4:1 r:1',
    'G4:.5 Eb5:.5 G4:.5 Eb5:1 D5:.5 Bb4:1 | C5:.5 G4:.5 Eb4:.5 G4:1 C5:.5 G4:1 | F#4:1 A4:.5 D5:.5 A4:1 F#4:1 | Eb4:.5 D4:1.5 r:2',
    'D4:1 A3:.5 D4:.5 A4:1 r:1 | D5:1 A4:.5 F#4:.5 D4:1 r:1 | F#4:.5 A4:.5 F#4:.5 A4:1 D5:.5 A4:1 | G4:1 F#4:1 Eb4:1 D4:1',
    'G4:1 Eb4:.5 G4:.5 Bb4:1 Eb5:1 | C5:1 G4:.5 C5:.5 Eb5:1 C5:1 | D5:1.5 Bb4:.5 G4:1 A4:1 | F#4:.5 Eb4:.5 D4:2.5 r:.5',
]
THEMES = {'gallery': GALLERY, 'harbour': HARBOUR, 'coals': COALS}

# Sparse melodic signatures at the opening and turning point of a boss loop.
# 3+2+2 for the crew, a triplet of lithophones, pounding bronze, then the
# opening melody folded around its final pitch and played from the other side.
ANSWERS = {
    'warden': ('horn', 'A2:3 D3:2 A2:2 | D3:3 F#3:2 Eb3:2 | C3:3 G2:2 C3:2 | D3:5 r:2'),
    'empress': ('bow', 'G4:3 F#4:2 D4:2 | A4:3 F#4:2 D4:2 | C5:3 G4:2 Eb4:2 | F#4:3 Eb4:1 D4:3'),
    'quadriga': ('horn', 'D3:1 D3:2 A3:1 D3:1 A3:2 | D4:2 A3:1 F#3:2 D3:2 | C3:1 C3:2 G3:1 C3:1 G3:2 | D3:3 A3:2 D4:2'),
    'echo': ('bow', 'D5:3 A4:2 F#4:2 | G4:2 F#4:1 Eb4:2 D4:2 | C4:3 Eb4:2 G4:2 | A4:2 Eb4:1 D4:4'),
}


def answer(name):
    kind, tune = ANSWERS[name]
    lead = o.Bus(20*o.B7)
    for start in (0, 16):
        entries = o.sevens(start, tune)
        if start == 16:
            # Eb in the penultimate bar. Resolve the opening call up a degree.
            entries = [(b, d, 'Eb'+p[-1] if int(b//7) == 18 and p.startswith('C') else p, v, mark)
                       for b, d, p, v, mark in entries]
        t, x = o.line(kind, entries, o.E8, players=3, width=.59, slide=.021,
                      vib=6 if kind == 'horn' else 11, ornament=False, attack=.051, light=1.67)
        lead.add(t, x)
    lead.shape(o.eq(69, 4600, [(298,-2.4,.6)], lift=(1100,4))).through(
        o.hall(2.29, .037, 137, 3500), .69, .41).warm(.65)
    lead.x *= fx.amp(-26-o.lufs(lead.x, SR))
    return lead


def theme(name):
    o.rng = r = rng(name, 5)
    duration = o.BAR*o.BARS
    assert o.SR == SR and len(THEMES[name])*4 == o.BARS
    lead, lace, pulse = (o.Bus(duration) for _ in range(3))
    for i, phrase in enumerate(THEMES[name]):
        notes = o.bars(i*4, phrase)
        voice = 'horn' if (name == 'coals' and i in (1, 2, 5)) else 'bow'
        if voice == 'horn' or (name == 'harbour' and i % 2 == 0):
            notes = o.octave(notes, -1)
        t, x = o.line(voice, notes, o.BEAT, players=4 if name == 'coals' else 2,
                      slide=.018 if name == 'coals' else .039, vib=5 if voice == 'horn' else 10,
                      breath=.046, attack=.054 if name != 'harbour' else .112, light=1.63,
                      centre=(-.21 if i % 2 else .18), width=.43)
        lead.add(t, x)
        for j, (beat, length, pitch, velocity, _) in enumerate(notes):
            # The plucked player only shadows the onsets, never a constant arp.
            if (i + j) % 3 == 2 or (length == .5 and j % 2):
                continue
            pluck = 'kanun' if name == 'gallery' or j % 3 == 1 else 'oud'
            p = pitch[:-1]+str(min(5, int(pitch[-1])+(1 if pluck == 'kanun' else 0)))
            lace.add(beat*o.BEAT+r.uniform(-.009, .017), o.pluck(p, velocity*.69,
                     min(1.45, length*.59), pluck), .84, .54 if j % 2 == 0 else -.54)
    for i, chord in enumerate(o.FORM):
        if name == 'harbour':
            pattern = [(0, 'dum', .78), (1.5, 'tek', .44), (3, 'ka', .35)]
        elif name == 'coals':
            pattern = [(0, 'bass', .71), (.75, 'tak', .47), (1.5, 'bass', .59),
                       (2, 'tek', .48), (2.75, 'ka', .42), (3, 'dum', .76)]
        else:
            pattern = [(0, 'dum', .7), (1.5, 'tek', .43), (2.5, 'ka', .4), (3.25, 'tak', .53)]
        if i % 4 == 3:
            pattern = [(0, 'dum', .72), (2, 'tek', .44)] if i != 23 else [(0, 'dum', .67)]
        for k, kind, velocity in pattern:
            pulse.add(i*o.BAR+k*o.BEAT+r.uniform(-.007, .008), o.hit(kind, velocity), velocity,
                      -.2 if kind in ('bass', 'dum') else .31)
        if i in (3, 7, 11, 15, 19):
            lace.add(i*o.BAR+2.5*o.BEAT, o.pluck(o.CHORDS[chord][1], .74, .92), 1.18, -.37)
    lead.through(o.body('lyra' if name == 'gallery' else 'cello'), .35, .57)
    lead.shape(o.eq(107, 5600, [(291,-2.4,.46), (2300,-1.5,.7)], lift=(1080,6)))
    lace.through(o.body('oud'), .42, .43).shape(o.eq(145, 6100, [(2420,-2.4,.7)], lift=(1100,4)))
    pulse.shape(o.eq(48, 4900, [(229,-2.7,.46)]))
    # Real circular reverberation. Keep the hand drum close, put the strings
    # further up the nave. Set each bus using the delivered sample rate.
    def level(bus, target):
        bus.x *= fx.amp(target-o.lufs(bus.x, SR))
    level(lead, -26)
    level(lace, -29.4)
    level(pulse, -33.3)
    lead.mix(lace).through(o.hall(2.73, .034, 113, 4100), .68, .38)
    return lead.mix(pulse).glue(1.36).warm(.68).x
