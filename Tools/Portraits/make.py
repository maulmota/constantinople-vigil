"""Build replacement head and hand meshes from the existing skinned actors."""
from __future__ import annotations

import argparse
import hashlib
import os
import time

os.environ.setdefault("OPENBLAS_NUM_THREADS", "2")
import numpy as np
import cv2

from portrait_gltf import ART, HERE, ORIGINAL, MODELS, Model, Output, normals
from anatomy import Sculpt
from optics import FILM, make_archer
import surface

cv2.setNumThreads(2)
SHARED = ("Skin", "Lower waterline", "Lash line", "Sclera", "Chestnut",
          "Cornea", "Caruncle", "Hands", "Nails")
MOUTH = {"martim": ("Martim enamel", "Martim gingiva", "Martim tongue", "Martim mucosa"),
         "kandelaptes": ("Mouth",), "toxotes": ()}
RETIRED = {"martim": ("Groom",), "kandelaptes": ("Headcloth", "Silver"),
           "toxotes": ("Groom", "Detail", "Madder", "Hair")}


def replaced(name, rig):
    # Thekla keeps her original headcloth, tail and the two cloth sway joints.
    return ("Silver",) if name == "thekla" else RETIRED[rig]


def split_long_uv_edges(data, indices):
    """The decimated nape has a few triangles that span the entire atlas.

    Separate those UV corners and assign their own small islands beside the
    mouth and neck. Preserve original vertex positions and weights.
    """
    uv = data["TEXCOORD_0"]
    bad = np.max(np.ptp(uv[indices], axis=1), axis=1) > .065
    tris = indices[bad]
    if not len(tris):
        return
    assert len(tris) <= 16
    for key, values in data.items():
        data[key] = np.concatenate([values, values[tris.ravel()]])
    a = np.arange(len(tris))
    origin = np.column_stack([.87 + (a % 4) * .031, .78 + (a // 4) * .04])
    corners = origin[:, None, :] + np.array([[0., 0.], [.019, 0.], [.005, .019]])
    data["TEXCOORD_0"][len(uv):] = corners.reshape(-1, 2)
    indices[bad] = np.arange(len(uv), len(uv) + tris.size).reshape(-1, 3)


def skin_cache(out, attributes, faces):
    # Cache only generated PBR streams. The mesh is rebuilt on every run.
    dep = hashlib.sha256()
    for filename in ["anatomy.py", "surface.py", "portrait_gltf.py"]:
        dep.update((HERE / filename).read_bytes())
    if out.name == "thekla":
        dep.update((ORIGINAL / "source/kandelaptes/albedo.png").read_bytes())
        dep.update((HERE / "lamplighter.py").read_bytes().split(b"def locks(")[0])
    else:
        for angle in ("head-front", "head-profile-right", "head-profile-left"):
            dep.update((ART / out.name / "images" / (angle + ".png")).read_bytes())
    dep.update(out.src.path.read_bytes())
    dep.update(attributes["POSITION"].tobytes())
    dep.update(attributes["NORMAL"].tobytes())
    dep.update(attributes["TEXCOORD_0"].tobytes())
    dep.update(faces.tobytes())
    folder = HERE / "work" / out.name
    folder.mkdir(parents=True, exist_ok=True)
    stamp = folder / "material.sha256"
    fields = ("skin", "relief", "orm")
    if stamp.exists() and stamp.read_text() == dep.hexdigest() and all(
            (folder / (key + ".webp")).exists() for key in fields):
        maps = [out.add_texture(key, (folder / (key + ".webp")).read_bytes(), "image/webp") for key in fields]
        mat = out.remap("Skin", {"baseColorTexture": maps[0], "normalTexture": maps[1],
                                 "metallicRoughnessTexture": maps[2], "occlusionTexture": maps[2]})
        mat["pbrMetallicRoughness"]["baseColorFactor"] = [1, 1, 1, 1]
        mat["doubleSided"] = True
        return mat
    mat = surface.material_skin(out, attributes, faces)
    for key in fields:
        ix = out.g["images"][out.texture_table[key]]["bufferView"]
        view = out.g["bufferViews"][ix]
        start = view["byteOffset"]
        (folder / (key + ".webp")).write_bytes(out.data[start:start + view["byteLength"]])
    stamp.write_text(dep.hexdigest())
    return mat


def build(name, cfg):
    started = time.perf_counter()
    if name == "eudokia":
        return make_archer(cfg.publish, not cfg.plain)
    src = Model.source(name)
    out = Output(name, src)
    sculpt = Sculpt(name)
    _, rig = MODELS[name]
    meshes = SHARED + MOUTH[rig]
    for key in meshes:
        data, indices = src.surface(key)
        if key in ("Hands", "Nails"):
            # Hand geometry, weights and grip stay byte-identical to the base rig.
            mat = out.remap(key)
            mat["pbrMetallicRoughness"]["baseColorFactor"] = [*sculpt.person.hand_gain, 1.]
        else:
            p = sculpt.surface(data["POSITION"].astype("d") * 100, key)
            data["POSITION"] = (p * .01).astype("f")
            if key == "Skin":
                body = p
                data["NORMAL"] = normals(p, indices, weld=True)
                rgb = np.clip(data["COLOR_0"][:, :3].mean(axis=1), .28, 1.)
                data["COLOR_0"] = np.repeat((.58 + rgb * .42)[:, None], 3, axis=1)
                split_long_uv_edges(data, indices)
                mat = skin_cache(out, data, indices)
            elif key == "Chestnut":
                data["COLOR_0"] = np.ones((len(p), 3), "f")
                mat = surface.material_eye(out)
            elif key == "Cornea":
                mat = out.remap(key)
                mat["pbrMetallicRoughness"].update(FILM)
            elif key == "Sclera":
                mat = out.remap(key)
                mat["pbrMetallicRoughness"].update(baseColorFactor=[.62, .54, .49, 1], roughnessFactor=.54)
            else:
                mat = out.remap(key)
        out.append("Iris" if key == "Chestnut" else key, data, indices, mat)
    if not cfg.plain:
        from groom import dress
        dress(out, body, sculpt)
    out.save(meshes + replaced(name, rig), cfg.publish)
    print("Build seconds", round(time.perf_counter() - started, 2), flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("characters", nargs="+", choices=tuple(MODELS))
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--plain", action="store_true", help="Check the sculpt without headgear")
    mode.add_argument("--publish", action="store_true", help="Write to the actor conversion input")
    args = ap.parse_args()
    for fighter in args.characters:
        build(fighter, args)
