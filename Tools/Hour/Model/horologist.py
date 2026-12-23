"""Generate only private, directly skinnable GLB assets adjacent to this source."""
import argparse
from workshop import *
import gnomon, procession, hands, casting, orrery, inlay, motion

def model(quick=False,still=False):
    r=inlay.register(Keeper(),quick)
    for part in (gnomon,procession,hands,casting,orrery):
        n=r.count()
        if part is casting:part.add(r,quick)
        else:part.add(r)
        print(part.__name__,r.count()-n,flush=True)
    motion.bake(r,still)
    return r

def save(r,bank):
    original=studio.OUT
    try:
        studio.OUT=Path(bank)
        r.save()
    finally:studio.OUT=original

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--quick',action='store_true',help='flat materials, no texture generation')
    parser.add_argument('--still',action='store_true',help='only the neutral bind')
    opt=parser.parse_args()
    save(model(opt.quick,opt.still),REVIEW/'Study' if opt.quick or opt.still else BANK)
