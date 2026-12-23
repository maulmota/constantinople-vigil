"""Build art studies from the actual emitted glTF clips. No renderer changes."""
from spear import *
from proof import PORTRAITS
from posing import body_skin
sys.addaudithook(private_io)
tempfile.tempdir=str(ROOT)
MOVES=Reader(TARGET/'moves.glb')

def instance(plate,key,seconds,yaw,x=0.,grade=0,depth=0.):
    spec=read(TARGET/'grips.json')
    d=Doll(ID,[seconds]).read(MOVES,key)
    for j,value in manifest('toxotes')['gripPose'].items():
        if j not in d.loc:d.loc[j]=d.m(qmat(value))
    d.fk()
    plate.yaw=ry(yaw)
    plate.offset=np.array([x,0.,0.])
    head=PORTRAITS/ID/'face.glb'
    face=read(head.with_suffix('.json')) if head.exists() else {}
    tints={**face.get('tints',{}),**spec.get('tints',{})}
    plate.add(d,d.rig,spec.get('hide',[])+face.get('hide',[]),tints,original=True)
    if face:plate.add(d,Reader(head),tints=tints)
    plate.add(d,Reader(OUT/ID/'dress.glb'))
    gear={**original_props(ID),**{k:v for k,v in spec.items() if isinstance(v,dict) and 'bone' in v}}
    offset=sample(*MOVES.tracks(key)[PROP,'translation'],np.array([seconds]))[0]
    if depth:
        # Runtime retraction through the grip at an unobstructed frontal hit.
        axis=mv(d.world['hand_r'][0],AXIS)
        h=d.socket('hand_r',offset)[0]+TIP*axis
        withdraw=np.clip((h[2]-depth-.17)/axis[2],0,min(1.07,1.10+(offset-HAND)@AXIS))
        assert withdraw<=.96
        offset-=AXIS*withdraw
    for name,prop in gear.items():
        if name=='flask':continue
        spear=name=='primary' or prop.get('slot')==0
        if 'grade' in prop:
            if grade<prop['grade'] or (not prop.get('atLeast',False) and grade!=prop['grade']):continue
        if spear:prop={**prop,'offset':offset}
        path=(TARGET if spear else OUT/ID)/prop.get('file',name+'.glb')
        plate.add(d,Reader(path),prop=prop)

def plates():
    return {
      'sentry':[('idle',.78,np.degrees(.35),-.16,0)],
      'guard':[('guard_thrust_close',.18,60.,0.,0,.53)],
      'charge':[('heavy_close',.42,61.,0.,3,.53)],
      'reach':[('heavy',.42,66.,0.,0)],
      'sweep':[('sweep_3',timing('sweep_3')[1][-1],-26.,0.,2)],
      'carry':[('idle',2.6,75.,0.,3)],
      'rear':[('heavy_close',.475,-154.,0.,0,.53)],
    }

def main(stems):
    for name in stems:
        plate=Inspection()
        for pose in plates()[name]:instance(plate,*pose)
        size=plate.writer.save(QA/(name+'.glb'))
        print(name,plate.writer.tris,round(size/1024**2,2),'MiB')
if __name__=='__main__':main(sys.argv[1:] or tuple(plates()))
