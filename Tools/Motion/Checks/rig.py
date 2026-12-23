import sys;sys.path.insert(0,'.')
from film import *
for k in ('martim','toxotes','kandelaptes'):
    r=rig(k);print(k,len(r.joints))
    for j in r.joints:
        if k=='martim' or j.split('_')[0] in('pelvis','upperarm','lowerarm','hand','thigh','calf','foot','ball','head','spine','neck','clavicle'):
            print('  ',j,r.parent.get(j),np.round(r.bind[j],3))
    print({a:(b['bone'],b['offset'],b['rotation']) for a,b in original_props(k).items()})
    print({k2:v for k2,v in manifest(k)['sockets'].items()})
