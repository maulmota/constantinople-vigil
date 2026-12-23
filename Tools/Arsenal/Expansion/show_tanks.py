"""Proof-only binding for the normal engine props and private paired reservoir."""
import sys
from pathlib import Path
import numpy as np
import siphon_tanks as t
sys.path.insert(0,str(t.PROJECT/'Tools/Arsenal'))
from proof import Inspection,pose,bind_angle
from rigio import Reader,read,qmat,attachment,I,O,X,ry,digest
from posing import Doll
sys.path.pop(0)

def connect(d,part,p):
    pos,frame=bind_angle(d,p)
    d.pos['V_P_'+part]=d.v(pos)
    d.world['V_P_'+part]=d.m(frame)

def new_parts(plate,d,liquid):
    overlay=read(t.DEST/'grips.json')
    for key in ('two_tanks','tank_'+liquid):
        part=overlay[key]
        connect(d,key,part)
        plate.add(d,Reader(t.DEST/(key+'.glb')),prop=part)

def raw(liquid,grade=0):
    plate=Inspection()
    d=Doll('alchemist',[0.])
    d.pos['V_P_primary']=d.v(O)
    d.world['V_P_primary']=d.m(I)
    for part in ['primary']+['arm_'+str(j+1) for j in range(grade)]:
        plate.add(d,Reader(t.SOURCE/(part+'.glb')),prop=attachment('V_P_primary'))
    new_parts(plate,d,liquid)
    return plate

def character(plate,liquid,key,tick,angle,grade,offset):
    primary=read(t.SOURCE/'grips.json')['primary']
    plate.actor('alchemist',key,tick,angle,grade,offset=offset)
    d,_=pose('alchemist',key,tick)
    connect(d,'primary',primary)
    new_parts(plate,d,liquid)

def write(plate,name):
    target=t.CHECK/(name+'.glb')
    assert target.parent.resolve()==Path(__file__).resolve().parent/'checks'
    size=plate.writer.save(target)
    print(target.name,plate.writer.tris,'triangles',size,'bytes')

POSES={'shoot':('jet_1',.17,-55.,3,.90),
       'aim':('jet_3',.25,22.,0,.61),
       'behind':('jet_1',.17,160.,3,.55),
       'check':('stock_check',.294,15.,3,.77),
       'walk':('idle_combat',.257,35.,0,.75)}

if __name__=='__main__':
    before=digest(t.SOURCE/'grips.json')
    for key in sys.argv[1:] or ('pump','shoot'):
        if key in ('pump','crowned'):
            for liquid in ('fire','brine'):
                write(raw(liquid,3 if key=='crowned' else 0),key+'_'+liquid)
        else:
            move,frame,yaw,grade,gap=POSES[key]
            plate=Inspection()
            for s,liquid in ((-1,'fire'),(1,'brine')):
                character(plate,liquid,move,frame,yaw,grade,s*X*gap)
            write(plate,key)
    assert before==digest(t.SOURCE/'grips.json')
