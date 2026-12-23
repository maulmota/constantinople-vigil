"""Bake signature stances and motions against each actual native rig.

The underlying 60 Hz gait is adapted from the project's 100STYLE locomotion.
See Builds/Threejs/CREDITS.md for attribution, usage and licence links.
"""
import argparse
from rigio import *
from weapons import grip, palm, SUPPORT, original_props
from posing import *
from choreography import REST,GUARD,CHARGE,MOVES,extra,Move,edit

def height(kind):
    return rig(kind).bind["pelvis"][1]/rig("martim").bind["pelvis"][1]

# Weapons are carried lower between fights. The axe still rests in two hands
# and the blade and buckler move together when the swordsman shifts his weight.
AT_EASE={
    'varangian':edit(REST['varangian'],right=(-.231,.955,.354),axis=(58,29,-52),span=.424),
    'spatharios':edit(REST['spatharios'],right=(-.307,.945,.416),axis=(18,47,39),
                         left=(.231,1.015,.368),off=(1,73,-29)),
    'melodos':edit(REST['melodos'],right=(-.311,.983,.343),axis=(8,52,12),
                         left=(.237,1.019,.333),off=(7,73,-19)),
    'alchemist':edit(REST['alchemist'],right=(-.292,.955,.285),axis=(51,16,-74),span=.442),
}

def custom(kind,move):
    d=move.mark["duration"]
    fast=[max(0.,move.mark["contact"]-.04),move.mark["activeEnd"]+.024] if "contact" in move.mark else None
    # The fastest coupled cuts need small angular increments. Bake extra
    # in-betweens across wind-up and recovery as well as the active interval.
    dense=kind in SUPPORT and not move.mark['loop'] and d<1.50
    t=timeline(d,[k[0] for k in move.keys],hz=120. if dense else 60.,fast=fast)
    doll=Doll(kind,t,loop=move.mark["loop"] and "loopStart" not in move.mark)
    keys=smooth_keys(t,move.keys)
    h=height(kind)
    hip=keys[:,:3]*[1.,h,h]
    doll.lower(hip,*keys[:,3:7].T)
    hand=keys[:,7:10]*[1.,h,h]
    orient=held_axis(kind,*keys[:,10:13].T)
    if kind in SUPPORT:
        doll.hold(hand,orient,span=keys[:,19])
    else:
        doll.hold(hand,orient,keys[:,13:16]*[1.,h,h],aim(*keys[:,16:19].T))
    return doll

def held_axis(kind,yaw,pitch,roll):
    # The firing stock is turned over into the rear palm, with the dragon
    # ridge up. This keeps the rear elbow below the shoulder during recoil.
    return aim(yaw,pitch,roll+(180. if kind=='alchemist' else 0.))

def sentry():
    """Martim rests the shield below the eyes and inclines the spear up.

    Keep the grip offsets of the original round shield and ash spear. Only the
    out-of-combat idle changes, leaving each original attack fully authored.
    """
    duration=4.3
    t=timeline(duration)
    beat=TAU*t/duration
    sine=np.sin(beat)
    breath=np.cos(beat)
    look=np.sin(beat+.7)
    d=Doll('martim',t,loop=True)
    d.lower(vec(-.017+.013*sine,.893+.005*breath,.008+.004*sine),
            -7.+1.5*sine,4.5+1.1*breath,-11.+1.7*look,1.5+1.4*sine)
    d.bone('head',local=d.loc['head']@ry(4.5*look)@rx(1.1*breath))
    d.fk()
    props=original_props('martim')
    right=vec(-.345+.01*sine,.911+.008*breath,.269+.011*look)
    left=vec(.34+.012*sine,.879+.009*breath,.351+.010*look)
    for side,center,orientation,key in [
        ('r',right,aim(18.+2.1*look,35.+1.0*breath,13.+2.3*sine),'primary'),
        ('l',left,ry(56.+1.8*look)@rx(-3.+1.2*sine)@rz(-11.+1.4*breath),'secondary')]:
        p=props[key]
        hand=orientation@qmat(p['rotation']).T
        target=center-mv(hand,np.asarray(p['offset']))
        d.prepare_shoulder(side,center)
        d.arm(side,target,hand)
    d.fk()
    return d,dict(duration=duration,loop=True)

def drink(kind):
    d=1.10
    t=timeline(d,[.27,.42,.53,.72,.81,.96])
    doll=Doll(kind,t)
    source=Reader(model_path(kind,"clips"))
    doll.read(source,"flask")
    # Preserve each actor's neck, shoulders and foot placement in the original.
    # The right wrist travels from the belt to the actual mouth, not the cheek.
    s=SOURCES[kind]
    lip={"martim":[0,-.045,.139],"toxotes":[0,-.041,.123],"kandelaptes":[0,-.039,.127]}[s]
    scale={"martim":1.,"toxotes":.915,"kandelaptes":.96}[s]
    mouth=doll.socket("head",lip)
    f=ramp(t,.025,.483)*(1-ramp(t,.734,1.062))
    tilt=ramp(t,.342,.586)*(1-ramp(t,.708,.864))
    # The neck points in across the right cheek, with the reservoir outside
    # the face. A contact constraint at the lip alone permits the wrist to
    # approach from the wrong side of the skull.
    frame=aim(156+2*tilt,73-92*tilt,-112-28*tilt)
    rest=doll.socket("pelvis",[-.226,.035,.217])
    path=mix(rest,mouth-.066*scale*frame[:,:,1],f)
    path+=vec(-.095,.037,.141)*(f*(1.-f)*4)[:,None]
    rotation=frame@palm(kind,"r").T
    shoulder=doll.prepare_shoulder("r",path)
    elbow=shoulder+mix([-.72,-.80,-.86],[-.76,-1.,.38],f)
    doll.arm("r",path-mv(rotation,grip(kind,"r")),rotation,elbow=elbow)
    # A palm free of a shield or bow follows the lower ribs while drinking.
    left=doll.socket("spine_03",[.276,-.14,.228])
    lm=aim(-4,58,-15)
    other=lm@palm(kind,"l").T
    doll.prepare_shoulder("l",left)
    doll.arm("l",left-mv(other,grip(kind,"l")),other)
    doll.fingers()
    actual=doll.socket("hand_r",grip(kind,"r")+.066*scale*palm(kind,"r")[:,1])
    doll.proof["lip_miss"]=norm(actual-mouth)*((t>.485)&(t<.735))
    return doll,dict(duration=d,loop=False)

def carrying(kind,key,source,marks):
    """Retain source contact curves and body mechanics, adapt stance and gait."""
    tracks=source.tracks(key)
    duration=marks.get("duration",max(t[0][-1] for t in tracks.values()))
    loops=marks.get("loop",False)
    t=timeline(duration)
    d=Doll(kind,t,loop=loops).read(source,key)
    sway=t*TAU/duration
    pace=1. if key.startswith("run") or key=="sprint" else .55
    idle=key.startswith("idle")
    dodge=key.startswith("dodge")
    reaction=key.startswith(("hit_","staggered"))
    if idle: pace=.19
    h=height(kind)
    chest=d.world["spine_03"]
    # Deliberately different stride width, torso rotation and weight transfer
    # for the new roles. Keep the original sole contacts on both feet.
    width,bob,bank,shoulder,roll,carry,lead={
        "varangian":(1.105,-.037, 4.7, -13, 8.,.067, .06),
        "spatharios":(.94,-.014, -3.7,  14, 4.,.083,-.18),
        "melodos":(.98,.012, 2.7,  3, 1.,.116,.22),
        "alchemist":(1.04,-.027, 3.2, -21, 6.,.048,.31)
    }[kind]
    if dodge:
        dly=np.sin(t*np.pi/duration)**2
        width=1.
    elif reaction:
        dly=1.-.8*ramp(t,.04,.18)*(1.-ramp(t,.24,duration))
    else:
        dly=np.ones_like(t)
    c=np.cos(sway+lead)
    w=np.sin(sway+lead)
    if not dodge and not reaction:
        feet={s:(d.pos["foot_"+s].copy(),d.world["foot_"+s].copy()) for s,_ in SIDES}
        shift=vec(.013*pace*c,bob*(.9+.14*np.sin(sway*2)),-.006)
        newhip=d.pos["pelvis"]+shift
        for side,sg in SIDES:
            target,R=feet[side]
            target[:,0]+=.185*(width-1.)*sg
            thigh=d.pos["thigh_"+side]-d.pos["pelvis"]
            _,cap=d.limits("thigh_"+side,"calf_"+side,"foot_"+side,False)
            diff=newhip+thigh-target
            dy=np.sqrt(np.maximum(.05,cap**2-diff[:,0]**2-diff[:,2]**2))
            newhip[:,1]=np.minimum(newhip[:,1],target[:,1]-thigh[:,1]+dy)
        oldknee={s:d.pos["calf_"+s].copy() for s,_ in SIDES}
        d.trans["pelvis"]=newhip-d.pos["Root"]
        d.fk()
        for side,sg in SIDES:
            target,R=feet[side]
            u,v,k="thigh_"+side,"calf_"+side,"foot_"+side
            direction=unit(target-d.pos[u])
            bend=project(oldknee[side]-d.pos[u],direction)
            bend=unit(bend+ARR(sg*.012,.0,.039))
            d.chain(u,v,k,target,bend,arm=False)
            d.bone(k,world=R)
    # Use a lower mobile shoulder and restrained head movement in a charge.
    weight=pace*(.52 if idle else 1.)
    for bone,portion in (("spine_01",.31),("spine_02",.36),("spine_03",.33)):
        local=d.loc.get(bone,I)
        bias=ry(portion*(shoulder+bank*c*weight)*dly)@rx(portion*roll*dly)@rz(portion*bank*w*weight*dly)
        d.bone(bone,local=local@bias)
    d.bone("neck_01",local=ry(-shoulder*.62*dly)@rx(-roll*.5*dly)@d.loc.get("neck_01",I))
    d.bone("head",local=ry(-shoulder*.31*dly)@rx(-roll*.26*dly)@d.loc.get("head",I))
    d.fk()
    ready=GUARD[kind] if key=="guard_walk" else AT_EASE[kind] if key=='idle' else REST[kind]
    # The two hands travel in one moving frame. A small delayed oscillation
    # adds mass to the extension and preserves the full socket separation.
    center=d.pos["spine_03"]
    ref_center=ARR(0,.844+.214,-.014)
    origin_ref=ready[7:10]-ref_center
    left_ref=ready[13:16]-ref_center
    # Base running leans forward. A torso frame follows the inherited yaw
    # so an actual dodge still carries the weapon around the character.
    carrier=chest@rx(-7) if dodge or reaction else ry(w*weight*6.)@rx(weight*4.)
    lag=np.sin(sway+lead-.34)
    curve=.5-.5*np.cos(sway*2)
    offset=vec(c*carry*.26,curve*carry*.38,lag*carry)*weight
    if idle:
        offset+=vec(c*.005,.016*np.sin(sway),.006*lag)
    if dodge:
        offset=vec(-.008*dly,-.095*dly,-.046*dly)
    if reaction:
        offset=vec(-.038*w,.023*c,-.031*curve)
    hand=center+mv(carrier,origin_ref*[1,h,h]+offset)
    axis=ready[10:13]
    angles=vec(axis[0]+(4*c-4*lag)*weight,axis[1]+(6*lag+8)*weight,axis[2]+w*weight*5.)
    if dodge:
        angles=angles+np.array([7,10,0])*dly[:,None]
    orient=carrier@held_axis(kind,*angles.T)
    if kind in SUPPORT:
        d.hold(hand,orient,span=ready[19])
    else:
        left=center+mv(carrier,left_ref*[1,h,h]-offset*.81)
        off=ready[16:19]
        back=carrier@aim(off[0]-4*lag*weight,off[1]+5*c*weight,off[2]+7*w*weight)
        d.hold(hand,orient,left,back)
    return d

def report(d):
    result={k:round(float(v.max()),6) for k,v in d.proof.items()}
    for s,sg in SIDES:
        angular=[]
        for j in ["upperarm_"+s,"lowerarm_"+s,"hand_"+s]:
            m=d.loc[j]
            delta=np.degrees(Rotation.from_matrix(tr(m[:-1])@m[1:]).magnitude())
            angular.append(np.max(delta/np.diff(d.t)/60))
        result[f"delta_{s}"]=round(float(max(angular)),3)
    return result

def make(kind,*,actions_only=False):
    writer=Writer(rig(kind),animation=True)
    writer.doc["asset"]["copyright"]="Vigil. Gait source Ian Mason, 100STYLE CC BY 4.0. Retargeted. See CREDITS."
    records={};proof={}
    def add(key,doll,marks):
        doll.drape()
        if kind in NEW:
            doll.pronate()
        records[key]=marks
        proof[key]=report(doll)
        doll.save(writer,key)
    if kind in NEW:
        for move in [*MOVES[kind](),*extra(kind)]:
            add(move.name,custom(kind,move),move.mark)
        if not actions_only:
            for file in ["moves","clips"]:
                path=model_path(kind,file)
                src=Reader(path)
                m=read(MODELS/SOURCES[kind]/path.with_suffix(".json").name)
                marks=m.get("clips",m)
                for key in src.anims:
                    if key in records:
                        continue
                    if file=="moves":
                        if not key.startswith(("idle","walk","run","sprint","start","stop","turn","pivot","hit_","staggered")):
                            continue
                    elif not key.startswith(("dodge","hit_light","hit_heavy","guard_walk")):
                        continue
                    data=marks.get(key,{})
                    d=carrying(kind,key,src,data)
                    add(key,d,dict(duration=round(float(d.t[-1]),6),loop=False)|data)
    if kind=='martim':
        add('idle',*sentry())
    flask,mark=drink(kind)
    add("flask",flask,mark)
    size=writer.save(OUT/kind/"clips.glb")
    write(OUT/kind/"clips.json",dict(clips=records,fps=60,source="Vigil Armoury"))
    write(QA/(kind+"-motion.json"),proof)
    print(kind,len(records),"clips",size//1024,"KiB")
    for field in ["support_miss","adjustment","lip_miss","hand_l_bend","hand_r_bend","delta_l","delta_r"]:
        entries=sorted([(v.get(field,0.),k) for k,v in proof.items()],reverse=True)
        if entries[0][0]>0:
            print(" ",field,*entries[:3])

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("kinds",nargs="*")
    args=parser.parse_args()
    for k in args.kinds or list(SOURCES):
        make(k)
