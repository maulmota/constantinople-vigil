"""The oars return empty. A pilot's air over a 2 + 2 + 3 rowing stroke.

Twenty 7/8 bars interlock with the existing boss choir and horn countermelody.
The small trio for the naves shares its bar lines, including the last pickup.
"""
import numpy as np
from scipy import signal

from forge import fx, orchestra as o, rng, SR
from .instruments import blade, pipe, thwart

ROOMS = ('gilded', 'drowned', 'burning')

# One breath per line. The reed uncoils down to D, then the oud returns
# the figure against the current. A changed last interval opens the repeat.
BREATHS = (
    (0, 0, 'A4:1.5 G4:.5 F#4:2 Eb4:1 D4:2'),
    (1, 1, 'D4:1 F#4:.5 G4:.5 A4:1 D5:1 C5:1 Bb4:1'),
    (2, 0, 'G4:1.5 Eb4:.5 C4:2 Eb4:1 G4:1.5'),
    (3, 0, 'A4:2 F#4:1 Eb4:.5 F#4:.5 D4:2'),
    (5, 2, 'D4:1 G4:1 Bb4:2 A4:.5 G4:.5'),
    (6, 0, 'G4:2 Eb4:1 C4:1 G3:2'),
    (10, 4, 'Bb3:1 Eb4:1 G4:1'),
    (11, 0, 'Bb4:1 G4:1 Eb4:2 D4:1 Eb4:1.5'),
    (13, 2, 'C4:2 Eb4:1 G4:.5 A4:.5 Bb4:1'),
    (14, 0, 'A4:1 G4:1 F#4:1 Eb4:1 D4:2'),
    (16, 0, 'D4:1 Eb4:.5 F#4:.5 G4:2 A4:1 C5:1.5'),
    (17, 0, 'D5:2 C5:1 A4:1 G4:1 F#4:1'),
    (18, 0, 'Bb4:1.5 G4:.5 Eb4:2 G4:1 Bb4:2'),
    (19, 0, 'A4:1 G4:.5 F#4:.5 Eb4:1 F#4:1 D4:1.5'),
)

# The central passage cedes the melody to the original horns. The counterline
# is plucked close to the bridge, leaving a rest at each change of direction.
ANSWERS = (
    (1,'r:2 D3:1 F#3:1 A3:1 D4:1 A3:1'),
    (3,'r:2 A3:1 G3:1 F#3:.5 Eb3:.5 D3:2'),
    (4,'A3:2 G3:.5 F#3:.5 Eb3:1 D3:2 r:1'),
    (7,'D3:2 A3:2 D4:1 Eb4:.5 D4:.5 r:1'),
    (8,'G3:2 D4:2 Bb3:1 A3:.5 G3:.5 r:1'),
    (9,'D4:1 C4:1 Bb3:2 G3:1 D3:2'),
    (12,'C3:1 G3:1 C4:2 Eb4:1 D4:.5 C4:.5 r:1'),
    (15,'D3:1 Eb3:1 F#3:1 G3:1 A3:1.5 r:1.5'),
    (17,'r:2 D3:2 A3:2 r:1'),
    (19,'r:2 F#3:1 Eb3:1 D3:2 r:1'),
)


def fingering(text):
    return [(p, float(d)) for p,d in (note.split(':') for note in text.split())]


def main():
    assert o.SR == SR == 48000 and len(o.BFORM)*o.B7 == 49
    o.rng = r = rng('oars_return_empty', 0)
    song = o.Bus(49)
    for bar, pickup, part in BREATHS:
        notes = fingering(part)
        assert pickup+sum(d for _,d in notes) <= 7
        wave = pipe(r,notes,o.E8,.34 if 4 <= bar < 16 else .71)
        level = -15 if 4 <= bar < 16 else -11
        song.add(bar*o.B7+pickup*o.E8+.021, fx.lv(wave,level), pan=-.19 if bar<16 else .18)
    for bar,part in ANSWERS:
        for beat, duration, note, velocity, *_ in o.sevens(bar, part):
            pluck = o.pluck(note,velocity,duration*o.E8*.82)
            song.add(beat*o.E8+r.uniform(-.009,.01),fx.lv(pluck,-13 if duration>=1 else -17),
                     pan=.24 if bar<16 else -.19)
    # Catches at zero and two, the long returning draw at four. The paired
    # blades lean a little early and late against the borrowed 3 + 2 + 2 bed.
    wash = [blade(r,.31+.013*k) for k in range(5)]
    rail = [thwart(r,note,.81) for note in ('D3','G2','A2','C3','Eb3')]
    for bar, chord in enumerate(o.BFORM):
        at = bar*o.B7
        index = {'D':0,'Gm':1,'Gb':1,'Cm':3,'Eb':4}[chord]
        hand = -.39 if bar%2 else .39
        weight = -2 if 4 <= bar < 16 else 0
        song.add(at,fx.lv(o.hit('dum',.77),-10+weight),pan=.07)
        song.add(at+.013,fx.lv(rail[index],-15+weight),pan=hand)
        song.add(at+.05,fx.lv(wash[(bar+3)%5],-20),pan=hand)
        song.add(at+2*o.E8-.009,fx.lv(o.hit('bass',.65),-14+weight),pan=-.13)
        song.add(at+2*o.E8+.01,fx.lv(rail[2],-17+weight),pan=-hand)
        # Omit the last lift of each four-bar passage. The inhalation there
        # clears the return to the downbeat.
        if bar%4 != 3:
            song.add(at+4*o.E8,fx.lv(o.hit('tek',.54),-16+weight),pan=hand)
            song.add(at+4*o.E8+.04,fx.lv(wash[bar%5][::-1],-20+weight),pan=-hand)
            song.add(at+5.5*o.E8,fx.lv(o.hit('ka',.43),-23),pan=-hand)
        if bar%4 == 2:
            song.add(at+6*o.E8,fx.lv(o.hit('dum',.42),-19),pan=-.1)
    song.shape(o.eq(55,5400,[(295,-1.8,.46),(2070,-2.7,.54)]))
    song.through(o.hall(2.36,.026,307,3500),.78,.36).glue(1.52).warm(.67)
    assert len(song.x)==49*SR and np.isfinite(song.x).all()
    return song.x


def shore(room):
    """Three single players. Pre-filter their modest bandwidth for 16 kHz storage."""
    assert room in ROOMS
    o.rng = r = rng('prow_'+room,0)
    line = o.Bus(49)
    for bar,chord in enumerate(o.BFORM):
        at = bar*o.B7
        _, low, middle, high, top = o.CHORDS[chord]
        if room=='gilded':
            # A bright qanun reply falls through the long return of the oar.
            notes = (middle,high,top,high) if bar%2 else (top,high,middle,low)
            beats = (1.5,3.5,4,5.5) if bar%4!=3 else (2,2.5,3,4)
            for i,(beat,note) in enumerate(zip(beats,notes)):
                x = o.pluck(note,.49 if i!=2 else .72,.62 if i==2 else .28,'kanun')
                line.add(at+beat*o.E8,fx.lv(x,-11 if i==2 else -16))
        elif room=='drowned':
            # The answering lung is an octave below the pilot, accompanied
            # by large bubbles rising from the bilge on long strokes.
            notes = [(low,1.5),(middle,.5),(low,1.75)]
            line.add(at+2*o.E8,fx.lv(pipe(r,notes,o.E8,.13),-14))
            for i in (0,4):
                bubbles = fx.bubbles(r,fx.when(r,61,.43,.84),2.3,9.7,chirp=.14)
                line.add(at+i*o.E8+.047,fx.lv(bubbles,-18 if i==0 else -16))
        else:
            # A taut rim answers over the sound of the crew's bare hands.
            for i,(beat,stroke) in enumerate(((0,'bass'),(1.5,'ka'),(2,'tak'),(3.5,'ka'),
                                               (4,'dum'),(5.5,'tek'),(6,'ka'))):
                if i>4 and bar%4==3:
                    break
                x = o.hit(stroke,r.uniform(.46,.76))
                line.add(at+beat*o.E8+r.uniform(-.01,.009),fx.lv(x,-11 if i in (2,4) else -17))
            line.add(at+4*o.E8+.017,fx.lv(fx.knock(r,260,1970,.69,.057),-15))
    line.shape(o.eq(68,4900,[(1850,-2.8,.6)])).through(o.hall(1.82,.022,311,3300),.72,.31)
    line.glue(1.56).warm(.61)
    return signal.resample(line.x.mean(1),49*16000)
