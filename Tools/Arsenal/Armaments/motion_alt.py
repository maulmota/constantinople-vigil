"""Bimanual equipment animation baked in the original Vigil bone spaces."""
from actions import *
import fit_mattock as hoe
import fit_crossbow as bow
import fit_codex as book
from scipy.ndimage import gaussian_filter1d
from motion import report

def sampletimes(mark,attack=True,hz=90.):
    duration=mark['duration']
    if attack:
        return timeline(duration,[mark['contact'],mark['activeEnd']],hz=120.,fast=(0.,duration))
    n=max(8,int(np.ceil(duration*hz)))
    return np.linspace(0.,duration,n+1,dtype='<f4').astype(float)

def body(d,q):
    step=None
    if d.kind=='kandelaptes':
        step={'l':vec3(-.013,0,-.073),'r':vec3(.013,0,.039)}
    d.lower(q[:,:3],*q[:,3:7].T,step=step)

def fit_point(d,p,center,side):
    delta=p-center
    limits=d.limits("upperarm_"+side,"lowerarm_"+side,"hand_"+side)
    return center+unit(delta)*np.clip(norm(delta),*limits)[:,None]

def stable_pole(d,side,goal,preferred):
    """Smooth the elbow azimuth in the plane of the hinge without changing reach."""
    shoulder=d.origin('upperarm_'+side)
    axis=unit(goal-shoulder)
    local=mv(tr(d.world['spine_03']),axis)
    pole=mv(tr(d.world['spine_03']),preferred-shoulder)
    candidates=np.arange(72)
    y=(candidates+.5)/72
    pool=vec(np.cos(candidates*2.4)*np.sqrt(1-y*y),y,np.sin(candidates*2.4)*np.sqrt(1-y*y))
    ref=pool[np.argmin(np.max(abs(local@pool.T),axis=0))]
    a=unit(project(ref,local))
    b=np.cross(a,local)
    theta=np.unwrap(np.arctan2(dots(pole,b),dots(pole,a)))
    sigma=.030/np.median(np.diff(d.t))
    smoothed=gaussian_filter1d(theta,sigma,mode='nearest')
    if d.loop:
        if abs(theta[-1]-theta[0])<.05:
            smoothed=gaussian_filter1d(theta,sigma,mode='wrap')
        smoothed[0]=smoothed[-1]=.5*(smoothed[0]+smoothed[-1])
    pole=a*np.cos(smoothed)[:,None]+b*np.sin(smoothed)[:,None]
    return shoulder+mv(d.world['spine_03'],pole)*.25

def both(d,g,offset,front,back,steps=20):
    # Sphere intersections for the two actual wrists. The handholds are
    # defined relative to the trigger or rear hand, never the shoulder.
    k=d.kind
    right=front@palm(k,'r').T
    left=back@palm(k,'l').T
    wr=mv(right,grip(k,'r'))
    wl=mv(left,grip(k,'l'))
    cr=d.prepare_shoulder('r',g)+wr
    cl=d.prepare_shoulder('l',g+offset)+wl-offset
    p=g.copy()
    for _ in range(steps*3):
        p=fit_point(d,p,cr,'r')
        p=fit_point(d,p,cl,'l')
    for s,r,q in [('r',right,p-wr),('l',left,p+offset-wl)]:
        local=mv(r,unit(d.rig.local['middle_01_'+s]))
        e=mv(d.world['spine_03'],vec3(.187 if s=='l' else -.187,-.113,-.113))
        if k=='toxotes':
            elbow=d.origin('upperarm_'+s)+e-.042*local
        else:
            elbow=q-local*.224+mv(d.world['spine_03'],vec3(.122 if s=='l' else -.122,-.036,-.068))
        d.arm(s,q,r,elbow=stable_pole(d,s,q,elbow))
    d.fingers()
    a=d.socket('hand_r',grip(k,'r'))
    b=d.socket('hand_l',grip(k,'l'))
    d.proof['support_miss']=norm(b-a-offset)
    d.proof['adjustment']=norm(g-p)
    return a

def mattock(d,g,frame,span,tracks):
    # Split the rolling grip and the roll of the broad edge. The knuckles
    # wrap cylindrically, so an axial turn leaves every palm centre fixed.
    axis=frame[:,:,1]
    offset=axis*span[:,None]
    mode='wrap' if d.loop else 'nearest'
    def fingers(side,goal,preferred):
        upper=d.prepare_shoulder(side,goal)
        u=goal-upper+mv(d.world['spine_03'],preferred)
        proj=project(u,axis)
        pole=unit(proj)
        for _ in range(6):
            slow=gaussian_filter1d(pole,.019/np.median(np.diff(d.t)),axis=0,mode=mode)
            pole=unit(.5*proj+project(slow,axis))
        if d.loop:pole[-1]=pole[0]=unit(pole[-1]+pole[0])
        return basis(axis,pole)@ry(20. if side=='r' else -20.)
    right=fingers('r',g,vec3(.184,-.088,.231))
    left=fingers('l',g+offset,vec3(-.189,.145,.23))
    p=both(d,g,offset,right,left)
    tracks['primary','rotation']=palm(d.kind,'r')@tr(right)@frame
    return p

def sight(q):
    yaw,loft,roll=q[:,10:13].T
    return ry(yaw)@rx(-loft)@rz(roll)

def arbalest(d,p,F,opening,tracks,strike=0.,tuck=0.):
    movement=rx(opening)
    # Wrap about the two leather posts. The trigger hand closes from the
    # outside of the tiller, without drawing the elbow inside the rib cage.
    setback=mv(tr(d.world['spine_03']),p-d.pos['spine_03'])[:,1]
    high=ramp(setback,-.12,.13)
    roll=20.+35.*high-84.*strike-52.*tuck
    front=F@bow.TRIGGER@ry(roll)
    tracks['primary','rotation']=palm(d.kind,'r')@ry(-roll)@bow.TRIGGER.T
    # As the spanning lever swings down, the wrist rolls around its handle.
    # Turn the palm around the cylindrical pull while the lever opens out
    # beside the hip. This releases the wrist without changing the latch.
    turn=ry(-25.-58.*(opening/bow.LEVER_ANGLE)-113.*strike-32.*tuck)
    back=F@movement@bow.FRONT@turn
    offset=mv(F,bow.PIVOT+mv(movement,bow.GRIP))
    return both(d,p,offset,front,back)

def windlass(t,w,a,n,tracks):
    r=n-a
    latch=a+r*.50
    draw=ramp(t,a+.037*r,latch)
    lift=ramp(t,latch,a+.933*r)
    release=ramp(t,w-.025,w)
    z=bow.NOCK_IN+(bow.NOCK_OUT-bow.NOCK_IN)*release*(1.-draw)
    opening=bow.LEVER_ANGLE*draw*(1.-lift)
    for k,rmat in bow.moving(z,opening).items():tracks[k,'rotation']=rmat
    for k in ('serving','cordR','cordL'):
        tracks[k,'translation']=vec(0.,bow.BOLT_Y,z)
    dog=ramp(t,w-.018,a+.037*r)*(1.-ramp(t,latch,latch+.074*r))
    claw=bow.NOCK_OUT+(bow.NOCK_IN-bow.NOCK_OUT)*draw*(1.-lift)
    tracks['claw','translation']=vec(0.,bow.BOLT_Y-.023+.015*dog,claw)
    # Hold on the service clip above the guide. The flight bolt belongs to
    # simulation from W. Its successor drops into the channel on the last third.
    visible=(t<w-1.e-6)|(t>=a+r*2/3-1.e-6)
    tracks['bolt','scale']=np.repeat(np.where(visible,1.,.00001)[:,None],3,axis=1)
    load=ramp(t,a+r*.665,a+r*.866)
    rise=ramp(t,a+r*.524,a+r*.65)*(1.-load)
    tracks['bolt','translation']=vec(0.,bow.BOLT_Y+.027*rise,z+.028*rise)
    return opening

# Keep the four published rolling clips byte-stable across Python hash seeds.
ROLL_CHANNELS=('upperarm_r','fold_7','upperarm_l','fold_6','lowerarm_l','clavicle_r',
               'clavicle_l','lowerarm_r','hand_r','hand_l','fold_5','fold_1','fold_0','fold_2')

def blend_base(d,src,key,t_src,f):
    original=Doll(d.kind,d.t).read(src,key,t_src)
    for bone in dict.fromkeys((*ROLL_CHANNELS,*original.loc,*d.loc)):
        if bone not in original.loc and bone not in d.loc:continue
        d.loc[bone]=mix_rot(d.loc.get(bone,d.m(I)),original.loc.get(bone,d.m(I)),f)
    for bone in dict.fromkeys((*original.trans,*d.trans)):
        d.trans[bone]=mix(d.trans.get(bone,d.v(d.rig.local[bone])),original.trans.get(bone,d.v(d.rig.local[bone])),f)
    d.fk()

def drawn(d,key,mark,tracks):
    t=d.t
    w,a,n=(mark[k] for k in ('contact','activeEnd','duration'))
    r=n-a
    roll=key.startswith('pinning_roll')
    if key=='stock_strike':
        low=edit(XGUARD,hips=(-.034,.8,-.029),body=(-29,11,-39,3),
                 right=(-.26,1.086,.349),axis=(39,19,-18))
        ram=edit(XGUARD,hips=(.019,.758,.151),body=(19,31,32,1),
                 right=(-.056,1.113,.837),axis=(131,22,-18))
        follow=edit(ram,right=(.098,1.119,.826),axis=(136,24,-23))
        q=smooth_keys(t,[(0,XGUARD),(.44*w,low),(w,ram),(a,follow),(n,XGUARD)])
        opening=np.zeros(len(t))
    elif key=='mark':
        high=edit(XGUARD,right=(-.101,1.296,.397),axis=(0.,8.,-6.))
        q=smooth_keys(t,[(0,XREST),(w,high),(a,XGUARD),(n,XREST)])
        opening=np.zeros(len(t))
    else:
        i={'bolt_1':0,'bolt_2':1,'bolt_3':2,'quarrel':3,'execute':3}.get(key,0)
        start=XUP if key=='quarrel' else XREST
        ready=edit(XGUARD,hips=(-.015,.841,.002),body=(-14,12,-24,-1),
                   right=(-.139,1.194,.327),axis=([2,-3,1,0][i],[1,4,2,-1][i],[4,-7,-3,-2][i]))
        fire=edit(XGUARD,right=(-.083,1.255,.334),axis=(0.,0.,0.))
        if key=='rain':
            ready=edit(ready,right=(-.141,1.257,.411),axis=(2,34,8))
            fire=edit(fire,right=(-.096,1.306,.417),axis=(0,55,2),body=(-13,-6,-15,2))
        pulse=.026+.009*i
        recoil=edit(fire,hips=(-.031,.829,.018),body=(-12,14,-21,-3),
            right=fire[7:10]+[-.022,.013,-pulse],axis=fire[10:13]+[-1.,4.+i,2.])
        # Roll the tiller away from the cheek and open the lever over the
        # right hip. The cocking hand stays on the moving handle throughout.
        rest=edit(XREST,hips=(-.034,.786,-.016),body=(-20,16,-37,-5),
            right=(-.321,.997,.323),axis=(-17,-13,27))
        latch=edit(rest,hips=(-.019,.772,.038),body=(-21,19,-39,-6),
            right=(-.348,.981,.328),axis=(-19,-6,42))
        reseat=edit(XREST,hips=(-.012,.809,.011),body=(-17,13,-32,-2),
            right=(-.334,1.034,.303),axis=(-16,-7,21))
        q=smooth_keys(t,[(0,start),(.55*w,ready),(.93*w,fire),(w,fire),(a,recoil),
                           (a+r*.246,rest),(a+r*.50,latch),(a+r*.766,reseat),(n,XREST)])
        opening=windlass(t,w,a,n,tracks)
    body(d,q)
    p,F=q[:,7:10],sight(q)
    rollup=0.
    if roll:
        sub='roll_shot'+key[len('pinning_roll'):]
        f=1.-ramp(t,.258,.446)
        blend_base(d,Reader(model_path(d.kind,'clips')),sub,np.interp(t,[0,w,n],[0,.48,.945]),f)
        # Cross the stock over the ribs through the shoulder roll. Draw it
        # back to the cheek as soon as the planted knee takes the weight.
        rollup=ramp(t,.0,.079)*(1.-ramp(t,.287,.423))
        spine=d.world['spine_03']
        anchor=d.pos['spine_03']+mv(spine,mix([-.061,-.017,.361],[-.159,.017,.305],rollup))
        bracket=1.-ramp(t,.316,.446)
        p=mix(p,anchor,bracket)
        tuck=spine@ry(32.+42.*rollup)@rx(7.-21.*rollup)@rz(-5.)
        F=mix_rot(F,tuck,bracket)
        poles=[bow.BUTT,bow.MUZZLE,vec3(0,.039,.631)]
        poles.extend([bow.mechanism(bow.NOCK_IN,s)[0] for s in (-1,1)])
        bottom=np.min([mv(F,c)[:,1] for c in poles],axis=0)
        deficit=np.maximum(0,.068-p[:,1]-bottom)
        p[:,1]+=np.maximum(deficit,gaussian_filter1d(deficit,3.)*1.12)
    strike=ramp(t,.32*w,w)*(1.-ramp(t,a,a+.96*r)) if key=='stock_strike' else 0.
    arbalest(d,p,F,opening,tracks,strike,rollup)

def codex(d,p,F,fan,tracks):
    # Through-handle in the left hand. Both boards rotate at the spine.
    # The hinge slides apart slightly in order to close onto the glass stack.
    k=d.kind
    L=F@book.HOLD@palm(k,'l').T
    d.prepare_shoulder('l',p)
    elbow=d.origin('upperarm_l')+mv(d.world['spine_03'],vec3(.235,-.154,-.133))
    d.arm('l',p-mv(L,grip(k,'l')),L,elbow=elbow)
    d.fingers()
    p=d.socket('hand_l',grip(k,'l'))
    for label,s in (('L',1),('R',-1)):
        cover,glass,ink=book.book_frame(s,*fan.T)
        for name,rotation in [('cover',cover),('glass',glass),('folio',ink)]:
            tracks[name+label,'rotation']=rotation
        gap=np.maximum(book.HINGE,.007+book.FOLIO[1]*np.sin(np.deg2rad(fan[:,0])))
        hinge=vec(s*gap,book.SPINE,0.)
        tracks['cover'+label,'translation']=hinge
        if s<0:
            base=p+mv(F,hinge+mv(cover,book.FOLIO))
            plane=F@cover@ink
    return base,plane

def point(d,tip,direction,curl,bank=0.,elevated=True):
    # The light is on the end of the articulated index, never the wrist.
    # The remaining fingers curl first and gradually unroll after release.
    for j,q in handposes().items():
        if not j.endswith('_r'):continue
        factor=(.014 if j.startswith('index') else .73 if j.startswith('thumb') else 1.)
        d.loc[j]=mix_rot(I,qmat(q),np.broadcast_to(curl*factor,(d.n,)))
    d.fk()
    length=mv(tr(d.world['hand_r']),d.socket('index_03_r',book.FINGER)-d.pos['hand_r'])
    normal=np.cross(d.rig.local['index_01_r'],d.rig.local['pinky_01_r'])
    shoulder=d.prepare_shoulder('r',tip)
    # Bringing the book above the belt puts the writing hand across the
    # chest. Keep the elbow below the page and clear of the temple.
    bias=mv(d.world['spine_03'],vec3(-.12,-.28,.178) if elevated else vec3(-.264,-.085,-.053))
    if elevated:
        # As the finger returns to the elevated book, solve for a straight
        # wrist with the fingertip fixed. Blend that relaxed direction out
        # during extension so the original casting line is retained at W.
        line=unit(tip-shoulder)
        dist=norm(tip-shoulder)
        upper=norm(d.rig.local['lowerarm_r'])
        fore=norm(d.rig.local['hand_r'])+norm(length)
        along=np.clip(.5*(dist+(upper*upper-fore*fore)/np.maximum(.001,dist)),-upper,upper)
        lateral=np.sqrt(np.maximum(0.,upper**2-along**2))
        bend=shoulder+line*along[:,None]+unit(project(bias,line))*lateral[:,None]
        direction=mix(unit(direction),unit(tip-bend),.79*(1.-ramp(dist,.26,.54)))
    hand=basis(direction,mv(rz(bank),-Y))@tr(basis(length,normal))
    target=tip-mv(hand,length)
    elbow=d.origin('upperarm_r')+bias
    d.arm('r',target,hand,elbow=stable_pole(d,'r',target,elbow) if elevated else elbow)
    d.fk()
    d.proof['trace_miss']=norm(d.socket('index_03_r',book.FINGER)-tip)

def invocation(d,key,mark,tracks):
    t=d.t
    w,a,n=(mark[k] for k in ('contact','activeEnd','duration'))
    r=n-a
    idle=CREST
    start=[9.,3.,6.]
    folded=[61.,3.,6.]
    if key=='folio_check':
        idle=CGUARD
        prepare=edit(CGUARD,hips=(.04,.775,-.054),body=(-10,13,-17,-6),
                     right=(.18,1.077,.306),axis=(-26.,32.,-9.))
        hit=edit(CGUARD,hips=(.017,.739,.129),body=(-9,29,-18,-5),
                 right=(.066,1.119,.682),axis=(-8.,72.,-3.))
        recoil=edit(hit,right=(.119,1.153,.577),axis=(-14.,61.,-4.))
        q=smooth_keys(t,[(0,idle),(.44*w,prepare),(w,hit),(a,recoil),(n,idle)])
        start=[3.,3.,6.]
        fan=smooth_keys(t,[(0,start),(.47*w,[14.,3.,7.]),(.89*w,folded),
                           (w,folded),(a,[21.,4.,8.]),(n,start)])
    else:
        i={'glyph_1':0,'glyph_2':1,'glyph_3':2,'illuminate':3}.get(key,4)
        raised=key in ('raise_dome','gold_leaf')
        prep=edit(CREST,hips=(.018,.802,-.021),body=(-4,7,11,1),
            right=(.366,1.108,.399),axis=(-13.,37.,-3.))
        cast=edit(CREST,hips=(-.03,.797,.002),body=(-4,9,-10,3),
            right=(.501,1.263,.322),axis=(-8.,43.,-5.))
        follow=edit(cast,hips=(-.021,.78,.014),body=(2,10,-6,1),
                    right=(.535,1.288,.318),axis=(-9.,47.,-4.))
        if key=='palimpsest':
            idle=CUP
            start=[5.,13.,25.]
        if raised:
            cast=edit(cast,hips=(.009,.837,.03),body=(-11,1,-16,-2),right=(.444,1.38,.354),axis=(-16.,49.,2.))
            follow=edit(cast,right=(.482,1.403,.336),axis=(-14.,51.,4.))
        q=smooth_keys(t,[(0,idle),(.43*w,prep),(.61*w,prep),(w,cast),(a,follow),
                           (a+r*.48,edit(CREST,right=(.492,1.253,.319),axis=(-12.,42.,6.))),(n,CREST)])
        flare=[3.,7.+1.45*i,13.+2.75*i]
        fan=smooth_keys(t,[(0,start),(.41*w,[8.,3.,6.]),(.62*w,[8.,3.,6.]),
                          (w,flare),(a,[5.,5.+i,10.+2*i]),(a+r*.46,[14.,4.,8.]),(n,[9.,3.,6.])])
    body(d,q)
    base,plane=codex(d,q[:,7:10],sight(q),fan,tracks)
    readspot=base+mv(plane,vec3(-.117,.004,.049))
    if key=='folio_check':
        high=vec3(-.112,1.258,.489)
        tip=smooth_keys(t,[(0,high),(.43*w,[-.198,1.281,.306]),(w,[-.049,1.205,.639]),
                           (a,[-.183,1.259,.608]),(n,high)])
        direction=d.v([.79,.086,1.])
        point(d,tip,direction,.35,45.)
        return
    # A separate stroke on each cast converges on the same marked initial.
    # When the finger rises the book stays behind the leading hand.
    pathstart=[[-.154,.026,.003],[-.083,.019,-.007],[-.155,.020,.081],
               [-.085,.031,.086],[-.149,.017,-.015]][i]
    trace=smooth_keys(t,[(0,[-.165,.068,.074]),(.22*w,pathstart),
           (.39*w,[-.117,.004,.049]),(.525*w,[-.111+.023*(i%2),.006,.067]),
           (.64*w,[-.144,.038,.08]),(w,[-.142,.061,.011]),(n,[-.165,.068,.074])])
    # Bring the open book down to meet the writing hand, rather than
    # lifting the forearm across the face on entry and recovery.
    reach=ramp(t,0,.379*w)*(1.-ramp(t,a+r*.27,n))
    ink=mix(vec3(.061,1.144,.37),base+mv(plane,trace),reach)
    destination=vec3(-.085,1.30,.62)
    if key=='illuminate':destination=vec3(-.112,1.22,.68)
    if key in ('raise_dome','gold_leaf'):destination=vec3(-.14,1.672,.445)
    bend=(.11 if i==1 else -.11)
    hand=smooth_keys(t,[(0,[-.113,1.214,.355]),(.61*w,[-.061,1.312,.481]),
                     (.78*w,destination+[bend,.043,-.081]),(w,destination),
                     (a,destination+[-.044,.023,.043]),(a+r*.42,[-.181,1.253,.479]),(n,[-.1,1.217,.358])])
    cast=ramp(t,.48*w,.949*w)*(1.-ramp(t,a+r*.233,n))
    direction=mix([1.,-.29,.33],[.552,.153,1.],cast)
    if key=='illuminate':direction=mix(direction,[.374,-.085,1.],cast)
    if key in ('raise_dome','gold_leaf'):direction=mix(direction,[.46,.658,.58],cast)
    # Sweep the hand out in an arc clear of the chin before each release.
    out=Z*(cast*(1.-cast)*.392)[:,None]
    point(d,mix(ink,hand,cast)+out,direction,.77-.50*cast,12.+18.*cast)
    d.proof['ink_miss']=norm(readspot-d.socket('index_03_r',book.FINGER))

def attack(weapon,key,mark):
    kind=HELD[weapon]
    t=sampletimes(mark)
    d=Doll(kind,t)
    tracks={}
    if weapon=='mattock':
        q=cuts(key,mark,t)
        body(d,q)
        mattock(d,q[:,7:10],aim(*q[:,10:13].T),q[:,19],tracks)
    elif weapon=='crossbow':
        drawn(d,key,mark,tracks)
    else:invocation(d,key,mark,tracks)
    fabric(d,weapon,key)
    d.pronate()
    return d,tracks

def fabric(d,weapon,key):
    d.drape()
    if weapon in ('crossbow','codex') and not key.startswith('pinning_roll'):
        original=d.kind
        d.kind='melodos' if weapon=='crossbow' else 'alchemist'
        d.drape()
        d.kind=original
        for i in range(8):
            k=f'fold_{i}'
            weight=.78 if weapon=='crossbow' else 1.
            d.trans[k]=mix(d.rig.local[k],d.trans[k],weight)
            d.loc[k]=mix_rot(I,d.loc[k],weight)
            if weapon=='codex':
                # The original two-layer apron binds to eight secondary
                # panels. Their roots lift over the knee and their lower
                # edges settle back onto the calves.
                upper=f'sway_skirt_cloth_{i}_a'
                lower=f'sway_skirt_cloth_{i}_b'
                d.loc[upper]=mix_rot(I,d.loc[k],.75)
                d.loc[lower]=mix_rot(I,tr(d.loc[k]),.36)
                d.trans[lower]=d.rig.local[lower]+(d.trans[k]-d.rig.local[k])*.26
                del d.trans[k],d.loc[k]
    if weapon=='mattock':
        # A planted stroke has no source cloth motion to blend with. Recover
        # the entire calculated knee envelope from the inherited 38% layer.
        for k in (f'fold_{i}' for i in range(8)):
            d.trans[k]=mix(d.rig.local[k],d.trans[k],.938/.38)
            d.loc[k]=Rotation.from_rotvec(Rotation.from_matrix(d.loc[k]).as_rotvec()*(.938/.38)).as_matrix()
    d.fk()

def floor_frame(F,p,m,inset):
    # Sweep the distal marker backward to the boundary of a plane. This
    # keeps the entire haft rigid as it tips away from a rolling shoulder.
    beam=mv(F,m)
    sine=beam[:,1]/norm(m)
    desired=np.clip((inset-p[:,1])/norm(m),-.999,.98)
    turn=np.maximum(0.,np.arcsin(desired)-np.arcsin(np.clip(sine,-1.,1.)))
    along=unit(np.cross(beam,Y))
    return Rotation.from_rotvec(along*turn[:,None]).as_matrix()@F

def carrier(d,weapon,key):
    t=d.t
    u=t/t[-1]
    pulse=np.sin(TAU*u)
    wave=np.cos(TAU*u)
    tremor=np.sin(2*TAU*u)
    tracks={}
    guarded=key.startswith(('guard','perfect_guard'))
    charge=key=='charge'
    running=key.startswith(('run','sprint','dodge'))
    fall=key.startswith(('death','knockdown','get_up'))
    stoop=key.startswith(('down','revive','rise','staggered'))
    guide=REST[weapon].copy()
    if key=='idle':
        guide={'mattock':edit(MREST,right=(-.247,.936,.353),axis=(51,23,-53)),
               'crossbow':edit(XREST,right=(-.313,.971,.270),axis=(-9,-13,11)),
               'codex':edit(CREST,right=(.446,1.176,.285),axis=(-13,41,8))}[weapon]
    if running:
        guide={'mattock':edit(MREST,right=(-.231,1.085,.367),axis=(58,25,-53),span=.465),
               'crossbow':edit(XREST,right=(-.259,1.079,.293),axis=(-6,-10,17)),
               'codex':edit(CREST,right=(.389,1.175,.279),axis=(-13,42,5))}[weapon]
    if charge:guide=CHARGE[weapon]
    elif guarded:guide=GUARD[weapon]
    elif fall or stoop:
        if weapon=='codex':guide=edit(CREST,right=(.168,1.008,.366),axis=(-14,23,4))
        if weapon=='crossbow':guide=edit(XREST,right=(-.173,1.027,.325),axis=(19,-16,-11))
    q=np.broadcast_to(guide,(d.n,20)).copy()
    if key in ('guard_raise','guard_lower'):
        f=ramp(t,0,t[-1])
        q=mix(REST[weapon],guide,f if key=='guard_raise' else 1.-f)
    q[:,7]+=pulse*.007
    q[:,8]+=wave*.008
    q[:,9]+=.004*tremor
    q[:,10]+=1.4*pulse
    q[:,11]+=1.7*wave
    q[:,12]+=.8*tremor
    if key in ('guard','charge','perfect_guard','guard_raise','guard_lower'):
        q[:,0]+=.006*pulse
        q[:,1]+=.005*wave
        q[:,4]+=1.1*wave
        q[:,5]+=1.8*pulse
        if key=='perfect_guard':
            repel=ramp(t,0,.125)*(1.-ramp(t,.158,t[-1]))
            q[:,2]+=.052*repel
            q[:,4]+=4.*repel
            q[:,8]+=.052*repel
            q[:,9]+=.103*repel
        body(d,q)
        fabric(d,weapon,key)
        p=q[:,7:10].copy()
        T=d.m(I)
    else:
        # Take the step, turn and fall without any source-model prop sockets.
        # The upper body retains the donor's line of action. The lock is
        # carried in that frame, with a small inertial lag behind the chest.
        spine=d.world['spine_03']
        rest={'mattock':ry(-23.)@rx(14.)@rz(-6.),'crossbow':ry(-41.)@rx(8.)@rz(-7.),
              'codex':ry(10.)@rx(11.)@rz(2.)}[weapon]
        bias={'mattock':1.049,'crossbow':1.081,'codex':1.018}[weapon]
        relative=spine@rest.T
        T=relative if fall else mix_rot(I,relative,.75 if not stoop else .64)
        p=d.pos['spine_03']+mv(T,q[:,7:10]-vec3(0,bias,-.01))
        if guarded:
            brace=ramp(u,0,.16)*(1.-ramp(u,.25,.91))
            p+=mv(T,vec(-.024*brace,.024*brace,-.061*brace))
        if fall:
            p[:,1]=np.maximum(p[:,1],.219)
    # The original back-hit fatality lands face down. Move the hands past the
    # temples before the chest touches stone. Clamping an object beneath a
    # prone body would make its wrists point into the chest.
    prone=ramp(u,.196,.66) if key=='death_back' else np.zeros(d.n)
    spine=d.world['spine_03']
    def pushed(F,offset,rot):
        if key!='death_back':return p,F
        return mix(p,d.pos['spine_03']+mv(spine,vec3(*offset)),prone),mix_rot(F,spine@rot,prone)
    if weapon=='mattock':
        F=T@aim(*q[:,10:13].T)
        p,F=pushed(F,(-.234,.58,.035),basis(X,-Z))
        p[:,1]=np.maximum(p[:,1],.19)
        for m in (hoe.TIP,hoe.PEAK,Y*1.282):
            F=floor_frame(F,p,m,.057)
        mattock(d,p,F,q[:,19],tracks)
    if weapon=='crossbow':
        F=T@sight(q)
        p,F=pushed(F,(-.067,.422,.034),rx(-85.))
        if fall or stoop:
            F=floor_frame(F,p,bow.MUZZLE,.144)
            support=[bow.BUTT,bow.MUZZLE,vec3(0,.039,.631)]
            support.extend([bow.mechanism(bow.NOCK_IN,s)[0] for s in (-1,1)])
            p[:,1]+=np.maximum(.0,.066-p[:,1]-np.min([mv(F,c)[:,1] for c in support],axis=0))
        arbalest(d,p,F,np.zeros(d.n),tracks)
    if weapon=='codex':
        F=T@sight(q)
        p,F=pushed(F,(.497,.373,.054),rx(-79.))
        if charge:fan=vec(5.+pulse,13.+1.5*wave,25.+1.8*pulse)
        elif guarded:fan=vec(3.+pulse,3.+wave*.0,6.+wave*.0)
        elif running or fall:fan=vec(31.+1.6*pulse,3.+wave*.0,6.+wave*.0)
        else:fan=vec(9.+pulse,3.35+.35*wave,7.+.42*pulse)
        p[:,1]=np.maximum(p[:,1],.245)
        codex(d,p,F,fan,tracks)
        tip=p+mv(T,vec(-.386+.008*pulse,-.101+.006*wave,.073+.016*tremor))
        direction=mv(T,vec3(1.,-.26,.269))
        if guarded:
            tip=p+mv(T,vec3(-.484,-.022,.068))
            direction=mv(T,vec3(.612,.14,.934))
        if running or fall or stoop:
            tip=p+mv(T,vec3(-.301,.068,.071) if running else vec3(-.342,.098,.008))
            direction=mv(T,vec3(.652,-.182,.71))
        if key=='death_back':
            tip=mix(tip,d.pos['spine_03']+mv(spine,vec3(-.458,.624,.12)),prone)
            direction=mix(direction,mv(spine,vec3(-.107,.93,.42)),prone)
        point(d,tip,direction,.72+.063*wave,10.,elevated=not(fall or stoop))
    return tracks

class Master:
    def __init__(self,weapon):
        self.weapon=weapon
        self.kind=HELD[weapon]
        self.folder=folder(weapon)
        w=self.writer=Writer(rig(self.kind),animation=True)
        w.joints=list(w.joints)
        w.doc['asset']['copyright']='Vigil. Gait source Ian Mason, 100STYLE CC BY 4.0. Retargeted. See CREDITS.'
        spec=self.spec=read(self.folder/'grips.json')
        self.records={}
        self.pr={}
        for k,s in spec.items():
            if not isinstance(s,dict) or 'bone' not in s:continue
            name=prop_bone(k)
            node=dict(name=name,translation=s['offset'],rotation=s['rotation'],scale=s['scale'])
            idx=w.add('nodes',node)
            assert idx==len(w.joints)
            w.joints.append(name)
            w.doc['nodes'][w.joints.index(s['bone'])].setdefault('children',[]).append(idx)

    def add(self,key,mark,d,tracks):
        w=self.writer
        self.records[key]=mark
        self.pr[key]=report(d)
        local={k:v for k,v in d.loc.items() if k not in self.spec['gripPose']}
        w.add_clip(key,d.t,local,d.trans)
        a=w.doc['animations'][-1]
        for (k,path),val in tracks.items():
            arr=qtrack(val) if path=='rotation' else val
            assert np.isfinite(arr).all()
            assert len(arr)==len(d.t)
            single=np.max(np.abs(arr-arr[:1]))<1.e-7
            idx=w.joints.index(prop_bone(k))
            a['channels'].append(dict(sampler=len(a['samplers']),target=dict(node=idx,path=path)))
            a['samplers'].append(dict(input=w.acc(d.t[:1] if single else d.t,cache=True),
                output=w.acc(arr[:1] if single else arr,cache=True)))
    def actions(self):
        for key,mark in details(self.weapon):
            self.add(key,mark,*attack(self.weapon,key,mark))
    def movement(self):
        for key,src,mark in donors(self.weapon):
            if key in self.records:continue
            keep=('duration','loop','footL','footR','speed','travel','contact','activeEnd')
            mark={k:v for k,v in mark.items() if k in keep}
            d=Doll(self.kind,sampletimes(mark,False,120. if key.startswith(('dodge','death','hit_','knockdown','get_up')) else 60.),loop=mark.get('loop',False))
            if key not in ('guard','charge','perfect_guard','guard_raise','guard_lower'):
                d.read(src,key)
            tracks=carrier(d,self.weapon,key)
            d.pronate()
            self.add(key,dict(mark),d,tracks)
        if 'perfect_guard' not in self.records:
            mark=dict(duration=.42,contact=.125,activeEnd=.186,loop=False)
            d=Doll(self.kind,sampletimes(mark))
            tracks=carrier(d,self.weapon,'perfect_guard')
            d.pronate()
            self.add('perfect_guard',mark,d,tracks)
    def save(self):
        size=self.writer.save(self.folder/'clips.glb')
        write(self.folder/'clips.json',dict(clips=self.records,fps=60,source='Vigil Armoury'))
        write(CHECK/(self.weapon+'-motion.json'),self.pr)
        print(self.weapon,len(self.records),'clips',size//1024,'KiB')
        for field in ['support_miss','adjustment','hand_l_bend','hand_r_bend','delta_l','delta_r']:
            entries=sorted([(v.get(field,0.),k) for k,v in self.pr.items()],reverse=True)
            print(' ',field,*entries[:4])

if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('sets',nargs='*')
    ap.add_argument('--actions-only',action='store_true')
    opts=ap.parse_args()
    for weapon in opts.sets or HELD:
        master=Master(weapon)
        master.actions()
        if not opts.actions_only:master.movement()
        master.save()
