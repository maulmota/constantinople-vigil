"""Stage an offline review of actual combat poses and grip sockets.

The outputs here are temporary static snapshots for Blender. Production
skinning remains in the animated head patch consumed by Tools/Actors.
"""
from __future__ import annotations

import argparse
import json
import sys
from portrait_gltf import HERE, MODELS

sys.path.insert(0, str(HERE.parent / "Arsenal"))
import proof
from proof import Inspection, get_clip, pose


ACTIONS = {
    "ragna": ("dodge_l", .5),
    "niketas": ("mirror_guard", .35),
    "irene": ("peal", .45),
    "yusuf": ("wildfire", .5),
    "thekla": ("great_fire", .42),
    "eudokia": ("flask", .5),
}


def stage(name, draft=False, grade=0, trial=False, rest=False):
    kind = MODELS[name][0]
    action, fraction = ACTIONS[name]
    if rest:
        action, fraction = "idle", .12
    source = get_clip(kind, action)
    duration = max(t.ravel()[-1] for t, _ in source.tracks(action).values())
    time = float(duration) * fraction
    rig, _ = pose(kind, action, time)
    plate = Inspection()
    plate.actor(kind, action, time, grade=grade, work=trial)
    folder = HERE / "work" / ("draft_pose" if draft else "pose")
    folder.mkdir(parents=True, exist_ok=True)
    size = plate.writer.save(folder / (name + ".glb"))
    info = {
        "action": action, "fraction": fraction, "seconds": time, "grade": grade, "trial": trial,
        "head": rig.pos["head"][0].tolist(),
        "head_forward": rig.world["head"][0][:, 2].tolist(),
        "upper_back": rig.pos["spine_03"][0].tolist(),
        "back_forward": rig.world["spine_03"][0][:, 2].tolist(),
    }
    (folder / (name + ".json")).write_text(json.dumps(info, indent=2) + "\n")
    print(name, action, round(time, 4), size, flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("actors", nargs="+", choices=tuple(ACTIONS))
    ap.add_argument("--draft", action="store_true")
    ap.add_argument("--grade", type=int, choices=(0, 1, 2, 3), default=0)
    ap.add_argument("--trial", action="store_true", help="Use Arsenal's unpublished outfit")
    ap.add_argument("--idle", action="store_true")
    args = ap.parse_args()
    if args.draft:
        proof.PORTRAITS = HERE / "work"
    for key in args.actors:
        stage(key, args.draft, args.grade, args.trial, args.idle)
