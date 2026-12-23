"""Validate exported game assets, including the animation data in the binary skin.

Run with normal Python. No editor, DCC, project generation or original GLBs required.
"""
import argparse
import hashlib
import io
import json
import re
import struct
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.spatial import ConvexHull
from scipy.spatial.transform import Rotation

ROOT = Path(__file__).resolve().parent
HOSTS = {"lamp_moth": "Moth", "marble_mourner": "Mourner",
         "porphyry_empress": "Empress", "quadriga": "Quadriga"}
DTYPES = {5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def native_actions(kind):
    text = (ROOT.parent.parent / "Source/Vigil/VigilMonsters.cpp").read_text(encoding="utf8")
    scope = text.split("FMove " + HOSTS[kind] + "[]")[1].split("};", 1)[0]
    found = re.findall(r'\{TEXT\("(\w+)"\),\s*(\d+),\s*(\d+),\s*(\d+),', scope)
    return {name: np.cumsum([int(w), int(a), int(r)]) / 1000 for name, w, a, r in found}


class Skin:
    def __init__(self, kind):
        folder = ROOT / "Models" / kind
        self.kind = kind
        self.meta = json.loads((folder / "model.json").read_text(encoding="utf8"))
        data = (folder / self.meta["model"]).read_bytes()
        self.sha = hashlib.sha256(data).hexdigest()
        magic, version, n, size, tag = struct.unpack_from("<4sIII4s", data)
        assert magic == b"glTF" and version == 2 and n == len(data) and tag == b"JSON"
        self.g = json.loads(data[20:20+size])
        n, tag = struct.unpack_from("<I4s", data, 20+size)
        self.binary = memoryview(data)[28+size:]
        assert tag == b"BIN\0" and n == len(self.binary) == self.g["buffers"][0]["byteLength"]
        for image in self.g["images"]:
            with Image.open(io.BytesIO(self.view(image["bufferView"]))) as texture:
                assert texture.width >= 128 and texture.height >= 128
                texture.verify()
        self.joints = self.g["skins"][0]["joints"]
        nodes = self.g["nodes"][:len(self.joints)]
        self.names = [node["name"] for node in nodes]
        assert self.joints == list(range(len(nodes))) and len(set(self.names)) == len(nodes)
        self.parents = {j: i for i, node in enumerate(nodes) for j in node.get("children", [])}
        assert set(self.parents) == set(range(1, len(nodes)))
        assert all(parent < child for child, parent in self.parents.items())
        self.local = np.tile(np.eye(4), (len(nodes), 1, 1))
        self.local[:, :3, 3] = [node["translation"] for node in nodes]
        self.bind_inverse = self.array(self.g["skins"][0]["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        self.world = self.global_transforms(self.local[None].copy())[0]
        np.testing.assert_allclose(self.world @ self.bind_inverse, np.broadcast_to(np.eye(4), self.world.shape), atol=1.e-6)
        for socket in self.meta["sockets"].values():
            assert socket["bone"] in self.names and np.isfinite(socket["offset"]).all()
        pieces = self.g["meshes"][0]["primitives"]
        self.vertices, self.indices, self.weights = [], [], []
        self.triangles = 0
        for piece in pieces:
            attr = {name: self.array(i) for name, i in piece["attributes"].items()}
            v, j, w = attr["POSITION"], attr["JOINTS_0"], attr["WEIGHTS_0"]
            assert all(len(x) == len(v) for x in attr.values())
            assert j.max() < len(nodes) and w.min() >= 0 and w.max() <= 1
            np.testing.assert_allclose(w.sum(axis=1), 1., atol=1.e-5)
            np.testing.assert_allclose(np.linalg.norm(attr["NORMAL"], axis=1), 1., atol=1.e-5)
            faces = self.array(piece["indices"]).reshape(-1, 3)
            assert faces.max() < len(v)
            self.triangles += len(faces)
            self.vertices.append(v)
            self.indices.append(j)
            self.weights.append(w)
        assert self.triangles == self.meta["triangles"]
        self.vertices = np.concatenate(self.vertices)
        self.indices = np.concatenate(self.indices)
        self.weights = np.concatenate(self.weights)
        assert self.vertices[:, 1].min() >= -.005
        self.actions = {a["name"]: a for a in self.g["animations"]}
        assert set(self.actions) == set(self.meta["clips"])
        assert {"spawn", "idle", "walk", "staggered", "hit_light", "hit_heavy", "death", "executed"} <= set(self.actions)
        expected = native_actions(kind)
        assert expected and set(expected) == {k for k, v in self.meta["clips"].items() if "contact" in v}
        for name, times in expected.items():
            m = self.meta["clips"][name]
            np.testing.assert_allclose([m["contact"], m["activeEnd"], m["duration"]], times, atol=1.e-6)

    def view(self, i):
        v = self.g["bufferViews"][i]
        start = v.get("byteOffset", 0)
        b = self.binary[start:start+v["byteLength"]]
        assert len(b) == v["byteLength"]
        return b

    def array(self, i):
        a = self.g["accessors"][i]
        vals = np.frombuffer(self.view(a["bufferView"]), DTYPES[a["componentType"]])
        v = vals.reshape(a["count"], WIDTHS[a["type"]])
        assert np.isfinite(v).all()
        return v

    def global_transforms(self, poses):
        for child in self.joints[1:]:
            poses[:, child] = poses[:, self.parents[child]] @ poses[:, child]
        return poses

    def motion(self, name):
        clip, marks = self.actions[name], self.meta["clips"][name]
        t = self.array(clip["samplers"][0]["input"]).ravel()
        assert t[0] == 0 and (np.diff(t) > 0).all() and abs(t[-1] - marks["duration"]) < 1.e-5
        poses = np.tile(self.local, (len(t), 1, 1, 1))
        for track in clip["channels"]:
            sampler = clip["samplers"][track["sampler"]]
            assert sampler["interpolation"] == "LINEAR"
            np.testing.assert_array_equal(self.array(sampler["input"]).ravel(), t)
            j, field = track["target"]["node"], track["target"]["path"]
            v = self.array(sampler["output"])
            assert len(v) == len(t)
            if field == "rotation":
                np.testing.assert_allclose(np.linalg.norm(v, axis=1), 1., atol=1.e-5)
                assert (np.sum(v[1:] * v[:-1], axis=1) >= 0).all()
                poses[:, j, :3, :3] = Rotation.from_quat(v).as_matrix()
            elif field == "translation":
                poses[:, j, :3, 3] = v
            else:
                raise ValueError(f"Unexpected {name} {field} track")
        world = self.global_transforms(poses)
        if marks["loop"]:
            np.testing.assert_allclose(world[0], world[-1], atol=1.e-5, err_msg=name)
        return t.astype(float), world

    def footing(self, clip, t, world):
        # Measure sole vertices in world space through the actual binary rig.
        # Remove authored forward travel during the support phase of each limb.
        walk = clip == "walk"
        data = self.meta["clips"][clip]
        speed = data["speed"] if walk else 15.3 / (data["activeEnd"] - data["contact"])
        period = (data["duration"] if walk else data["activeEnd"] - data["contact"]) / 3
        t = t - data.get("contact", 0.)
        active = (t >= 0) & (t <= 3*period + 1.e-6)
        slips, planted, lift = [], [], []
        for j, name in enumerate(self.names):
            if not name.endswith("_hoof"):
                continue
            mask = ((self.indices == j) & (self.weights > .9999)).any(axis=1) & (self.vertices[:, 1] < .05)
            assert mask.any()
            points = np.c_[self.vertices[mask], np.ones(mask.sum())]
            sole = (world[:, j] @ self.bind_inverse[j] @ points.T).transpose(0, 2, 1)
            height = sole[:, :, 1].min(axis=1)
            ground = sole[:, :, 2].mean(axis=1) + speed*t
            phase = ((.5 if walk else .49) if name.startswith("hind") else 0.) + ((.5 if walk else .17) if "L_" in name else 0.)
            cycle = phase + t / period
            stance = active & (cycle % 1 < (.44 if walk else .238))
            planted.extend(height[stance])
            lift.extend(height[active])
            for interval in np.unique(np.floor(cycle[stance])):
                positions = ground[stance & (np.floor(cycle) == interval)]
                if len(positions) > 1:
                    slips.append(float(np.ptp(positions)))
        assert len(slips) >= 8 and max(slips) < .002 and min(planted) > -.002 and max(planted) < .02
        return {"support_intervals": len(slips), "max_slip_mm": round(max(slips)*1000, 4),
                "sole_min_mm": round(float(min(lift))*1000, 3), "swing_clearance_mm": round(float(max(lift))*1000, 2)}

    def carriage(self, frames):
        """Measure each animated bridle's support towards the front and side."""
        # These circles constrain solid scenery, never the reach of a player.
        # Account for the bone recentering used by the runtime's last horse.
        limits = {"outer": (1.54, 2.52, .75), "inner": (.51, 2.74, .70), "single": (0, 2.78, .98)}
        required = {k: 0. for k in limits}
        maximum = 0.
        def measure(which, x, z):
            cx, cz, _ = limits[which]
            reach = np.hypot(np.maximum(x-cx, 0), np.maximum(z-cz, 0))
            required[which] = max(required[which], float(reach.max()))
        for h in range(4):
            sign = 1 if h % 2 else -1
            outer = h < 2
            anchor = self.names.index(f"head{h}")
            theta = np.deg2rad(30 if outer else 5)
            for part in ("head", "poll", "jaw"):
                j = self.names.index(f"{part}{h}")
                # The cheek blends poll and jaw. Include every vertex affected
                # by either joint. Their weighted position remains inside the
                # convex envelope of the individual transforms.
                mask = ((self.indices == j) & (self.weights > 0)).any(axis=1)
                p = self.vertices[mask]
                p = p[ConvexHull(p).vertices]
                points = np.c_[p, np.ones(len(p))]
                for i in range(0, len(frames), 32):
                    a = frames[i:i+32]
                    v = a[:, j] @ self.bind_inverse[j] @ points.T
                    x, z = sign * v[:, 0], v[:, 2]
                    maximum = max(maximum, float(z.max()))
                    measure("outer" if outer else "inner", x, z)
                    rx, rz = sign * a[:, anchor, 0, 3:4], a[:, anchor, 2, 3:4]
                    u = (x-rx)*np.cos(theta) - (z-rz)*np.sin(theta) + rx - (.42 if outer else .16)
                    w = (x-rx)*np.sin(theta) + (z-rz)*np.cos(theta) + rz
                    measure("single", np.abs(u), w)
        for key, value in required.items():
            assert value < limits[key][2], f"{key} animated reach {value:.3f} exceeds arena support"
        return {"furthest_muzzle_m": round(maximum, 3),
                "outward_radius_m": {k: round(v, 3) for k, v in required.items()}}

    def porphyry(self):
        # Quantify what actually made it into the GLB. A uniform purple
        # tint would suppress the pale inclusions across the whole material.
        def channel(pbr, name):
            source = self.g["textures"][pbr[name]["index"]]["source"]
            view = self.g["images"][source]["bufferView"]
            with Image.open(io.BytesIO(self.view(view))) as texture:
                return np.array(texture, dtype=float) / 255.

        stats = {}
        for material in self.g["materials"]:
            name = material["name"]
            if name not in ("stone", "split", "portrait"):
                continue
            pbr = material["pbrMetallicRoughness"]
            srgb = channel(pbr, "baseColorTexture")
            factor = np.asarray(pbr["baseColorFactor"][:3])
            linear = np.where(srgb > .04045, ((srgb + .055)/1.055)**2.4, srgb/12.92)
            rough = channel(pbr, "metallicRoughnessTexture")[:, :, 1] * pbr["roughnessFactor"]
            pale = np.min(linear*factor, axis=-1) > .23
            stats[name] = {"mean_roughness": round(float(rough.mean()), 3),
                           "pale_texels_percent": round(float(pale.mean()*100), 3)}
        stone = stats["stone"]
        assert stone["mean_roughness"] < .45 and stats["split"]["mean_roughness"] > .65
        assert .3 < stone["pale_texels_percent"] < 10
        assert stats["portrait"]["pale_texels_percent"] < stone["pale_texels_percent"]
        return stats

    def report(self):
        stats = {"sha256": self.sha, "triangles": self.triangles, "joints": len(self.joints),
                 "clips": len(self.actions), "actions": list(native_actions(self.kind)),
                 "size_xyz_m": np.ptp(self.vertices.astype(float), axis=0).round(3).tolist(),
                 "floor_cm": round(float(self.vertices[:, 1].min())*100, 2), "motion_samples": 0}
        if self.kind == "porphyry_empress":
            stats["stone_surfaces"] = self.porphyry()
        moving = []
        for clip in self.actions:
            t, world = self.motion(clip)
            stats["motion_samples"] += len(t)
            if self.kind == "quadriga":
                if clip not in ("death", "executed"):
                    moving.append(world)
                if clip in ("walk", "chariot_charge"):
                    stats[clip] = self.footing(clip, t, world)
                elif clip in ("idle", "bite", "furnace", "scream"):
                    peaks = []
                    for h in range(4):
                        head, poll, jaw = (self.names.index(f"{bone}{h}") for bone in ("head", "poll", "jaw"))
                        assert self.parents[jaw] == poll and self.parents[poll] == head
                        joint = np.linalg.inv(world[:, poll]) @ world[:, jaw]
                        axes = Rotation.from_matrix(joint[:, :3, :3]).as_rotvec()
                        angles = np.rad2deg(np.linalg.norm(axes, axis=-1))
                        # Movement follows the direction of the poll, even on
                        # the outer necks which face away from the body's axis.
                        yaw = np.radians((-31, 31, -5, 5)[h])
                        drift = axes @ np.array([np.sin(yaw), 0, np.cos(yaw)])
                        assert abs(drift).max() < 1.e-4 and abs(axes[:, 1]).max() < 1.e-4
                        assert (.2 if clip == "idle" else 4.5) <= angles.max() <= (1.5 if clip == "idle" else 11.5)
                        peaks.append(round(float(angles.max()), 2))
                    lead = {"furnace": 0, "scream": 1, "bite": 3}.get(clip)
                    if lead is not None:
                        assert int(np.argmax(peaks)) == lead, f"The wrong horse leads {clip}"
                    stats.setdefault("jaw_peak_degrees", {})[clip] = peaks
        if moving:
            stats["clearance"] = self.carriage(np.concatenate(moving))
        print(self.kind, stats["triangles"], "triangles,", stats["clips"], "clips,", stats["motion_samples"], "poses")
        return stats


def rebuild():
    # Compare to a clean export without replacing live source files while
    # another process prepares native meshes.
    import moth
    import quadriga
    import statues
    import studio
    saved = studio.OUT
    with tempfile.TemporaryDirectory(prefix="verification-", dir=ROOT) as temp:
        studio.OUT = Path(temp)
        try:
            moth.build()
            statues.build(False)
            statues.build(True)
            quadriga.build()
            for kind in HOSTS:
                for file in ("model.glb", "model.json"):
                    a = (studio.OUT / kind / file).read_bytes()
                    b = (saved / kind / file).read_bytes()
                    assert a == b, f"Changed export {kind}/{file}"
        finally:
            studio.OUT = saved


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Checks require normal Python mode")
    parser = argparse.ArgumentParser()
    parser.add_argument("--rebuild", action="store_true", help="Compare a fresh export byte for byte")
    if parser.parse_args().rebuild:
        rebuild()
    results = {kind: Skin(kind).report() for kind in HOSTS}
    folder = ROOT / "Proof"
    folder.mkdir(exist_ok=True)
    (folder / "measurements.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf8")
    print("Verified", sum(r["motion_samples"] for r in results.values()), "exported poses")
