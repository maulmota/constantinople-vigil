"""Quick geometry checks between art iterations."""
from inspection import *

def clearances(s,c,k):
    # Clearance of the grip body and handle ends from the exposed forearm.
    v=s.vertices['lower'+k]
    elbow=c.p['lower'+k]
    grip=c.socket('grip'+k)
    axis=unit(c.socket('lock'+k)-grip)
    hi=abs(dot(unit(elbow-grip),axis))
    sep=[]
    for start in range(0,len(grip),30):
        seg=slice(start,start+30)
        q=v[None,:,:]@c.m['lower'+k][seg].transpose(0,2,1)
        q+=elbow[seg,None,:]-grip[seg,None,:]
        ht=dot(q,axis[seg,None,:])
        radius=np.interp(ht,[-.165,-.150,-.125,-.10,.11,.138,.195,.29,.37],
                         [.015,.055,.067,.053,.052,.061,.061,.066,.069])
        gap=norm(q-ht[...,None]*axis[seg,None,:])-radius
        sep.extend(np.where((ht>=-.165)&(ht<=.37),gap,np.inf).min(1))
    return np.rad2deg(np.arccos(hi.max())),min(sep),c.t[np.argmin(sep)]

def report(s):
    print('motion / floor mm / grip gap mm / fastest turn (deg@60) / sleeve clearance mm / forearm angle deg')
    for label in s.glb.anims:
        c=Motion(s,label)
        floor=c.floor(s)
        lo=min(floor,key=lambda k:floor[k].min())
        key=max(c.velocity,key=lambda k:c.velocity[k].max())
        gripdiff=np.maximum.reduce([norm(c.socket('grip'+k)-c.socket('hand'+k)) for k,t in SIDES])*1000
        aa,sep,time=min((clearances(s,c,k) for k,t in SIDES),key=lambda d:d[1])
        print(f'{label:24} {floor[lo].min()*1000:7.3f} {gripdiff.max():7.3f} {key:10} {c.velocity[key].max():5.2f} {sep*1000:8.3f} @{time:5.3f} {aa:5.2f}')

if __name__=='__main__':report(Skin(PROOF/'Study'))
