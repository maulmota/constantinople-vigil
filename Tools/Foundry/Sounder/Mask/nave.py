"""Read-only lighting checks of the actual Sounder using the shared foundry probes."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
from paths import HERE,PROJECT,REVIEW,asset
sys.path.insert(0,str(PROJECT/"Tools/Foundry/Mask"))
import probe


if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("--angles",nargs="+",type=int,default=[0])
    ap.add_argument("--states",nargs="+",choices=tuple(probe.LIGHTS),default=list(probe.LIGHTS))
    ap.add_argument("--size",type=int,default=820)
    ap.add_argument("--samples",type=int,default=8)
    ap.add_argument("--exposure",type=float,default=-.6)
    ap.add_argument("--study",action="store_true")
    ap.add_argument("--clip",default="idle")
    ap.add_argument("--tick",type=int,default=54)
    ap.add_argument("--focus",choices=("actor","face","combat","nave"),default="actor")
    ap.add_argument("--extent",type=float)
    cfg=ap.parse_args(sys.argv[sys.argv.index("--")+1:])
    path=asset(cfg.study)
    meta=json.loads(path.with_suffix('.json').read_text(encoding='utf8'))
    if cfg.clip not in meta["clips"] or not 0<=cfg.tick<=round(60*meta["clips"][cfg.clip]["duration"]):
        ap.error("Choose a pose in the exported animation")
    if not 32<=cfg.size<=1024:
        ap.error("Use a width between 32 and 1024 pixels")
    probe.CAST=probe.STUDY=path
    probe.PLATES=REVIEW/"Checks"/("Draft" if cfg.study else "Lights")
    before=sha256(path.read_bytes()).hexdigest()
    probe.render(cfg)
    assert sha256(path.read_bytes()).hexdigest()==before, "Model changed during capture"
    for angle in cfg.angles:
        prefix='study-' if cfg.study else ''
        tag=f"{prefix}{cfg.clip}-{cfg.tick}-{cfg.focus}"
        report=dict(model=before,angle=angle,clip=cfg.clip,tick=cfg.tick,
                    focus=cfg.focus,width=cfg.size,states=cfg.states)
        (probe.PLATES/f"{tag}-{angle}.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf8")
