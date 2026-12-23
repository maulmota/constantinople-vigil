"""The missing twelfth. An air for glass and brass in the choir's 7/8.

Two passes share the 49 s transport. The first player leaves the last turn
empty. After the eclipse a second hand plays the line back, beginning each
note with the sound of its own return from the dome.
"""
import numpy as np
from scipy import signal

from forge import SR, fx, rng, orchestra as o
from .instruments import axle, glass, leaf

# Spacing in eighths, over D, D, Cm, D. Leave the twelfth entry and its
# breathing space entirely empty. The end of the cycle casts a longer shadow.
CALL = ((0,'D4',1.45), (1.5,'Eb4',.81), (2.5,'A4',2.39), (5,'F#4',1.19),
        (7,'D4',1.76), (10,'Eb4',.74), (11,'A4',1.87),
        (14,'C5',1.7), (16,'G4',1.43), (18,'Eb4',1.36), (21,'D4',2.31))
LAST = ((0,'A4',1.37), (1.5,'G4',.8), (2.5,'F#4',1.25), (4,'Eb4',1.46),
        (7,'D4',1.93), (10,'Eb4',.74), (11,'A4',2.08),
        (14,'Bb4',1.27), (15.5,'G4',1.88), (18,'Eb4',1.37), (21,'D4',2.03))

# The second player unfolds the opening backwards. The C minor pitches are
# allowed to rub against D, then brass answers on B flat over the E flat bar.
BACK = ((0,'D5',1.81), (3,'Eb5',.89), (5,'G4',1.57),
        (7,'C5',1.83), (10,'A4',1.16), (11,'Eb4',.86), (14,'D4',2.29),
        (16,'F#4',1.02), (18.5,'A4',1.53), (21,'Eb4',.87), (22.5,'D4',1.92))


def phrase(bus, r, bar, line, reverse=False):
    assert len(line)==11 and max(at+length for at,_,length in line) < 25
    for i,(at,note,length) in enumerate(line):
        t = bar*o.B7+at*o.E8+.022
        player = -.29 if bar==0 else .27
        x = glass(r,note,length*o.E8,.82 if length>1.25 else .43)
        if reverse:
            # Leading edge is an intake of breath with a short metal answer.
            bus.add(t,fx.lv(x[::-1],-15 if i%3 else -12))
            bus.add(t+len(x)/SR-.012,fx.lv(leaf(r,note,.049),-14))
        else:
            bus.add(t,fx.lv(x,-12 if length>1 else -15),pan=player)
            bus.add(t-.016,fx.lv(leaf(r,note,.06),-18 if i%3 else -15),pan=-player)
            if i in (0,2,5,7,10):
                low = note[:-1]+str(int(note[-1])-1)
                bus.add(t+.037,fx.lv(o.pluck(low,.65,length*o.E8,'kanun'),-17),pan=-player)


def response(reverse):
    assert len(o.BFORM)*o.B7 == 49 and o.SR == SR == 48000
    o.rng = r = rng('before_the_hour',int(reverse))
    song = o.Bus(49)
    phrase(song,r,0,BACK if reverse else CALL,reverse)
    phrase(song,r,16,BACK if reverse else LAST,reverse)
    for bar,chord in enumerate(o.BFORM):
        at = bar*o.B7
        _, bass, low, mid, top = o.CHORDS[chord]
        if bar in (3,19):
            continue
        if reverse:
            # A catch in the roof answers the plucked bass. Leave every other
            # bar vacant in the middle so the original horn can speak.
            if bar in (5,7,9,11,13,15):
                for beat,note in ((1,top),(3.5,mid),(5,low)):
                    x = glass(r,note,.451,.49)
                    song.add(at+beat*o.E8,fx.lv(x[::-1],-11))
                    song.add(at+beat*o.E8+.439,fx.lv(leaf(r,note,.044),-14))
            continue
        # Accents in 3+3+1 on the drum, answered in 2+2+3 on the clamped
        # tongues. There is no running metronome under the warning sounds.
        hand = .31 if bar%2==0 else -.31
        if bar%4!=3:
            song.add(at,fx.lv(o.hit('dum',.81),-10),pan=-.09)
            song.add(at+.012,fx.lv(leaf(r,bass,.123),-9),pan=hand)
        if bar%2==0:
            song.add(at+3*o.E8-.013,fx.lv(o.hit('bass',.72),-14),pan=.14)
            song.add(at+6*o.E8,fx.lv(o.hit('ka',.39),-20),pan=-hand)
        if 4<=bar<16:
            for i,(beat,note) in enumerate(((0,low),(2,mid),(4,top))):
                if bar%4==3 and i>0:
                    continue
                note_at = at+beat*o.E8+r.uniform(-.009,.009)
                song.add(note_at,fx.lv(o.pluck(note,.61,.68,'oud'),-13+i),pan=-hand)
                if i==2:
                    song.add(note_at+.026,fx.lv(glass(r,note,.625,.84),-13),pan=hand)
        if bar in (0,4,14,16):
            song.add(at+.053,fx.lv(axle(r,.22),-12),pan=.05)
    song.shape(o.eq(61,5750,[(260,-1.6,.41),(1580,-2.35,.68),(3500,-1.75,.53)]))
    song.through(o.hall(2.23,.029,599,3620),.79,.35).glue(1.39).warm(.55)
    # Circular resampling preserves the seam. The smaller reverse part sits
    # at one desk on the far side of the stereo image.
    x = song.x.mean(1) if reverse else song.x
    return signal.resample(x,49*16000,axis=0)
