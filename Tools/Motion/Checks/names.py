import sys;sys.path.insert(0,'.')
from film import *
for k in SOURCES:
    seen={}
    for p in (OUT/k/'clips.glb',model_path(k,'clips'),model_path(k,'moves'),model_path(k)):
        if not p.exists():continue
        s=Reader(p)
        for a in s.anims:
            seen.setdefault(a,(p.parent.parent.name+'/'+p.stem,max(float(t[0][-1]) for t in s.tracks(a).values())))
    by={}
    for a,(f,d) in seen.items():by.setdefault(f,[]).append(f'{a}:{d:.2f}')
    print(k);[print('  ',f,' '.join(v)) for f,v in by.items()]
