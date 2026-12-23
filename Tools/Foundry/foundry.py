"""Create a separate Blender study first. Publish only a verified final revision."""
import argparse
import apparatus
import bell
import mallet
import rig
import visage
from casting import Casting, OUTPUT, PROOF

def build(folder,quick=False):
    r=Casting(quick)
    for module in [bell,visage,apparatus,mallet]:
        module.make(r)
    rig.bake(r)
    assert r.tally()<=110000
    r.save_to(folder)

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--publish',action='store_true')
    ap.add_argument('--quick',action='store_true',help='Omit textures for initial pose checks')
    args=ap.parse_args()
    if args.quick and args.publish:ap.error('Use the material maps in the imported actor.')
    build(OUTPUT if args.publish else PROOF/'Study',args.quick)
