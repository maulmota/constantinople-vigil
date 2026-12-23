"""Break open, lose a name, stagger and fall. The same frame leads out of the kneel."""
from gestures import *

def part(p,n,burst):
    wait,fire,last=(75,81,159) if burst else (60,78,114)
    lean=on(n,0,wait-24,wait-21,wait)
    flash=on(n,wait-22,wait,fire,last)
    shock=pulse(n,fire+7,8,22)
    p.chest=CENTER+v(.073,-.363,.134)*lean+v(-.056,.192,-.207)*flash+v(0,-.117,.11)*shock
    p.spine=rot(13*lean-14*flash+9*shock,-6*lean+7*flash,4*lean-4*flash)
    p.hip=HIP+v(.078,-.225,-.062)*lean+v(.052,.023,-.029)*flash
    p.hem=BASE_HEM+v(.035,.059,.061)*(flash+lean)
    p.look=rot(15+24*lean-33*flash+18*shock,6-13*lean,-5.7+11*flash-9*shock)
    p.throat=HEAD-CENTER+v(.055,-.097,.048)*lean
    p.left=p.left+v(-.559,.339,-.021)*lean+v(.987,.82 if burst else .512,-.387)*flash
    p.palm=p.palm@rot(21*lean-44*flash,39*flash-27*lean,26*flash-7*lean)
    p.flex=.61-.52*lean+.39*flash
    p.glove=p.glove+v(-.113,-.266,.164)*lean+v(-.619,.729,-.169)*flash
    p.tool=aim(n,(0,p.tool),(wait-16,rot(15,8,18)),(wait,rot(16,5,43 if burst else 28)),
               (fire+8,rot(11,8,32)),(last,p.tool))
    p.fray=-9*lean+17*flash-7*shock
    p.eye=v(.002*lean,.005*flash-.005*lean,0)
    if not burst:
        p.spine=p.spine@ry(6*lean)
        p.glove=p.glove+v(.214,-.137,.097)*flash

def react(p,n,heavy):
    stop=39 if heavy else 21
    force=1. if heavy else .56
    recoil=force*on(n,0,.26*stop,.32*stop,stop*.756)
    bow=force*on(n,.31*stop,.668*stop,.7*stop,stop)
    whip=force*on(n,0,.19*stop,.25*stop,.61*stop)
    p.hip=HIP+v(.136,-.157,-.139)*recoil+v(-.119,-.273,.044)*bow
    p.hem=BASE_HEM+v(.049,.064,-.052)*(recoil+bow)
    p.chest=CENTER+v(.178,.036,-.403)*recoil+v(-.153,-.392,.151)*bow
    p.spine=rot(-16*recoil+10*bow,19*recoil-6*bow,-12*recoil+7*bow)
    p.look=rot(15-37*whip+24*bow,6+23*whip-17*bow,-5.7-18*whip+16*bow)
    p.throat=HEAD-CENTER+v(.053,.123,-.109)*whip+v(-.046,-.127,-.038)*bow
    p.glove=p.glove+v(.241,.044,-.157)*recoil+v(-.184,-.25,.162)*bow
    p.tool=p.tool@rot(12*recoil-6*bow,8*recoil,8*bow)
    p.left=p.left+v(.336,.379,-.211)*recoil+v(-.427,-.156,.138)*bow
    p.palm=p.palm@rot(-17*recoil+31*bow,19*whip,-8*recoil)
    p.flex=.61+.33*whip-.32*bow
    p.fray=-13*recoil+9*bow
    p.eye=v(-.006*whip,.005*recoil-.003*bow,0)

def knee_height(y=.64):
    shin=sqrt(SHIN**2-(STAND-KNEE)**2)
    thigh=sqrt(THIGH**2-(y-KNEE)**2)
    return v(HIP[0],y,HIP[2]+.143+shin-thigh)

def kneel(p,w):
    # Support function of the actual four forward sole edges as the toes
    # tuck. The shin still spans its original length when the knee lands.
    a=radians(75*w)
    sole=((.152,.285443),(.133,.364458),(.121,.403966),(.112,.409892))
    ankle_y=max(cos(a)*h+sin(a)*z for h,z in sole)+.00153*sin(pi*w)
    slide=sqrt(SHIN**2-(STAND-KNEE)**2)-sqrt(SHIN**2-(ankle_y-KNEE)**2)
    for j in range(2):
        p.step[j]=v(0,ankle_y-STAND,slide)
        p.sole[j]=rx(75*w)

def descend(p,n,fall=False,spawn=False):
    # Weight lands on both knees. Mechanics keep their surface point on
    # the same paving while the torso continues beyond the first impact.
    tuck=curb(n,8,37)
    lash=on(n,0,10,12,32) if not spawn else 0
    soft=pulse(n,42,7,12)
    linger=curb(n,43,62)
    pant=sin((n-62)*tau/86)*linger
    up=curb(n,147,180) if not fall else 0.
    down=tuck-up
    low=down*soft
    pant*=down
    p.hip=mix(HIP,knee_height(),down)+v(.094,-.092,-.201)*lash
    p.chest=mix(CENTER,v(.053,1.718,.291),down)+v(.141,.043,-.471)*lash
    p.chest=p.chest+v(.063,-.148,.082)*low+v(.023,.036,.033)*pant
    p.hem=mix(BASE_HEM,v(0,.216,.249),down)+v(0,.043,0)*lash
    p.spine=rot(17*down-19*lash+14*low+3.5*pant,17*lash-6*down,-13*lash-4*down-4*low)
    p.pelvis=rx(8*down)
    p.throat=mix(HEAD-CENTER,v(.097,.083,.417),down)+v(.076,.105,-.078)*lash
    p.look=rot(15-41*lash+24*down+9*low+4*pant,6+31*lash+13*down,-5.7-15*lash-14*down+4*pant)
    p.glove=mix(p.glove,v(-1.083,.675,.759),down)+v(-.046,.196,-.218)*lash
    p.glove=p.glove+v(-.059,-.079,.024)*low+v(.023,.012,.002)*pant
    p.tool=slerp(p.tool,rot(63,-9,8),down)@rot(7*lash+7*low,6*lash,9*lash)
    p.left=mix(p.left,v(.926,.506,1.164),down)+v(.297,.626,-.21)*lash+v(.015,-.148,.031)*low
    p.palm=slerp(p.palm,rot(60,44,-21),down)@rot(-35*lash,17*lash,12*low)
    p.flex=.61+.31*lash-.22*down+.144*low+.094*pant
    p.fray=-8*lash+12*low+3*pant
    p.eye=v(.002*down,.008*lash-.006*down,0)
    p.crush=down
    kneel(p,down)
    if not fall:return
    # The brass spindle hits the paving before the cowl. The exposed
    # shoulder rebounds once, then the last light dies between its folds.
    lean=curb(n,50,82)
    hit=pulse(n,80,7,11)
    rebound=pulse(n,91,12,21)
    end=curb(n,84,134)
    letgo=curb(n,43,73)
    settle=curb(n,58,82)
    p.chest=mix(p.chest,v(.103,.659,1.218),lean)+v(.029,.087,-.048)*rebound+v(.021,-.025,.023)*end
    p.spine=slerp(p.spine,rot(79,-4,-12),lean)@rx(-5*rebound+2*end)
    p.throat=mix(p.throat,v(.15,.548,.387),lean)
    p.look=slerp(p.look,rot(68,47,-33),lean)@rot(-12*rebound,4*end,3*hit)
    p.glove=mix(p.glove,v(-1.55,.10342,1.582),settle)+Y*(.024*pulse(n,86,4,16))
    p.tool=slerp(p.tool,rot(86.7592659027,19,0)@ry(-90),settle)@rx(-.81*pulse(n,86,4,16))
    p.left=mix(p.left,v(1.669,.133,1.948),settle)+v(.011,.056,-.013)*rebound
    p.palm=slerp(p.palm,rot(25,10,20),settle)
    p.flex=mix(p.flex,.912,letgo)
    p.arms[0]=mix(p.arms[0],v(-1.,-.891,-.93),settle)
    p.arms[1]=mix(p.arms[1],v(1.,-.248,-.93),settle)
    p.fray=4*hit+12*rebound-8*end
    p.closing=curb(n,68,121)
    p.hip=knee_height(.64-.035*lean) if lean>0 else p.hip
    p.hem=mix(p.hem,v(0,.231,.196),lean)
    p.pelvis=p.pelvis@rx(7*lean)
    p.eye=p.eye+v(0,-.013,0)*end

def rise(p,n):
    descend(p,81*(1-n/108),False,True)
    w=on(n,0,31,48,94)
    p.look=p.look@rot(-18*w,-9*w,8*w)
    p.spine=p.spine@rx(-4*w)
    p.left=p.left+v(-.285,.171,-.114)*w
    p.flex+=.212*w
