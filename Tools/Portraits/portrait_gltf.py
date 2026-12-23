"""The body rig remains unchanged. This file reads its decoded glTF and writes
only replacement skinned surfaces, keeping the original joints and inverse binds.
"""
from __future__ import annotations

from copy import deepcopy
import io
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image


HERE = Path(__file__).resolve().parent
ART = HERE.parents[1] / "Art" / "Portraits"
DECODED = HERE.parent / "Actors" / "Decoded"
ORIGINAL = HERE.parents[2] / "Threejs"
FIGHTERS = {
    "ragna": ("varangian", "kandelaptes"),
    "niketas": ("spatharios", "martim"),
    "irene": ("melodos", "toxotes"),
    "yusuf": ("alchemist", "martim"),
    "thekla": ("kandelaptes", "kandelaptes"),
}
MODELS = {**FIGHTERS, "eudokia": ("toxotes", "toxotes")}

_dtypes = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
_sizes = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def normalize(p):
    return p / np.maximum(1e-12, np.linalg.norm(p, axis=-1, keepdims=True))


def normals(vertices, indices, weld=False):
    """Area-weight the normals, welding the UV seam of a continuous surface."""
    parts = vertices[indices]
    raw = np.cross(parts[:, 1] - parts[:, 0], parts[:, 2] - parts[:, 0])
    if weld:
        _, mapping = np.unique(vertices.round(5), axis=0, return_inverse=True)
        mapping = mapping.reshape(-1)
    else:
        mapping = np.arange(len(vertices))
    total = np.zeros((len(vertices), 3), np.float64)
    for col in indices.T:
        np.add.at(total, mapping[col], raw)
    result = normalize(total[mapping])
    result[np.linalg.norm(result, axis=1) < 0.1] = (0, 1, 0)
    return result.astype("f")


class Model:
    """Decode the uncompressed buffer views exported by Tools/Actors."""
    def __init__(self, path: Path):
        self.path = path
        buf = path.read_bytes()
        magic, version, total, size, typ = struct.unpack_from("<4sIII4s", buf)
        assert magic == b"glTF" and version == 2 and total == len(buf) and typ == b"JSON"
        self.g = json.loads(buf[20:20 + size])
        self.binary = memoryview(buf)[28 + size:]
        assert "EXT_meshopt_compression" not in self.g.get("extensionsUsed", ())
        self.meshes = {mesh["name"]: mesh["primitives"][0] for mesh in self.g.get("meshes", ())}
        if self.g.get("skins"):
            self.skin = self.g["skins"][0]
            self.joints = [self.g["nodes"][i]["name"] for i in self.skin["joints"]]
            self.bind = self.read(self.skin["inverseBindMatrices"])

    @classmethod
    def source(cls, name):
        _, rig = MODELS[name]
        return cls(DECODED / rig / ("martim.glb" if rig == "martim" else "model.glb"))

    def view(self, i):
        src = self.g["bufferViews"][i]
        off = src.get("byteOffset", 0)
        return self.binary[off:off + src["byteLength"]]

    def read(self, i):
        a = self.g["accessors"][i]
        arr = np.frombuffer(self.view(a["bufferView"]), _dtypes[a["componentType"]],
                            count=a["count"] * _sizes[a["type"]], offset=a.get("byteOffset", 0))
        arr = arr.reshape(a["count"], _sizes[a["type"]])
        if a.get("normalized"):
            return np.maximum(arr.astype("f") / np.iinfo(arr.dtype).max, -1.)
        return arr.copy()

    def surface(self, name):
        p = self.meshes[name]
        attrs = {key: self.read(i) for key, i in p["attributes"].items()}
        return attrs, self.read(p["indices"]).reshape(-1, 3).astype("i")

    def material(self, name):
        return deepcopy(self.g["materials"][self.meshes[name]["material"]])

    def texture(self, i):
        src = self.g["textures"][i]
        key = src["source"] if "source" in src else src["extensions"]["EXT_texture_webp"]["source"]
        image = self.g["images"][key]
        return self.view(image["bufferView"]).tobytes(), image["mimeType"]

    def pixels(self, i):
        return np.asarray(Image.open(io.BytesIO(self.texture(i)[0])))


class Output:
    """glTF 2.0 skinned patch with a self-contained rig, maps and materials."""
    def __init__(self, name, src: Model):
        self.name, self.src = name, src
        self.data = bytearray()
        self.texture_table = {}
        self.stats = {}
        self.g = dict(
            asset={"version": "2.0", "generator": "Constantinople Vigil / " + name.title()},
            scene=0, scenes=[{"nodes": [src.skin["skeleton"]]}],
            nodes=deepcopy(src.g["nodes"][:len(src.joints)]),
            skins=[deepcopy(src.skin)], accessors=[], bufferViews=[], images=[],
            textures=[], meshes=[], materials=[],
        )
        assert src.skin["joints"] == list(range(len(src.joints)))
        assert all("mesh" not in n for n in self.g["nodes"])
        self.g["skins"][0]["inverseBindMatrices"] = self.write_stream(src.bind)

    def buffer_view(self, blob):
        idx = len(self.g["bufferViews"])
        self.g["bufferViews"].append(dict(buffer=0, byteOffset=len(self.data), byteLength=len(blob)))
        self.data.extend(blob)
        self.data.extend(bytes((-len(self.data)) % 4))
        return idx

    def write_stream(self, a, component=5126, normalized=False, bounds=False):
        a = np.asarray(a, dtype=_dtypes[component], order="C")
        assert np.isfinite(a).all()
        spec = dict(bufferView=self.buffer_view(a.tobytes()), count=len(a),
                    type=next(k for k, v in _sizes.items() if v == a.shape[1]),
                    componentType=component)
        if normalized:
            spec["normalized"] = True
        if bounds:
            spec.update(min=a.min(axis=0).tolist(), max=a.max(axis=0).tolist())
        self.g["accessors"].append(spec)
        return len(self.g["accessors"]) - 1

    def add_texture(self, key, data, mime):
        if key in self.texture_table:
            return {"index": self.texture_table[key]}
        idx = len(self.g["images"])
        self.g["images"].append({"name": self.name + "_" + key, "mimeType": mime,
                                 "bufferView": self.buffer_view(data)})
        if mime == "image/webp":
            self.g["extensionsRequired"] = self.g["extensionsUsed"] = ["EXT_texture_webp"]
            self.g["textures"].append({"extensions": {"EXT_texture_webp": {"source": idx}}})
        else:
            self.g["textures"].append({"source": idx})
        self.texture_table[key] = idx
        return {"index": idx}

    def texture(self, key, arr, quality=94):
        """Encode a procedural PBR map on the mesh UV layout."""
        buf = io.BytesIO()
        Image.fromarray(arr.clip(0, 255).astype("uint8")).save(buf, "WEBP", quality=quality, method=4)
        return self.add_texture(key, buf.getvalue(), "image/webp")

    def remap(self, original, overrides=None):
        """Copy the original material's texture indices into the new document."""
        m = self.src.material(original)
        for owner in (m, m["pbrMetallicRoughness"]):
            for key, val in list(owner.items()):
                if isinstance(val, dict) and key.endswith("Texture"):
                    if overrides and key in overrides:
                        owner[key] = overrides[key]
                        continue
                    i = val["index"]
                    owner[key] = self.add_texture("map_" + str(i), *self.src.texture(i))
        return m

    def append(self, name, attrs, faces, mat):
        length = len(attrs["POSITION"])
        assert len(faces) and faces.min() >= 0 and faces.max() < length
        assert attrs["JOINTS_0"].max() < len(self.src.joints)
        assert np.allclose(attrs["WEIGHTS_0"].sum(axis=1), 1, atol=0.005)
        assert all(len(a) == length for a in attrs.values())
        verts = {}
        for key, a in attrs.items():
            if key == "JOINTS_0":
                verts[key] = self.write_stream(a, 5121)
            elif key == "COLOR_0":
                if a.shape[1] == 3:
                    a = np.column_stack([a, np.ones(len(a))])
                verts[key] = self.write_stream((a.clip(0, 1) * 255).round(), 5121, normalized=True)
            else:
                verts[key] = self.write_stream(a, bounds=(key == "POSITION"))
        ix = self.write_stream(faces.reshape(-1, 1), 5123 if length < 65535 else 5125)
        full = self.name.title() + "_" + name.replace(" ", "_")
        mat["name"] = full
        prim = dict(attributes=verts, indices=ix, material=len(self.g["materials"]))
        self.g["materials"].append(mat)
        self.g["scenes"][0]["nodes"].append(len(self.g["nodes"]))
        self.g["nodes"].append(dict(name=full, mesh=len(self.g["meshes"]), skin=0))
        self.g["meshes"].append(dict(name=full, primitives=[prim]))
        self.stats[name] = {"vertices": length, "triangles": len(faces)}

    def packet(self):
        self.g["buffers"] = [dict(byteLength=len(self.data))]
        header = json.dumps(self.g, separators=(",", ":")).encode()
        header += b" " * ((-len(header)) % 4)
        block = struct.pack("<4sIII4s", b"glTF", 2, 28 + len(header) + len(self.data), len(header), b"JSON")
        block += header + struct.pack("<I4s", len(self.data), b"BIN\x00") + self.data
        return block

    def save(self, hide, publish):
        block = self.packet()
        out = HERE / ("out" if publish else "work") / MODELS[self.name][0]
        out.mkdir(exist_ok=True, parents=True)
        temp = out / "face.tmp"
        temp.write_bytes(block)
        saved = Model(temp)
        stats = self.stats
        if self.name in ("ragna", "irene") or (self.name == "eudokia" and "Madder" in hide):
            from finish import refine
            polished, hide = refine(self.name, saved, list(hide))
            block = polished.packet()
            stats = polished.stats
            temp.write_bytes(block)
            saved = Model(temp)
        # Apply the authored pigments only to a fully dressed, fresh rig.
        # The previous fit, iris and scarf pass is the input to this stage.
        if any(key.endswith(("_Hair", "_Madder", "_Beard")) for key in saved.meshes):
            from Portraiture.portraits import RELEASED, author
            if self.name in RELEASED:
                final, hide, _ = author(self.name, saved, hide)
                block, stats = final.packet(), final.stats
                temp.write_bytes(block)
                saved = Model(temp)
                if self.name in ("eudokia", "thekla", "ragna"):
                    from Portraiture.Profile.revise import refine as details
                    final, hide, _ = details(self.name, saved, hide)
                    block, stats = final.packet(), final.stats
                    temp.write_bytes(block)
                    saved = Model(temp)
                elif self.name in ("niketas", "irene"):
                    from Portraiture.Atelier.atelier import author as grooming
                    final, _ = grooming(self.name, saved)
                    block, stats = final.packet(), final.stats
                    temp.write_bytes(block)
                    saved = Model(temp)
        assert saved.joints == self.src.joints and np.array_equal(saved.bind, self.src.bind)
        temp.replace(out / "face.glb")
        temp.write_text(json.dumps({"hide": hide, "tints": {}}, indent=2) + "\n", encoding="utf8")
        temp.replace(out / "face.json")
        (out / "stats.json").write_text(json.dumps(stats, indent=2) + "\n", encoding="utf8")
        print(self.name, len(saved.meshes), "surfaces,", sum(k["triangles"] for k in stats.values()),
              "triangles,", len(block), "bytes,", out / "face.glb")
