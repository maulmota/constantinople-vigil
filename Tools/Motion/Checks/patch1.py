p='takes.py';s=open(p,encoding='utf-8').read()
s=s.replace("def facing(take","""MANNY=HERE/'Sources/manny'
UE={'pelvis':'pelvis','spine_01':'spine_02','spine_02':'spine_03','spine_03':'spine_05','neck_01':'neck_01','head':'head'}

@lru_cache(None)
def manny(name,root=True):
    \"\"\"Epic's template capture. Unreal licence, Unreal projects only.

    root=True keeps the travel of the root bone, so feet stay put in the world.
    \"\"\"
    import json
    d=json.loads((MANNY/(name+'.json')).read_text())
    raw=np.array(d['frames']).reshape(len(d['frames']),-1,7)
    bind=np.array(d['bind']).reshape(-1,7)
    idx={b:i for i,b in enumerate(d['bones'])}
    M=np.eye(3)[[0,2,1]]
    if not root:
        pass
    P={};R={}
    for b in list(NAMES.values()):
        i=idx[UE.get(b,b)]
        P[b]=raw[:,i,:3]@M.T*.01
        q=Rotation.from_quat(raw[:,i,3:]).as_matrix()@Rotation.from_quat(bind[i,3:]).as_matrix().T
        R[b]=M@q@M.T
    t=Take(name,P,R)
    t.root=raw[:,idx['root'],:3]@M.T*.01
    t.bind={b:bind[idx[UE.get(b,b)],:3]@M.T*.01 for b in NAMES.values()}
    return t

def facing(take""")
s=s.replace("    sheet(cmu(q.take),","    sheet(manny(q.take) if q.take.startswith('M') else cmu(q.take),")
open(p,'w',encoding='utf-8',newline='\n').write(s)
