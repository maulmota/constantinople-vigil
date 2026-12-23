"""Build the skinned actor directly from the measured workshop model."""
from marine import *
import oars, galley, signals, helmsman
import argparse

sys.path.insert(0,str(HERE.parent/'Mask'))
import look
sys.path.pop(0)

def model(quick=False,still=False):
    r=look.dress(Boat(),quick=quick)
    galley.hull(r)
    print('Hull',r.triangles())
    for k,s in SIDES:
        oars.sweeps(r,k,s)
        oars.thole(r,k,s)
        signals.spars(r,k,s)
        signals.flags(r,k,s)
    print('Rigged galley',r.triangles())
    helmsman.torso(r)
    for k,s in SIDES:
        helmsman.sleeves(r,k,s)
        helmsman.hand(r,k,s)
    print('Coat and hands',r.triangles())
    look.pilot(r)
    if not still:
        from stroke import animate
        animate(r)
    return r

def save(r,draft):
    target=PROOF/'Study' if draft else MODEL_BANK
    assert r.triangles()<110000, r.triangles()
    old=host.OUT
    try:
        host.OUT=target
        r.save()
    finally:host.OUT=old

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--quick',action='store_true')
    p.add_argument('--still',action='store_true')
    p.add_argument('--stage',action='store_true')
    opts=p.parse_args()
    assert not opts.stage or not(opts.quick or opts.still)
    save(model(opts.quick,opts.still),not opts.stage)
