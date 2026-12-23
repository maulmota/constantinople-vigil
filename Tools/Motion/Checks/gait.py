import sys;sys.path.insert(0,'.')
from film import *
def rep(k,clip):
    s=get_clip(k,clip);end=max(float(t[0][-1]) for t in s.tracks(clip).values())
    t=np.linspace(0,end,60);d,_=moment(s,k,clip,t)
    e=lambda b:Rotation.from_matrix(d.world[b]).as_euler('YXZ',degrees=True)
    out=[]
    for b in('pelvis','spine_03','head'):
        q=e(b);out.append(b+' '+' '.join(f'{q[:,i].min():.0f}..{q[:,i].max():.0f}' for i in range(3)))
    p=d.pos['pelvis'];out.append('hip cm '+' '.join(f'{np.ptp(p[:,i])*100:.1f}' for i in range(3)))
    c=d.world['spine_03']
    for h in('hand_r','hand_l'):
        q=mv(tr(c),d.pos[h]-d.pos['spine_03']);out.append(h+' '+' '.join(f'{np.ptp(q[:,i])*100:.0f}' for i in range(3)))
    print(k,clip,f'{end:.2f}','|'.join(out))
for k in('martim','varangian','melodos'):
    for c in('walk_f','run_f','sprint'):rep(k,c)
