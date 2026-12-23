"""Validate exported head patches, sample combat clips and record rig metrics.

The original hand and nail cages must be identical. Headgear is rigid to
the head. Ragna's braid spans the head, neck and spine and gets a separate
stretch check across all class clips.
"""
from __future__ import annotations

import argparse
from hashlib import sha256
import json
import os
os.environ.setdefault("OPENBLAS_NUM_THREADS", "2")

import numpy as np
from PIL import Image
from scipy.spatial.transform import Rotation, Slerp

from anatomy import FIT
from portrait_gltf import ART, HERE, Model, MODELS, ORIGINAL, DECODED
from make import MOUTH, SHARED, replaced
from optics import check_archer, ARCHER_HIDDEN, ARCHER_OVERLAYS
from Portraiture.portraits import RELEASED


COSTUME = HERE.parent / "Arsenal" / "out"
UNIQUE = {
    "ragna": ["Hoop"],
    "irene": ["Gold", "Silk", "Amethyst"],
    "niketas": ["Undercoat"],
    "yusuf": ["Linen", "Undercoat", "BeardBase", "Beard"],
    "thekla": ["Lashes", "Headcloth"],
    "eudokia": ["Madder"],
}


def transforms(rig):
    nodes = rig.g["nodes"][:len(rig.joints)]
    parents = np.full(len(nodes), -1, dtype=int)
    for i, node in enumerate(nodes):
        assert "matrix" not in node and "scale" not in node
        for child in node.get("children", ()):
            assert child > i
            parents[child] = i
    t = np.stack([node.get("translation", [0., 0., 0.]) for node in nodes])
    r = np.stack([node.get("rotation", [0., 0., 0., 1.]) for node in nodes])
    mat = np.repeat(np.eye(4)[None, :, :], len(nodes), axis=0)
    mat[:, :3, 3] = t
    mat[:, :3, :3] = Rotation.from_quat(r).as_matrix()
    return mat, parents


def sample_pose(rig, clips, anim, fractions):
    """Evaluate glTF rotation and translation tracks at exact time fractions."""
    start, parents = transforms(rig)
    local = np.repeat(start[None], len(fractions), axis=0)
    samplers = anim["samplers"]
    times = {s["input"]: clips.read(s["input"]).ravel() for s in samplers}
    duration = max(v[-1] for v in times.values())
    query = np.asarray(fractions) * duration
    names = {n: i for i, n in enumerate(rig.joints)}
    for ch in anim["channels"]:
        param = ch["target"]["path"]
        target = clips.g["nodes"][ch["target"]["node"]]["name"]
        # Weapon sockets can be animated separately from the skinned body.
        if target in ("handRSocket", "handLSocket"):
            continue
        node = names[target]
        sam = samplers[ch["sampler"]]
        assert sam.get("interpolation", "LINEAR") == "LINEAR"
        timeline = times[sam["input"]]
        at = query.clip(timeline[0], timeline[-1])
        stream = clips.read(sam["output"])
        if param == "rotation":
            curve = Rotation.from_quat(stream)
            q = Slerp(timeline, curve)(at) if len(stream) > 1 else curve[0]
            local[:, node, :3, :3] = q.as_matrix()
        elif param == "translation":
            local[:, node, :3, 3] = np.column_stack([np.interp(at, timeline, c) for c in stream.T])
        else:
            raise ValueError(param)
    for i, parent in enumerate(parents):
        if parent >= 0:
            local[:, i] = local[:, parent] @ local[:, i]
    inv = rig.bind.reshape(-1, 4, 4).transpose(0, 2, 1)
    return local @ inv


def skin(data, transforms, ids):
    p = np.column_stack([data["POSITION"][ids], np.ones(len(ids))])
    joints = data["JOINTS_0"][ids]
    weights = data["WEIGHTS_0"][ids]
    result = np.zeros((len(transforms), len(ids), 3))
    for i in range(4):
        w = weights[:, i]
        if np.any(w):
            m = transforms[:, joints[:, i], :3, :]
            result += np.einsum("knij,nj->kni", m, p) * w[None, :, None]
    return result


def verify(name, cfg):
    role, rig = MODELS[name]
    root = HERE / ("work" if cfg.draft else "out") / role
    manifest = json.loads((root / "face.json").read_text())
    src = Model.source(name)
    model = Model(root / "face.glb")
    assert src.joints == model.joints and np.array_equal(src.bind, model.bind)
    assert src.g["nodes"][:len(src.joints)] == model.g["nodes"][:len(model.joints)]
    hidden = ARCHER_HIDDEN if name == "eudokia" else SHARED + MOUTH[rig] + replaced(name, rig)
    if name == "thekla":
        hidden += ("Headcloth",)
    assert set(manifest["hide"]) == set(hidden)
    assert set(manifest["hide"]).issubset({x["name"] for x in src.g["materials"]})
    assert manifest["tints"] == {}
    ui = ART / f"{name}.png"
    gallery = ART / name / "images"
    painting = "menu-current.png" if (gallery / "menu-current.png").exists() else "menu.png"
    if name in ("thekla", "eudokia"):
        ui = ORIGINAL / "public/ui/portraits" / (name + ".webp")
        assert ("Headcloth" in manifest["hide"]) == (name=="thekla")
    else:
        assert ui.read_bytes() == (gallery / painting).read_bytes()
    prefix = name.title() + "_"
    head = model.joints.index("head")
    out = {"class": role, "base": rig, "vertices": 0, "triangles": 0,
           "materials": len(model.meshes), "joints": len(model.joints),
           "glb_bytes": model.path.stat().st_size, "sha256": sha256(model.path.read_bytes()).hexdigest(),
           "rig_sha256": sha256(src.path.read_bytes()).hexdigest(),
           "portrait_sha256": sha256(ui.read_bytes()).hexdigest()}
    required = ["Skin", "Iris", "Strands", "Lashes", "Hands", "Nails", *UNIQUE[name]]
    if name == "eudokia":
        required = ARCHER_OVERLAYS
        out.update(check_archer(src, model, manifest["hide"]))
    elif name != "yusuf":
        required.append("Hair")
    for key in required:
        assert prefix + key in model.meshes, key
    for mat in model.meshes:
        assert mat.startswith(prefix)
        suffix = mat[len(prefix):]
        shader = model.material(mat)
        assert shader["name"] == mat
        if suffix == "Skin" and name in RELEASED:
            pbr = shader["pbrMetallicRoughness"]
            for texture, size in ((pbr["baseColorTexture"], 4096),
                                  (pbr["metallicRoughnessTexture"], 2048),
                                  (shader["normalTexture"], 2048)):
                assert model.pixels(texture["index"]).shape == (size, size, 3)
            assert pbr["metallicRoughnessTexture"]["index"] == shader["occlusionTexture"]["index"]
            assert shader["normalTexture"]["scale"] == .81
            out["facial_resolution_px"] = dict(albedo=4096, normal=2048, orm=2048)
        if name in ("ragna", "irene", "eudokia") and suffix == "Cornea":
            assert shader["pbrMetallicRoughness"]["baseColorFactor"][3] == .09
            assert not shader.get("doubleSided", False)
        if name in ("ragna", "irene", "eudokia") and suffix == "Iris":
            rgb = model.pixels(shader["pbrMetallicRoughness"]["baseColorTexture"]["index"])
            yy, xx = np.mgrid[:512, :512]
            radius = np.hypot(xx-255.5, yy-255.5)/255.5
            luminance = rgb[:,:,:3] @ np.array([.2126, .7152, .0722])
            assert np.median(luminance[radius < .47]) < 6.
            assert np.median(luminance[radius > .92]) < 13.
            assert luminance.max() > 205.
            out["iris_filtered_luma"] = round(float(luminance[radius < 1.].mean()), 2)
        data, tris = model.surface(mat)
        p = data["POSITION"]
        assert 0 <= tris.min() and tris.max() < len(p)
        assert all(len(a) == len(p) and np.isfinite(a).all() for a in data.values())
        assert np.isclose(np.linalg.norm(data["NORMAL"], axis=1), 1., atol=.01).all()
        joints = data["JOINTS_0"]
        weights = data["WEIGHTS_0"]
        assert weights.min() >= 0 and joints.max() < len(model.joints)
        assert np.allclose(weights.sum(axis=1), 1., atol=.005)
        if suffix in ("Hands", "Nails"):
            before, topology = src.surface(suffix)
            assert np.array_equal(tris, topology)
            for attr in ("POSITION", "NORMAL", "TEXCOORD_0", "JOINTS_0", "WEIGHTS_0"):
                assert np.array_equal(before[attr], data[attr]), (name, suffix, attr)
        if suffix in [*UNIQUE[name], "Lashes", "Hair", "Strands"]:
            weight = (weights * (joints == head)).sum(axis=1)
            if name == "eudokia" and suffix == "Madder":
                tail = {model.joints.index("sway_headcloth_tail" + str(i)) for i in (1, 2, 3)}
                assert set(joints[weights > .001]) == {head, *tail}
            elif name == "eudokia" and suffix == "Hair":
                braid = {model.joints.index("sway_braid" + str(i)) for i in range(1,5)}
                assert set(joints[weights > .001]) == {head, *braid}
            elif name == "ragna" and suffix in ("Hair", "Strands"):
                free = (p[:, 1] * 100. < FIT[name].eye_y + 2.65) & (p[:, 2] * 100. < -.2)
                assert np.allclose(weight[~free], 1.)
                assert set(joints[weights > .001]) == {head, model.joints.index("neck_01"),
                                                       model.joints.index("spine_03")}
            elif name == "thekla" and suffix in ("Hair", "Strands"):
                wisps = {model.joints.index("sway_wisp_hair_l"), model.joints.index("sway_wisp_hair_r")}
                assert set(joints[weights > .001]) == {head, *wisps}
                assert np.allclose(weight[abs(p[:, 0]) < .0725], 1.)
            elif name == "thekla" and suffix == "Headcloth":
                tail={model.joints.index("sway_tail_headcloth_"+k) for k in ("a","b")}
                assert set(joints[weights>.001])=={head,*tail}
                original,faces=src.surface("Headcloth")
                count=len(original["POSITION"])
                assert len(tris)-len(faces)==3192+22 and np.array_equal(faces,tris[:len(faces)])
                # Two top UV rings were folded back at the open crown.
                # The rest of the original cloth, including both moving
                # tail joints, keeps the donor's attributes byte for byte.
                fixed=np.ones(count,bool)
                fixed[1396:1446]=False
                for attr in original:
                    ids=fixed if attr in ("POSITION","NORMAL") else slice(None)
                    assert np.array_equal(original[attr][ids],data[attr][:count][ids]),attr
                shift=np.linalg.norm(original["POSITION"]-p[:count],axis=1)
                assert (shift>.00001).sum()==50 and shift.max()<.013
                q=p[tris]*1000.
                n=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0])
                area=np.linalg.norm(n,axis=1)
                align=(n*data["NORMAL"][tris].mean(axis=1)).sum(axis=1)/area
                assert area.min()>.25 and align.min()>.4
                assert np.allclose(weight[count:],1.)
                out["turned_linen_edges"]=(len(tris)-len(faces)-22)//8
                out["crown_triangles"]=22
            else:
                assert np.allclose(weight, 1., atol=.002)
        if suffix == "Lashes" and name == "eudokia":
            assert len(p) == 560 and len(tris) == 280
            assert np.all(tris.reshape((-1,6)) // 4 == np.arange(140)[:,None])
            assert shader["alphaMode"] == "MASK"
        elif suffix == "Lashes":
            # Stable half-open ranges consumed by the optional blink pass.
            # Each upper lid has a 31x5 tube and 31 hair cards. Lower lids
            # have 17 cards each. The remaining 64 cards belong to the brows.
            assert len(p) == 1270
            assert (p[:341, 0] < 0).all() and (p[341:682, 0] > 0).all()
            assert (p[682:784, 0] < 0).all() and (p[784:886, 0] > 0).all()
            assert p[886:, 1].min() > p[:886, 1].max()
            assert p[:682, 1].mean() > p[682:886, 1].max()
            parts = np.searchsorted([341, 682, 784, 886], tris, side="right")
            assert (parts == parts[:, :1]).all()
        if suffix == "Strands":
            assert shader["alphaMode"] == "MASK" and shader["doubleSided"]
            alpha = model.pixels(shader["pbrMetallicRoughness"]["baseColorTexture"]["index"])[:, :, 3]
            assert alpha.min() == 0 and alpha.max() == 255
        out["vertices"] += len(p)
        out["triangles"] += len(tris)
    assert len(set(x["name"] for x in model.g["materials"])) == out["materials"]
    # Decoding all embedded images also checks the glTF / WebP remap.
    for i in range(len(model.g["textures"])):
        img = model.pixels(i)
        assert 1 < min(img.shape[:2]) and img.dtype == np.uint8
    out["textures"] = len(model.g["textures"])
    for key in ["Hands", "Nails"]:
        out[key.lower() + "_unchanged"] = True
    if cfg.motion:
        paths = [COSTUME / role / "clips.glb"]
        if role == rig:
            paths[:0] = [DECODED / rig / "moves.glb", DECODED / rig / "clips.glb"]
        # Arsenal can override an existing action, including flask use.
        actions = {}
        out["motion_sources"] = {}
        for source in paths:
            clips = Model(source)
            out["motion_sources"][source.relative_to(HERE.parent).as_posix()] = sha256(source.read_bytes()).hexdigest()
            for anim in clips.g["animations"]:
                actions[anim["name"]] = (clips, anim)
        assert actions
        out["samples_per_clip"] = cfg.samples
        fractions = np.linspace(0, 1, cfg.samples)
        peak_rigid_error = 0.
        rigid, _ = model.surface(prefix + UNIQUE[name][0])
        anchored = (rigid["WEIGHTS_0"] * (rigid["JOINTS_0"] == head)).sum(axis=1)
        anchors = np.flatnonzero(anchored > .999)
        assert len(anchors) > 30
        ids = anchors[np.linspace(0, len(anchors) - 1, 31).astype(int)]
        rigid_points = np.column_stack([rigid["POSITION"][ids], np.ones(len(ids))])
        if name == "ragna":
            hair, _ = model.surface(prefix + "Hair")
            p = hair["POSITION"] * 100.
            # Follow the centre of all three woven strands at two-centimetre
            # intervals. Ignore the repeated end of each UV ring.
            mesh = next(q for q in model.g["meshes"] if q["name"] == prefix + "Hair")
            spec = mesh["extras"]["plait"]
            offset, rings, stride = (spec[k] for k in ("offset", "rings", "stride"))
            ids3 = np.arange(3 * rings * stride).reshape(3, rings, stride)[:, ::4, :-1] + offset
            nodes = ids3.ravel()
            route = p[ids3].mean(axis=(0, 2))
            spacing = np.linalg.norm(np.diff(route, axis=0), axis=1)
            max_ratio, min_ratio = 1., 1.
        for clips, anim in actions.values():
            transforms = sample_pose(model, clips, anim, fractions)
            assert np.isfinite(transforms).all()
            assert np.allclose(np.linalg.det(transforms[:, head, :3, :3]), 1., atol=.0002)
            mounted = skin(rigid, transforms, ids)
            expected = np.einsum("kij,nj->kni", transforms[:, head, :3], rigid_points)
            peak_rigid_error = max(peak_rigid_error, np.linalg.norm(expected - mounted, axis=-1).max())
            if name == "ragna":
                braid = skin(hair, transforms, nodes).reshape(len(transforms), *ids3.shape, 3)
                braid = braid.mean(axis=(1, 3)) * 100
                ratios = np.linalg.norm(np.diff(braid, axis=1), axis=-1) / spacing[None, :]
                if max_ratio < ratios.max():
                    f_i, seg = np.unravel_index(np.argmax(ratios), ratios.shape)
                    out["peak_stretch"] = {"action": anim["name"], "fraction": float(fractions[f_i]),
                                           "below_eye_cm": round(float(FIT[name].eye_y - route[seg, 1]), 2)}
                min_ratio, max_ratio = min(min_ratio, ratios.min()), max(max_ratio, ratios.max())
        assert peak_rigid_error < .0001
        out.update(clips=len(actions), frames=len(actions) * len(fractions),
                   headgear_error_mm=round(float(peak_rigid_error) * 1000., 6))
        if name == "ragna":
            out["braid_segment_length_ratio"] = [round(float(min_ratio), 4), round(float(max_ratio), 4)]
            assert .71 < min_ratio and max_ratio < 1.42, out["braid_segment_length_ratio"]
    return out


def check_plates():
    """Check the camera plates after rendering the recipe in README.md."""
    root = HERE / "checks"
    distinct = set()

    def plate(path, size=None):
        with Image.open(path) as image:
            if size is not None:
                assert image.size == (size, size), path
            data = np.asarray(image.convert("RGB"))
            assert data.std() > 10, path
            digest = sha256(data.tobytes()).digest()
            assert digest not in distinct, path
            distinct.add(digest)
            return data

    anchors = ("profile-left", "three-quarter-left", "front", "three-quarter-right", "profile-right")
    for name, (role, rig) in MODELS.items():
        for yaw, anchor in zip((-90, -45, 0, 45, 90), anchors):
            file = f"{name}_{yaw}.png"
            plate(root / "Matched" / file, 686)
            if role == rig:
                plate(root / "Original" / file, 686)
            else:
                plate(ART / name / "images" / f"head-{anchor}.png")
        plate(root / "Matched" / f"{name}_180.png", 686)
        plate(ORIGINAL / "public/ui/portraits" / f"{name}.webp" if role == rig else ART / f"{name}.png")
        for yaw in (-60, 28, 155):
            plate(root / "Combat" / f"{name}_{yaw}.png", 780)

    # Locked 548 px front camera. The central 5 x 5 patch samples the pupil,
    # the adjacent 5 x 5 patch samples the white on the brighter side of each
    # eye. These are display-referred luma values, not estimates of lighting.
    samples = {}
    for group in ("Baseline", "Film"):
        frame = plate(root / group / "eudokia_0.png", 548)
        plate(root / group / "eudokia_32.png", 548)
        luma = frame @ np.array([.2126, .7152, .0722])

        def median(x):
            return round(float(np.median(luma[239:244, x - 2:x + 3])), 2)

        samples[group] = {side: {"pupil": median(x), "white": median(x - 14)}
                          for side, x in (("right", 215), ("left", 332))}
    for side in ("right", "left"):
        before, after = (samples[k][side] for k in ("Baseline", "Film"))
        assert abs(before["white"] - after["white"]) < 10.
        assert after["pupil"] < before["pupil"] - 20.
    return {"distinct_images": len(distinct), "archer_luma_0_to_255": samples}


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--draft", action="store_true")
    ap.add_argument("--motion", action="store_true")
    ap.add_argument("--plates", action="store_true", help="Check the published comparison and cornea tests")
    ap.add_argument("--samples", type=int, default=9)
    if not __debug__:
        ap.error("Verification requires Python assertions. Remove -O or PYTHONOPTIMIZE.")
    config = ap.parse_args()
    if config.plates and config.draft:
        ap.error("The comparison viewer displays the published models.")
    assert config.samples >= 3
    result = {}
    for hero in MODELS:
        result[hero] = verify(hero, config)
        print(hero, result[hero], flush=True)
    check_root = HERE / "checks"
    check_root.mkdir(exist_ok=True)
    label = ("working" if config.draft else "published") + ("_motion" if config.motion else "")
    (check_root / (label + ".json")).write_text(json.dumps(result, indent=2) + "\n", encoding="utf8")
    if config.plates:
        plates = check_plates()
        print("Comparison plates", plates)
        (check_root / "plates.json").write_text(json.dumps(plates, indent=2) + "\n", encoding="utf8")
