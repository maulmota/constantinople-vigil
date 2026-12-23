"""Rowing, gate calls and reactions. The four active times are in marine.ACTIONS."""
from marine import *

# Each side has independent catch angle, elevation, roll about the stem,
# signal angle, furl and cloth flutter. Tilt is positive towards the water.
NEUTRAL=V(*REST,-33,48,0)
STAND=V(6.5,0,0,4,0,0,0,0,0,0) # torso xyz, head xyz, mantle, keel xz, lag
DIP=V(CATCH,TOUCH,0,-70,78,0)
HELD=V(70,9,64,8,5,0)
TRANSIT=V(10,6,4.3,5,-10,-5,-3,0,0,0)

def tracks(*keys):
    t,q=zip(*keys)
    return PchipInterpolator(t,np.array(q),axis=0)

@lru_cache(None)
def gate(end):
    # Port describes the blade that makes room for the player. At the
    # changeover one shaft bears the weight as the other side feathers.
    safe0=DIP if end else NEUTRAL
    low0=HELD if end else NEUTRAL
    p0=TRANSIT*V(1,-1,-1,1,-1,-1,1,1,1,1) if end else STAND
    up=[
      (0.,safe0),(.056,safe0),(.162,(60,-10,28,-15,41,-11)),
      (.262,(63,5.6,50,2,28,-8)),(.405,(67,10,67,28,12,-8)),(.601,(71,13,86,37,1,12)),
      (.804,(68,15,81,34,0,-9)),(1.046,(67,16.5,84,36,2,8)),
      (1.168,(67,16.5,84,36,2,-3)),(1.25,(66,16.5,81,35,1,9)),
      (1.333,(66,15,77,32,1,-9)),(1.40,(67,13,71,26,2,3))]
    down=[
      (0.,low0),(.066,low0),(.223,(76,-9,25,-44,59,6)),
      (.415,(71,-8,3,-71,76,3)),(.708,(58,-5,-3,-74,81,-1)),
      (1.023,(50,-.4,-5,-68,77,-3)),(1.097,(49,1.1,-4,-69,78,4)),
      (1.156,(52,-2.3,0,-70,78,4)),(1.214,(56,-16.8,0,-70,78,-4)),
      (1.25,DIP),(1.40,DIP)]
    pilot=[
      (0.,p0),(.077,p0),(.196,(7,5,2,4,15,-5,5,0,0,-4)),
      (.414,(3,9,0,2,13,-4,7,-.6,-.44,5)),
      (.757,(.4,12,-4,3,1,2,4,-1.,-.5,2)),
      (1.03,(-2,13,-6,3,-9,4,0,-1.,-.5,0)),
      (1.114,(-1.,14,-5,4,-13,5,-6,-.34,-.22,0)),
      (1.25,(10,9,6.8,6,-15,-6,-11,0,0,-9)),
      (1.31,(13,6,7.3,11,-16,-8,-9,0,0,10)),
      (1.40,(11,5,5.1,7,-13,-6,0,0,0,3))]
    if not end:
        up.extend([(1.487,HELD),(1.50,HELD)])
        down.append((1.50,DIP))
        pilot.extend([(1.487,TRANSIT),(1.50,TRANSIT)])
    else:
        up.extend([(1.59,(64,-13,30,-51,57,-12)),(1.85,(60,-24,4,-72,75,5)),
                   (2.21,(61,-23,7,-72,73,0)),(2.74,(67,-16,9,-40,44,2)),
                   (2.96,NEUTRAL),(3.,NEUTRAL)])
        down.extend([(1.597,DIP),(1.83,(59,-24,1,-70,75,3)),(2.14,(60,-24,1,-68,76,5)),
                     (2.70,(65,-17,8,-42,49,3)),(2.96,NEUTRAL),(3.,NEUTRAL)])
        pilot.extend([(1.66,(19,1,3,12,-6,-3,-7,0,0,0)),
                      (1.87,(21,-1,.9,16,-3,2,-13,.57,0,-8)),
                      (2.18,(18,0,-1,9,-2,0,4,.19,-.3,4)),
                      (2.66,(8,0,-.4,2,0,-1,5,0,0,-4)),
                      (2.957,STAND),(3.,STAND)])
    return tracks(*up),tracks(*down),tracks(*pilot)

@lru_cache(None)
def breaker():
    # The two blades show their full breadth in the high catch. Both
    # signals stay furled, unlike the single raised side in the gates.
    o=tracks((0.,NEUTRAL),(.151,(82,-20,2,-63,74,4)),(.352,(88,-18,8,-71,81,2)),
       (.689,(77,3,2,-69,78,7)),(1.024,(64,16,0,-69,78,-4)),
       (1.216,(61,17,0,-70,78,4)),(1.249,(60,15.5,0,-70,78,1)),
       (1.316,(59,-2,0,-70,78,-6)),(1.368,(CATCH,-19.2,0,-70,78,-3)),
       (1.40,DIP),(1.55,DIP),(1.686,(61,-19,2,-75,79,8)),
       (1.973,(63,-22,2,-72,73,-4)),(2.306,(72,-14,9,-48,61,8)),
       (2.69,NEUTRAL),(2.75,NEUTRAL))
    p=tracks((0.,STAND),(.235,(19,0,0,6,0,0,-11,.8,0,-4)),
       (.546,(9,0,0,3,0,0,5,-.09,0,0)),(1.047,(-3,0,0,3,0,0,9,-2,0,7)),
       (1.264,(-4,0,0,6,0,0,-6,-1.5,0,-2)),
       (1.40,(18,0,0,5,0,0,-20,0,0,-10)),
       (1.476,(24,0,0,14,0,0,-16,0,0,13)),
       (1.57,(21,0,0,16,0,0,-6,0,0,3)),
       (1.68,(15,0,0,10,0,0,8,1.2,0,-5)),
       (1.988,(17,0,0,8,0,0,-3,.7,0,3)),
       (2.40,(7,0,0,2,0,0,6,0,0,-4)),(2.72,STAND),(2.75,STAND))
    return o,p

@lru_cache(None)
def scull():
    # Build the active arc explicitly and preserve its incoming and outgoing
    # tangent at the two contacts. Its moving centre is the oarlock itself.
    cross=[(1.05+i/60.,(15.+4.5*i,SCULL,2,-59,66,0)) for i in range(31)]
    o=tracks((0.,NEUTRAL),(.10,(73,-9,38,-42,54,-8)),
       (.371,(43,4,76,-52,65,7)),(.723,(16,1,28,-58,67,-4)),
       (.924,(5,-8,1,-58,66,0)),(1.,(6.5,SCULL,2,-59,66,0)),*cross,
       (1.603,(159.,-12,9,-47,62,8)),(1.705,(161.,-6,43,-37,54,-7)),
       (1.917,(150.,-2,81,-42,55,5)),(2.288,(103,1,78,-42,52,6)),
       (2.602,(65,-9,28,-32,49,3)),(2.718,NEUTRAL),(2.75,NEUTRAL))
    p=tracks((0.,STAND),(.189,(12,0,0,5,0,0,-7,.7,0,6)),
       (.61,(-4,0,0,12,0,0,6,-.5,0,4)),(.985,(-6,0,0,14,0,0,-3,0,0,0)),
       (1.10,(-4.,0,0,11,0,0,-12,0,0,-5)),
       (1.315,(7,0,0,4,0,0,-15,0,0,3)),(1.55,(22,0,0,1,0,0,-14,0,0,9)),
       (1.70,(24,0,0,7,0,0,-5,.4,0,2)),
       (1.937,(20,0,0,6,0,0,4,.7,0,-5)),
       (2.324,(10,0,0,4,0,0,6,.34,0,2)),(2.718,STAND),(2.75,STAND))
    return o,p

@lru_cache(None)
def rowing():
    # During the drive cancel the exact 2.4 m/s forward speed of the root.
    # A viewer beside the boat sees two toes drawing outward through water
    # and back in again without either blade sliding ahead of its catch.
    travel=56*SPEED/60
    span=sqrt(OUTBOARD**2-LOCK_Y**2)
    drive=[((11+i)/60.,(90.-degrees(asin((.5*travel-i*SPEED/60.)/span)),TOUCH,0.,-43.,59.,0.))
           for i in range(57)]
    o=tracks((0.,(59,-8,57,-29,48,5)),(.081,(53,-15,21,-35,55,-5)),*drive,
       (1.195,(124,-20,18,-43,59,5)),(1.323,(104,1,82,-36,56,6)),
       (1.444,(71,-2,76,-27,45,8)),(1.5,(59,-8,57,-29,48,5)))
    p=tracks((0.,(2,0,0,6,0,0,5,-.5,0,-7)),(.168,(-3,0,0,10,0,0,-8,0,0,-2)),
       (.477,(2,0,0,9,0,0,-9,0,0,0)),(1.12,(17,0,0,1,0,0,-8,0,0,7)),
       (1.242,(15,0,0,4,0,0,-1,.6,0,6)),(1.50,(2,0,0,6,0,0,5,-.5,0,-7)))
    return o,p

def states(name,t,u):
    if name.startswith('sounder_p') or name.startswith('sounder_star'):
        safe=1 if name.startswith('sounder_p') else -1
        rise,drop,motion=gate(name.endswith('_end'))
        state=motion(t)*V(1,safe,safe,1,safe,safe,1,1,safe,1)
        groups={safe:rise(t),-safe:drop(t)}
        return groups,state
    if name in ('sounder_breaker','sounder_scull','walk'):
        o,p={'sounder_breaker':breaker,'sounder_scull':scull,'walk':rowing}[name]()
        return {-1:o(t),1:o(t)},p(t)
    if name=='idle':
        a=u*tau
        motion=STAND+V(1.6*sin(a),2.1*sin(a),.68*sin(2*a),-.77*sin(2*a),
                9.*sin(a)*cos(a*.5)**2,-1.7*sin(a),3.*sin(a),.43*sin(2*a),.38*sin(a),2.4*sin(a))
        both={s:NEUTRAL+V(s*2.7*sin(a),1.9*sin(a)-s*1.7*sin(2*a),
                4.3*sin(a)+3.1*s*sin(2*a),4.*sin(2*a)+3.1*s*sin(a),
                11.*sin(a)+3.*s*sin(2*a),14.*sin(a)+5.*s*sin(2*a)) for k,s in SIDES}
        return both,motion
    if name in ('hit_light','hit_heavy'):
        heavy=name=='hit_heavy'
        t0=.25 if heavy else .32
        w=(pulse(u,t0,t0,1.-t0)-.312*pulse(u,.71,.32,.29))*(1. if heavy else .64)
        recoil=pulse(u,.18,.18,.53)*(1 if heavy else .6)
        p=STAND+V(-10*w,8*w,6*w,-5*recoil,6*recoil,-7*w,9*w,-2*w,1.1*w,14*w)
        both={s:NEUTRAL+V(6*s*w,-9*s*w,-8*w,-29*recoil+5*s*w,24*w,12*s*w) for k,s in SIDES}
        return both,p
    if name=='staggered':
        a=u*tau
        fall=pulse(u,.156,.156,.245)
        w=sin(a)
        p=V(24+6*fall+2*w,-4+5*w,6+3*fall,17+8*fall+4*sin(2*a),
            -6+4*w,-2+3*w,-6-13*fall+4*w,0,0,4*w)
        both={s:V(54+5*s+2*s*w,TOUCH,0,-69+3*s*w,78,6*s*sin(2*a)) for k,s in SIDES}
        return both,p
    if name=='spawn':
        a=easy(u/.70)
        burst=pulse(u,.567,.26,.43)
        p=mix(V(31,-7,3,7,4,-3,-14,0,0,-9),STAND,a)
        p+=V(-8*burst,4*burst,0,-5*burst,-4*burst,0,9*burst,-2*burst,0,11*burst)
        both={s:mix(DIP,NEUTRAL,a)+V(9*burst,17*burst,33*burst,
                        31*burst, -33*burst, 14*s*burst) for k,s in SIDES}
        return both,p
    assert name in ('death','executed'),name
    a=easy((u-.168)/.564)
    b=pulse(u,.192,.192,.19)
    shake=pulse(u,.73,.11,.192)
    strength=1. if name=='executed' else .68
    p=mix(STAND,V(47,5,-7,28,-12,4,-34,0,0,0),a)
    p+=V(-11*b*strength+4*shake,-4*b,-8*b,-9*b*strength+7*shake,
        10*b,8*b,-18*shake+11*b,-2*b,1*b,-17*b+11*shake)
    both={s:mix(NEUTRAL,V(46+12*s,TOUCH,0,-86+4*s,85,0),easy((u-.083)/.61))+
          V(16*b,16*b*strength,36*b,16*b-5*shake,-14*b,16*s*b) for k,s in SIDES}
    return both,p
