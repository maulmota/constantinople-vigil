"""The wick and the waiting hand. One 49 s performance in seven.

A narrow reed asks a rising fourth. It keeps missing its landing by a
semitone. The lower player answers only after the last empty measure.
The choir is the original set of twelve independent, extinguishable desks.
"""
import numpy as np
from scipy import signal

from forge import SR, fx, orchestra as o, rng
from .instruments import reed, cane, veil

# Onsets and lengths in eighth notes. The fourth and last bars leave
# the dark pendant empty long enough to hear the actual singers.
ASK = ((0,'A3',.83),(1,'D4',2.47),(4.5,'Eb4',.77),(5.5,'D4',1.33),
       (7,'F#4',1.7),(9,'A3',1.09),(11,'D4',2.42),
       (14,'C4',1.56),(16,'Eb4',1.16),(18,'G4',2.24))
RETURN = ((0,'A3',.82),(1,'D4',2.66),(4,'F#4',1.56),(6,'A3',.88),
          (7,'D4',1.68),(10,'C4',1.06),(11.5,'A3',2.13),
          (14,'Bb3',1.56),(16,'Eb4',2.6),(19.5,'G3',1.35),(21,'D4',2.19))


def phrase(bus,r,start,line):
    for i,(pos,pitch,span) in enumerate(line):
        at = start*o.B7+pos*o.E8+r.uniform(-.008,.008)
        length = span*o.E8
        voice = reed(r,o.hz(pitch),length,r.uniform(-.009,.004),.035 if span<1.5 else .064)
        bus.add(at,fx.lv(voice,-11 if span>1.8 else -13),pan=-.26)
        if pos in (0,7,14,21):
            # Fingering and the breath sit on opposite sides of the arch.
            x = cane(r,o.hz(pitch)/2,.071)
            bus.add(at-.016,fx.lv(x,-17),pan=.23)
        if i in (1,5,8):
            q = o.pluck(pitch,.41,.68,'oud')
            bus.add(at+.034,fx.lv(q,-16),pan=.37)


def response():
    assert o.SR==SR==48000 and len(o.BFORM)*o.B7==49
    o.rng = r = rng('the_wandering_wick',0)
    song = o.Bus(49)
    phrase(song,r,0,ASK)
    phrase(song,r,16,RETURN)
    for bar,key in enumerate(o.BFORM):
        at = bar*o.B7
        if bar in (3,7,11,15,19):
            continue
        _,root,low,mid,top=o.CHORDS[key]
        # Two limp steps, three empty places. The choir carries the long notes.
        side = .28 if bar%2 else -.28
        song.add(at+.02,fx.lv(o.pluck(root,.69,.95),-13),pan=-side)
        song.add(at+2*o.E8-.021,fx.lv(cane(r,o.hz(low),.092),-15),pan=side)
        if bar%2==0:
            song.add(at,fx.lv(o.hit('dum',.72),-14),pan=.03)
            w=veil(r,.412,430,192,.013,.34,.28)
            song.add(at+4*o.E8+.014,fx.lv(w,-22),pan=-side)
        if 4<=bar<16:
            # Leave space for the existing central horn theme.
            for beat,pitch in ((1.5,mid),(3.5,low),(5,top)):
                x=o.pluck(pitch,.42,.61,'oud')
                song.add(at+beat*o.E8+r.uniform(-.007,.011),fx.lv(x,-15.5),pan=.32)
            if bar in (5,10,14):
                song.add(at+4*o.E8,fx.lv(reed(r,o.hz(low),.83,-.002,.058),-15),pan=-.25)
    song.shape(o.eq(56,5470,[(242,-1.2,.43),(1620,-2.8,.54),(3110,-3.4,.49)]))
    song.through(o.hall(2.42,.03,888,3510),.79,.34).glue(1.35).warm(.43)
    # Keep both performers in the same acoustic. The circular conversion
    # preserves the last reflection through the first sample of bar one.
    return signal.resample(song.x,49*16000,axis=0)
