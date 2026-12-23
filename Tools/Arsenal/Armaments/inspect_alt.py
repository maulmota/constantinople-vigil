"""Resolve nested props from the final channels. The same meshes feed the item icons."""
from armswork import *
from proof import Inspection,PORTRAITS

def enabled(p,grade):
    if 'grade' not in p:return True
    return p['grade']<=grade if p.get('atLeast') else p['grade']==grade

def props(d,spec,tracks,t,neutral=False):
    def channel(k,p,rest,rot=False):
        return sample(*tracks[k,p],t,rot) if (k,p) in tracks else np.broadcast_to(rest,(len(t),len(rest)))
    for name,s in spec.items():
        if not isinstance(s,dict) or 'bone' not in s:continue
        j=s['bone']
        b=prop_bone(name)
        loc=channel(b,'translation',s['offset'])
        spin=qmat(channel(b,'rotation',s['rotation'],True))
        scale=channel(b,'scale',s['scale'])
        if name=='primary' and neutral:
            d.pos[b],d.world[b]=d.v(O),d.m(I)
        else:
            d.pos[b]=d.pos[j]+mv(d.world[j],loc)
            d.world[b]=d.world[j]@spin*scale[:,None,:]

def load_actor(weapon,clip,t):
    spec=read(folder(weapon)/'grips.json')
    d=Doll(HELD[weapon],t)
    tracks={}
    if clip:
        src=Reader(folder(weapon)/'clips.glb')
        d.read(src,clip)
        tracks=src.tracks(clip)
        for key,q in spec['gripPose'].items():d.loc[key]=d.m(qmat(q))
        d.fk()
    props(d,spec,tracks,t,neutral=not clip)
    return d,spec

def prepare(weapon,name=None,clip=None,t=0.,yaw=0.,grade=0,hero=True,plate=None,offset=O):
    kind=HELD[weapon]
    group=plate is not None
    if not group:plate=Inspection()
    plate.yaw=ry(yaw)
    plate.offset=np.asarray(offset)
    d,spec=load_actor(weapon,clip,[t])
    if hero and clip:
        old=read(OUT/kind/'grips.json')
        head=PORTRAITS/kind/'face.glb'
        face=read(head.with_suffix('.json')) if head.exists() else {}
        hidden=old.get('hide',[])+face.get('hide',[])
        tints={**old.get('tints',{}),**face.get('tints',{})}
        plate.add(d,d.rig,hidden,tints,original=True)
        if face:plate.add(d,Reader(head),tints=tints)
        dress=OUT/kind/'dress.glb'
        if dress.exists():plate.add(d,Reader(dress))
        for tag,p in old.items():
            if not isinstance(p,dict) or 'bone' not in p or tag=='flask' or p.get('slot')==0:continue
            if not enabled(p,grade):continue
            plate.add(d,Reader(OUT/kind/p.get('file',tag+'.glb')),prop=p)
    for tag,p in spec.items():
        if not isinstance(p,dict) or 'bone' not in p or not enabled(p,grade):continue
        key=prop_bone(tag)
        if abs(np.linalg.det(d.world[key][0]))<.00001:continue
        plate.add(d,Reader(folder(weapon)/p.get('file',tag+'.glb')),prop=attachment(key))
    if group:return
    dest=CHECK/((name or weapon)+'.glb')
    plate.writer.save(dest)
    print(dest.name,plate.writer.tris)

PROOFS={
'council':[('mattock','idle',1.57,-24.,2,-1.19),
           ('crossbow','charge',1.27,38.,2,-.015),
           ('codex','idle',1.17,-31.,2,1.25)],
'harvest':[('mattock','charge',.53,34.,0,-1.56),
           ('mattock','mattock_heavy',.50,-71.,2,.65),
           ('mattock','mattock_3',.45,38.,3,1.92)],
'windlass':[('crossbow','bolt_1',.174,34.,1,-1.6),
            ('crossbow','bolt_1',.514,-80.,3,-.096),
            ('crossbow','stock_strike',.188,30.,2,1.31)],
'canticle':[('codex','glyph_1',.0845,55.,1,-1.19),
            ('codex','glyph_1',.21666667,-39.,3,0.),
            ('codex','folio_check',.21666667,36.,2,1.19)]}
def roster(stem):
    plate=Inspection()
    for weapon,clip,t,yaw,level,x in PROOFS[stem]:
        prepare(weapon,clip=clip,t=t,yaw=yaw,grade=level,plate=plate,offset=[x,0,0])
    plate.writer.save(CHECK/(stem+'.glb'))
    print(stem,plate.writer.tris)

if __name__=='__main__':
    import sys
    args=sys.argv[1:]
    for arg in args:
        if arg in PROOFS:
            roster(arg)
            continue
        fields=arg.split(':')
        k,name,clip,t,yaw,grade=fields+[None,None,None,0.,0.,0][len(fields):]
        prepare(k,name,clip,float(t),float(yaw),int(grade))
