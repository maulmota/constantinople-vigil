"""Validate material budget and export a temporary head for light and angle review."""
import sys
from pathlib import Path
import json
from hashlib import sha256
import struct
import numpy as np

from paths import HERE,PROJECT,REVIEW
sys.path.insert(0,str(PROJECT/'Tools/Monsters'))
import studio
import look


def generate(quick=False):
    r=studio.Sculpture("pilot",2.945)
    r.bone("head","root",(0.,2.275,-.46))
    studio.OUT = REVIEW/"Scratch"
    look.dress(r,quick=quick)
    look.pilot(r)
    total=0
    points=[]
    for material,group in r.parts.items():
        for p,n,uv,col,idx,w,faces in group:
            assert np.isfinite(p).all() and np.isfinite(n).all() and np.isfinite(uv).all()
            assert np.allclose(np.linalg.norm(n,axis=1),1.,atol=.0001)
            assert set(idx[w>.001])=={r.bones["head"]}
            assert np.allclose(w[:,0],1.)
            total+=len(faces)
            points.append(p-r.pivots["head"])
    assert total<=18000
    r.save()
    location=studio.OUT/r.name
    raw=(location/"model.glb").read_bytes()
    doc=json.loads(raw[20:20+struct.unpack_from("<I",raw,12)[0]])
    images=sum(doc["bufferViews"][record["bufferView"]]["byteLength"] for record in doc["images"])
    assert images<12000000
    p=np.concatenate(points)
    assert .53<=np.ptp(p[:,0])<=.64 and .68<=np.ptp(p[:,1])<=.78
    report={"head_triangles":total, "head_dimensions_m":np.round(np.ptp(p,axis=0),5).tolist(),
            "material_list": list(r.materials),"texture_bytes":images,"texture_count":len(doc["images"]),
            "source_sha256":sha256((HERE/"look.py").read_bytes()).hexdigest(),
            "trial_sha256":sha256(raw).hexdigest()}
    (REVIEW/"headcheck.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf8")


if __name__=="__main__":
    generate("--quick" in sys.argv)
