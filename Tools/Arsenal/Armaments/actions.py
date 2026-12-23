"""Arena action timings and full-body controls for the three returning weapon sets.

Keys in ticks. Arc endpoints correspond to the first and last live damage samples.
Every frame describes the actual handhold, independent of the original item sockets.
"""
from armswork import *

M=[
 ('mattock_1',18,9,18),('mattock_2',17,9,18),('mattock_3',22,11,23),
 ('mattock_heavy',30,7,31),('mattock_check',12,6,17),('shoulder_break',12,16,20)]
XW=[
 ('bolt_1',12,2,34),('bolt_2',11,2,33),('bolt_3',15,2,36),
 ('quarrel',24,3,42),('stock_strike',10,6,18),('pinning_roll',27,2,34)]
C=[
 ('glyph_1',13,3,16),('glyph_2',12,3,16),('glyph_3',18,3,20),
 ('palimpsest',27,4,30),('folio_check',13,6,17),('illuminate',14,1,23)]
SETS={'mattock':M,'crossbow':XW,'codex':C}
SPECIALS={'mattock':['execute','execute_close','plant_standard','harvest'],
          'crossbow':['execute','mark','rain'],'codex':['execute','gold_leaf','raise_dome']}
ROLES=('dodge','guard','perfect_guard','charge','hit_','staggered','death','revive','rise','down',
       'knockdown','get_up','turn_','pivot_','start_','stop_','walk','run','idle','strafe','sprint','taunt')

def donors(weapon):
    seen=set()
    kind=HELD[weapon]
    for f in ('moves','clips'):
        path=model_path(kind,f)
        src=Reader(path)
        doc=read(MODELS/kind/(path.stem+'.json'))
        for key,mark in doc.get('clips',doc).items():
            if not key.startswith(ROLES) or key in seen or key not in src.anims:continue
            seen.add(key)
            yield key,src,mark

def details(weapon):
    for key,w,a,r in SETS[weapon]:
        names=[key] if key!='pinning_roll' else [key+s for s in ('','_l','_r','_b')]
        for name in names:
            m=dict(duration=(w+a+r)/60,contact=w/60,activeEnd=(w+a)/60,loop=False)
            if key=='pinning_roll':
                m['travel']={'':[0.,4.],'_l':[4.,0.],'_r':[-4.,0.],'_b':[0.,-4.]}[name[len(key):]]
            yield name,m
    k=HELD[weapon]
    path=model_path(k,'clips')
    doc=read(MODELS/k/(path.stem+'.json'))
    for key in SPECIALS[weapon]:
        mark=doc.get('clips',doc)[key]
        yield key,{k:mark[k] for k in ('duration','contact','activeEnd','loop')}

# Anatomical offset guides transferred to locomotion in each actor's chest frame.
MREST=pose((-.015,.833,-.02),(-15,12,-23,-3),(-.215,1.022,.36),(58,32,-56),span=.433)
MGUARD=pose((-.025,.794,.031),(-9,20,-11,-2),(-.209,1.16,.462),(81,13,-65),span=.455)
MUP=pose((.026,.832,-.052),(-18,-8,-26,3),(-.226,1.491,.304),(16,78,-23),span=.394)
XREST=pose((-.014,.848,-.019),(-14,9,-29,-2),(-.298,1.050,.292),(-13,-8,12))
XGUARD=pose((-.023,.831,.035),(-11,18,-19,-3),(-.103,1.255,.334),(0,0,-1))
XUP=pose((-.04,.819,.05),(-11,20,-20,-4),(-.088,1.26,.336),(0,1.,-1.))
CREST=pose((.022,.819,-.011),(-3,4,7,0),(.447,1.245,.297),(-11,45,7))
CGUARD=pose((.01,.78,.035),(-12,12,-16,-3),(.372,1.280,.421),(-14,64,1))
CUP=pose((.043,.796,-.036),(-4,1,6,0),(.47,1.309,.307),(-17,47,4))
REST={'mattock':MREST,'crossbow':XREST,'codex':CREST}
GUARD={'mattock':MGUARD,'crossbow':XGUARD,'codex':CGUARD}
CHARGE={'mattock':MUP,'crossbow':XUP,'codex':CUP}

def cuts(key,mark,t):
    w,a,n=(60*mark[k] for k in ('contact','activeEnd','duration'))
    end=a-1
    idle=MREST
    if key in ('mattock_1','mattock_2','mattock_3','harvest'):
        idx=('mattock_1','mattock_2','mattock_3','harvest').index(key)
        sign=[1.,-1.,1.,-1.][idx]
        arc=[126.,145.,156.,163.][idx]
        def stroke(v):
            u=v*.5+.5
            h=[.812,.818,.722,.79][idx]
            lean=[30.,31.,42.,33.][idx]+(1-v*v)*3.
            angle=v*sign*.5*arc
            offset=ry(angle)
            hand=offset@vec3(-.133,[1.151-.12*u,1.046+.097*u,.857-.052*u,.96+.15*u][idx],[.560,.582,.657+.018*u,.528][idx])
            hip=offset@vec3(.021,h,[.155,.168,.234,.145][idx])
            return pose(hip,(angle*.48-12,lean,angle*.85-16,-7*sign*v),
                        hand,(angle+[ -5.66,18.68,-4.83,18.1 ][idx],[-2,4,-8,8][idx]+(1-u)*5.,[68,-73,59,-51][idx]),
                        span=[.344,.344,.307,.361][idx]+.003*v*v)
        head=stroke(-1)
        beta=sign*arc*.5
        loaded=edit(head,hips=ry(-beta)@vec3(.018,.806,.081),body=(-beta*.48-9,13,-beta*.91-15,-6*sign),
                    right=ry(-beta)@vec3(-.116,1.201,.455),axis=(-beta-13*sign,20,56*sign),span=.365)
        follow=edit(stroke(1),hips=ry(beta)@vec3(.029,.776,.117),body=(beta*.49-9,23,beta*.96-14,6*sign),
                    right=ry(beta)@vec3(-.132,.965,.454),axis=(beta+sign*12,-2,sign*58),span=.371)
        gather=edit(idle,hips=(-.021,.835,.004),body=(-16*sign,11,-34*sign-14,2*sign),
                    right=ry(-.51*beta)@vec3(-.12,1.123,.403),axis=(-beta*.57,18.,sign*28.),span=.35)
        keys=[(0,idle),(.4*w,gather),(.69*w,loaded)]
        keys.extend((k,stroke((k-w)*2./(end-w)-1.)) for k in np.linspace(w,end,11))
        settle=edit(idle,hips=(.015,.796,.035),body=(7*sign-13,15,beta*.43-14,1),
                    right=ry(.46*beta)@vec3(-.145,1.,.36),axis=(beta*.51,6,sign*38),span=.355)
        keys.extend([(end+(n-end)*.28,follow),(end+(n-end)*.64,settle),(n,idle)])
    elif key in ('mattock_heavy','execute','execute_close'):
        loaded=edit(MUP,hips=(.028,.862,-.067),body=(-17,-13,-24,7),
                    right=(-.274,1.536,.30),axis=(-18,100,-10),span=.409)
        descend=pose((-.017,.8,.042),(-8,20,-12,4),(-.183,1.327,.608),(-6,28,-4),span=.37)
        hit=pose((-.017,.623,.234),(-9,47.2,-16,4.3),(-.1063,.6786,.6593),(6.1233,-21.275,0.),span=.31)
        if key.startswith('execute'):
            hit=edit(hit,right=(-.108,.854,.556),axis=(4.2,-18.,0.),body=(-7,42,-12,4))
            if key=='execute_close':
                hit=edit(hit,hips=(-.026,.697,.089),right=(-.143,.908,.383),axis=(8.,-26.,0.),
                         body=(-11,32,-15,6),span=.377)
        recoil=edit(hit,hips=(-.016,.697,.132),body=(-9,41,-15,1),
                    right=(-.12,hit[8]+.064,hit[9]-.057),axis=(5.,hit[11]+5.,1.))
        keys=[(0,idle),(.42*w,MUP),(.66*w,loaded),(.84*w,descend),(w,hit),
              (w+1.6,hit),(w+.76*(a-w),recoil),(a+.12*(n-a),edit(hit,right=recoil[7:10],axis=(6.,hit[11]+3.,1.))),
              (a+.55*(n-a),edit(idle,right=(-.22,.966,.41),axis=(24.,7.,-17.))),(n,idle)]
        if key=='mattock_heavy':
            # Sink the left hip against the planted foot. Angle the shaft
            # around the existing contact instead of sliding the tip.
            tip=hit[7:10]+aim(*hit[10:13])@vec3(0.,1.174,.269)
            angle=(14.,-20.,0.)
            palm=tip-aim(*angle)@vec3(0.,1.174,.269)
            sink=edit(hit,hips=(.154,.623,.234),body=(-9,54.,-30,4.3),right=palm,axis=angle)
            descend=edit(descend,hips=(.058,.79,.058),right=(-.271,1.288,.607),axis=(-4.,31.,-2.))
            strip=edit(sink,hips=(.076,.668,.207),body=(-13.,46.,-34.,1.),
                       right=(-.302,.75,.549),axis=(4.,-17.,9.))
            pull=edit(sink,hips=(-.014,.716,.117),body=(-15.,38.,-35.,-.4),
                      right=(-.337,.84,.497),axis=(-13.,-14.,18.),span=.343)
            return_to_guard=edit(idle,right=(-.266,.97,.38),axis=(5.,6.,-17.))
            keys=[(0,idle),(.42*w,MUP),(.66*w,loaded),(.84*w,descend),(w,sink),
                  (w+1.6,sink),(w+5.4,strip),(w+10.6,pull),(a+.60*(n-a),return_to_guard),(n,idle)]
    elif key=='mattock_check':
        ready=edit(MGUARD,right=(-.25,1.171,.34),body=(-21,14,-33,1),axis=(61.,12.,-63.))
        jab=pose((.026,.782,.106),(1,32,-7,0),(-.212,1.099,.671),(71,3,-72),span=.459)
        keys=[(0,MGUARD),(.46*w,ready),(w,jab),(end,edit(jab,axis=(80.,6.,-67.))),(n,MGUARD)]
    elif key=='shoulder_break':
        gather=edit(MGUARD,hips=(-.024,.719,-.093),body=(-18,31,-29,-7),
                    right=(-.284,.982,.394),axis=(81,32,-72))
        brace=pose((-.023,.683,.148),(-16,39,-32,-12),(-.318,.883,.488),(74,35,-66),span=.498)
        pop=pose((-.006,.824,.09),(-13,21,-22,-8),(-.229,1.214,.496),(74,24,-50),span=.489)
        keys=[(0,idle),(.55*w,gather),(w,brace),(w+(end-w)*.63,edit(brace,right=(-.293,.934,.493))),
              (end,pop),(a+.19*(n-a),edit(pop,axis=(61.,46.,-49.))),(n,idle)]
    elif key=='plant_standard':
        high=edit(MUP,axis=(5.,84.,-27.),right=(-.25,1.393,.32))
        low=edit(MGUARD,axis=(11.,83.,-24.),right=(-.187,.826,.451),body=(-6,29,-6,-4))
        keys=[(0,idle),(.52*w,high),(w,low),(a,low),(n,idle)]
    else:raise ValueError(key)
    return smooth_keys(t*60.,keys)
