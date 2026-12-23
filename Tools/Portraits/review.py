"""Open the actual exported patches in a clean Blender process for fit review.
Run through the shared Threejs tools/blender.mjs queue, see README.
"""
import argparse
import json
import math
from pathlib import Path
import re
import sys

import bmesh
import bpy
from mathutils import Vector

BASE = Path(__file__).resolve().parent
ROLES = {
    "ragna": ("varangian", "kandelaptes", 1.523, .335, .085),
    "niketas": ("spatharios", "martim", 1.633, .355, .08),
    "irene": ("melodos", "toxotes", 1.594, .340, .06),
    "yusuf": ("alchemist", "martim", 1.633, .355, .08),
    "thekla": ("kandelaptes", "kandelaptes", 1.523, .375, .085),
    "eudokia": ("toxotes", "toxotes", 1.594, .35, .065),
}


def load(path):
    before = set(bpy.data.objects)
    result = bpy.ops.import_scene.gltf(filepath=str(path), import_pack_images=True)
    assert result == {"FINISHED"}
    return set(bpy.data.objects) - before


def trim_outfit(suit, objects):
    """Match the Arsenal upper-accessory filter while preserving shoe geometry."""
    rule = suit / "filter.mjs"
    if not rule.is_file():
        return
    line = re.search(r'name\s*===\s*"([^"]+)"\s*&&\s*y\s*>\s*([.0-9]+)', rule.read_text())
    if not line:
        raise ValueError(f"Update this review for a changed outfit filter at {rule}")
    name, height = line.groups()
    obj = next(o for o in objects if o.name == name and o.type == "MESH")
    # glTF +Y becomes Blender +Z when importing.
    mesh = bmesh.new()
    try:
        mesh.from_mesh(obj.data)
        above = [f for f in mesh.faces if (obj.matrix_world @ f.calc_center_median()).z > float(height)]
        assert 0 < len(above) < len(mesh.faces)
        bmesh.ops.delete(mesh, geom=above, context="FACES")
        mesh.to_mesh(obj.data)
        obj.data.update()
    finally:
        mesh.free()


def look(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


def spot(name, target, offset, temperature, power, size):
    lamp = bpy.data.lights.new(name, "AREA")
    lamp.energy = power
    lamp.color = temperature
    lamp.shape = "DISK"
    lamp.size = size
    obj = bpy.data.objects.new(name, lamp)
    bpy.context.collection.objects.link(obj)
    obj.location = target + Vector(offset)
    look(obj, target)


def review(cfg, hero):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    role, rig, eye, zoom, forward = ROLES[hero]
    patch = BASE / ("work" if cfg.draft else "out") / role
    suit = BASE.parent / "Arsenal" / "out" / role
    source = BASE.parent / "Actors" / "Decoded" / rig / ("martim.glb" if rig == "martim" else "model.glb")
    if cfg.pose:
        stage = BASE / "work" / ("draft_pose" if cfg.draft else "pose")
        info = json.loads((stage / (hero + ".json")).read_text())
        load(stage / (hero + ".glb"))
    elif not cfg.alone:
        source_objs = load(source)
        if not cfg.before:
            hide = json.loads((patch / "face.json").read_text())["hide"]
            if cfg.wardrobe:
                hide += json.loads((suit / "grips.json").read_text()).get("hide", [])
                trim_outfit(suit, source_objs)
                if (suit / "dress.glb").exists():
                    load(suit / "dress.glb")
            for o in source_objs:
                if o.type == "MESH" and o.name in hide:
                    o.hide_render = True
                    o.hide_set(True)
    if not cfg.before and not cfg.pose:
        objs = load(patch / "face.glb")
        assert any(o.type == "MESH" and o.name.endswith(("_Skin", "_Cornea")) for o in objs)
        assert any(o.type == "ARMATURE" and len(o.data.bones) >= 65 for o in objs)
    for o in bpy.data.objects:
        if o.type == "MESH" and ((cfg.dry and o.name.endswith("Cornea")) or (cfg.bare and o.name in {
                "Groom", "Silver", "Headcloth", "Hair", "Madder", "Detail"})):
            o.hide_render = True
        if cfg.shaved and hero != "yusuf" and o.type == "MESH":
            hidden = {"Hair", "Strands", "Undercoat", "Hoop"}
            if hero == "irene":
                hidden.update({"Gold", "Silk", "Amethyst"})
            if o.name.removeprefix(hero.title() + "_") in hidden:
                o.hide_render = True
    scene = bpy.context.scene
    if cfg.final:
        scene.render.engine = "CYCLES"
        scene.cycles.device = "CPU"
        scene.cycles.samples = cfg.samples
        scene.cycles.max_bounces = 3
        scene.cycles.transparent_max_bounces = 18
        scene.cycles.use_denoising = True
    elif cfg.clay:
        scene.render.engine = "BLENDER_WORKBENCH"
    else:
        scene.render.engine = "BLENDER_EEVEE" if bpy.app.version >= (5, 0, 0) else "BLENDER_EEVEE_NEXT"
        if hasattr(scene, "eevee") and hasattr(scene.eevee, "taa_render_samples"):
            scene.eevee.taa_render_samples = cfg.samples
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = scene.render.resolution_y = cfg.size
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.use_persistent_data = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = -.76
    scene.world = bpy.data.worlds.new("Neutral")
    scene.world.color = (.215, .219, .226)
    target = Vector((0, -forward + cfg.depth, eye - .019 - cfg.lower))
    if cfg.pose:
        x, y, z = info["head"]
        target = Vector((x, -z + cfg.depth, y - cfg.lower))
    cam = bpy.data.cameras.new("Camera")
    cam.type = "ORTHO"
    cam.ortho_scale = cfg.extent or zoom
    camera = bpy.data.objects.new("Camera", cam)
    bpy.context.collection.objects.link(camera)
    scene.camera = camera
    spot("Key", target, (-.46, -.66, .55), (1, .888, .78), 24, .63)
    spot("Fill", target, (.54, -.71, .08), (.84, .92, 1), 11, .58)
    spot("Rim", target, (.09, .54, .36), (1, .83, .62), 22, .5)
    if cfg.clay:
        clay = bpy.data.materials.new("Clay")
        clay.diffuse_color = (.45, .435, .425, 1)
        scene.view_layers[0].material_override = clay
    tests = BASE / "checks" / cfg.label
    tests.mkdir(exist_ok=True, parents=True)
    for angle in cfg.angles:
        yaw = math.radians(angle)
        camera.location = target + Vector((-math.sin(yaw), -math.cos(yaw), 0))
        look(camera, target)
        scene.render.filepath = str(tests / f"{hero}_{angle}.png")
        bpy.ops.render.render(write_still=True)
        print("PORTRAIT_OK", scene.render.filepath, len(bpy.data.meshes), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("characters", nargs="+", choices=list(ROLES))
    parser.add_argument("--before", action="store_true", help="Render the source mesh without overlays")
    parser.add_argument("--alone", action="store_true", help="Load just the replacement surfaces")
    parser.add_argument("--draft", action="store_true", help="Use the unpublished working model")
    parser.add_argument("--pose", action="store_true", help="Inspect the combat poses from pose_study.py")
    parser.add_argument("--final", action="store_true", help="Final CPU Cycles lighting check")
    parser.add_argument("--bare", action="store_true", help="Hide the old hair so the previous fit is visible")
    parser.add_argument("--shaved", action="store_true", help="Show the Shaved barber preset on new fighters")
    parser.add_argument("--dry", action="store_true", help="Hide clear cornea for iris checks")
    parser.add_argument("--wardrobe", action="store_true", help="Check the model against the new outfit")
    parser.add_argument("--lower", type=float, default=0., help="Aim lower, in metres")
    parser.add_argument("--depth", type=float, default=0., help="Aim toward the back, in metres")
    parser.add_argument("--clay", action="store_true")
    parser.add_argument("--samples", type=int, default=5)
    parser.add_argument("--size", type=int, default=576)
    parser.add_argument("--label", default="current")
    parser.add_argument("--angles", nargs="+", type=int, default=[0, 45, -90])
    parser.add_argument("--extent", type=float)
    cfg = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    if not 32 <= cfg.size <= 1024:
        parser.error("Use a render size from 32 to 1024")
    if Path(cfg.label).name != cfg.label or cfg.label in ("", ".", ".."):
        parser.error("Choose one subfolder name for --label")
    if cfg.shaved and (cfg.before or cfg.pose):
        parser.error("--shaved is for replacement heads in the rest pose")
    for name in cfg.characters:
        review(cfg, name)
