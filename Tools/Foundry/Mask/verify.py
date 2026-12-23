"""Read-only check of the Bellfounder's texture tiles and optional skinned GLB.

A fresh cast is generated in memory, then compared against every decoded
texel in the exported body. The report belongs in Saved, outside the cook.
"""
import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image

from patina import cast, SIZE, TINT


HERE = Path(__file__).resolve().parent
OUT = HERE.parents[2] / "Saved/Next/Foundry/Mask"
MODEL = HERE.parent / "Models/bellfounder/model.glb"
STUDY = OUT.parent / "Study/bellfounder/model.glb"
SUFFIX = ("albedo", "orm", "normal")


def distribution(points):
    return [round(float(x), 4) for x in np.quantile(points, [.05, .5, .95])]


def check(style, tiles, samples):
    hashes = {}
    seams = {}
    for key, pixels in zip(SUFFIX, tiles):
        assert pixels.shape == (SIZE, SIZE, 3) and pixels.dtype == np.uint8
        assert pixels.flags.c_contiguous
        hashes[key] = sha256(pixels.tobytes()).hexdigest()
        if samples:
            image = OUT / (style + "-" + ("base" if key == "albedo" else key) + ".png")
            with Image.open(image) as png:
                assert png.mode == "RGB" and np.array_equal(pixels, np.asarray(png)), image
        # A periodic sampled signal needn't repeat the first texel at the
        # end. Its cross-edge derivative should be comparable to rows and
        # columns inside the tile. Allow for small isolated corrosion spots.
        values = pixels.astype(np.float32)
        ratios = []
        for axis in (0, 1):
            seam = abs(values.take(0, axis=axis) - values.take(-1, axis=axis)).mean()
            interior = abs(np.diff(values, axis=axis)).mean()
            assert interior > .2 and 0 < seam < 2.2*interior, (key, axis, seam, interior)
            ratios.append(round(float(seam/interior), 3))
        seams[key] = ratios
    base, orm, n = (pixels.astype(np.float32)/255. for pixels in tiles)
    n = 2.*n - 1.
    assert np.all(n[:, :, 2] > 0.)
    assert abs(np.linalg.norm(n, axis=2) - 1.).max() < .007
    clear = orm[:, :, 2] > .95
    mineral = orm[:, :, 2] < .7
    # The darker oxide should remain diffuse and rougher than exposed metal.
    assert np.median(orm[:, :, 1][mineral]) > np.median(orm[:, :, 1][clear]) + .1
    assert (base[:, :, 2] - base[:, :, 0])[mineral].mean() > .2
    assert np.all(orm[:, :, 0] > .53)
    base_range = (.78, .94) if style == "patinated" else (.86, .98)
    assert base_range[0] <= np.median(base[clear]) <= base_range[1]
    coverage = float(np.mean(mineral))
    low, high = (.08, .32) if style == "patinated" else (.002, .08)
    assert low <= coverage <= high
    return {
        "reference_tint_srgb": TINT[style],
        "metal_albedo_q05_q50_q95": distribution(base[clear]),
        "roughness_after_060": distribution(orm[:, :, 1]*.60),
        "metallic_after_083": distribution(orm[:, :, 2]*.83),
        "oxidised_fraction": round(coverage, 5),
        "cross_edge_step_over_internal_step": seams,
        "rgb_sha256": hashes,
    }


def read_packet(path, tiles):
    raw = path.read_bytes()
    magic, version, total, length, kind = struct.unpack_from("<4sIII4s", raw)
    assert magic == b"glTF" and version == 2 and total == len(raw) and kind == b"JSON"
    doc = json.loads(raw[20:20+length])
    start = 20 + length
    length, kind = struct.unpack_from("<I4s", raw, start)
    assert kind == b"BIN\x00" and start + 8 + length == total
    binary = memoryview(raw)[start+8:]
    checked = {}
    for i, texture in enumerate(doc["textures"]):
        source = doc["images"][texture["source"]]
        key = source["name"]
        if key not in tiles:
            continue
        view = doc["bufferViews"][source["bufferView"]]
        offset = view.get("byteOffset", 0)
        with Image.open(BytesIO(binary[offset:offset+view["byteLength"]])) as image:
            assert image.mode == "RGB" and np.array_equal(np.asarray(image), tiles[key]), key
        if "sampler" in texture:
            sampler = doc["samplers"][texture["sampler"]]
            assert all(sampler.get(axis, 10497) == 10497 for axis in ("wrapS", "wrapT"))
        checked[i] = key
    assert set(checked.values()) == set(tiles)
    bindings = {}
    for mat in doc["materials"]:
        pbr = mat["pbrMetallicRoughness"]
        if "baseColorTexture" not in pbr:
            continue
        base = checked.get(pbr["baseColorTexture"]["index"])
        if not base:
            continue
        style = base.removesuffix("_albedo")
        assert style in TINT
        expected = style + "_orm"
        assert checked[pbr["metallicRoughnessTexture"]["index"]] == expected
        assert checked[mat["occlusionTexture"]["index"]] == expected
        assert checked[mat["normalTexture"]["index"]] == style + "_normal"
        bindings[mat["name"]] = {
            "style": style, "metallic_scale": pbr["metallicFactor"],
            "roughness_scale": pbr["roughnessFactor"], "normal_scale": mat["normalTexture"]["scale"],
        }
    assert bindings["bell metal"]["style"] == "patinated"
    assert bindings["raised gilding"]["style"] == "chased"
    assert bindings["polished mask"]["style"] == "chased"
    return {"bytes": len(raw), "sha256": sha256(raw).hexdigest(),
            "images_checked": len(checked), "bindings": bindings}


def run(settings):
    report = {}
    pixels = {}
    for style in TINT:
        mats = cast(style)
        report[style] = check(style, mats, settings.samples)
        pixels.update({style + "_" + key: arr for key, arr in zip(SUFFIX, mats)})
        print("Material OK", style, flush=True)
    prefix = ""
    if settings.model or settings.study:
        path = STUDY if settings.study else MODEL
        report["model"] = read_packet(path, pixels)
        prefix = "study-" if settings.study else "actor-"
        print("GLB OK", path, len(report["model"]["bindings"]), "surfaces")
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / (prefix + "tiles.json")).write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    choice = parser.add_mutually_exclusive_group()
    choice.add_argument("--model", action="store_true")
    choice.add_argument("--study", action="store_true")
    parser.add_argument("--samples", action="store_true", help="Also compare the saved PNGs")
    if not __debug__:
        parser.error("Run without optimisation so assertions are active.")
    run(parser.parse_args())
