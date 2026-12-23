"""Rebuild the two matched shield angles without changing the locked study GLBs."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
import proof_spear as p
from spear import *
from shield_fit import FIT
PATCH=read(FIT/'martim.json')['clips']
class Changes:
    def tracks(self,key):
        data=MOVES.tracks(key).copy()
        for c in PATCH.get(key,[]):
            data[c['joint'],c['path']]=(np.array(c['times']),np.array(c['values']))
        return data
def reader(path):
    if path.name in ('mercury_l.glb','mercury_r.glb'):path=ROOT/'Trim'/'out'/ID/path.name
    return Reader(path)
MOVES=p.MOVES
if __name__=='__main__':
    p.MOVES=Changes()
    p.Reader=reader
    for name in ['charge','reach','rear']:
        plate=Inspection()
        for pose in p.plates()[name]:p.instance(plate,*pose)
        plate.writer.save(QA/('fit_'+name+'.glb'))
