"""Estimate visible area of the two molten eye ports at combat distance.

Run only through the shared Blender queue. The rig and triangle visibility
come from the exported file. No work is written to the live game.
"""
import argparse
from hashlib import sha256
import json
from math import radians, tan
from pathlib import Path
import sys

import bpy
from mathutils import Vector
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from probe import CAST, PLATES, STUDY, game_camera


def eye_triangles(body):
    """Use the cast eye surface and its skinning, independent of mesh order."""
    eye = set()
    for index, material in enumerate(body.data.materials):
        if material.name.split(".")[0] == "live coals":
            eye.add(index)
    assert eye
    mask = body.vertex_groups["mask"].index
    by_side = {"right": [], "left": []}
    for polygon in body.data.polygons:
        if polygon.material_index not in eye:
            continue
        face = tuple(polygon.vertices)
        vertex = body.data.vertices[face[0]]
        if any(g.group == mask and g.weight > .99 for g in vertex.groups):
            assert len(face) == 3
            side = "right" if (body.matrix_world @ vertex.co).x < 0 else "left"
            by_side[side].append(face)
    assert all(by_side.values()), by_side.keys()
    return by_side


def project(points, eye, aim):
    # Perspective projection at 1920 x 1080. The 56° angle is vertical.
    forward = (aim - eye).normalized()
    right = forward.cross(Vector((0., 0., 1.))).normalized()
    up = right.cross(forward)
    basis = np.array([right, up, forward], dtype=float)
    relative = points - np.array(eye, dtype=float)
    q = relative @ basis.T
    assert q[..., 2].min() > 0.
    return q[..., :2] / q[..., 2:] * (540. / tan(radians(28.)))


def inspect(body, eyes, bearings):
    graph = bpy.context.evaluated_depsgraph_get()
    state = body.evaluated_get(graph)
    matrix = state.matrix_world
    vertices = state.data.vertices
    readings = {}
    for angle in bearings:
        camera, aim = game_camera(radians(angle))
        readings[angle] = {}
        for side, faces in eyes.items():
            triangles = []
            visible = []
            for a, b, c in faces:
                x, y, z = vertices[a].co, vertices[b].co, vertices[c].co
                triangles.append((matrix @ x, matrix @ y, matrix @ z))
                center = matrix @ ((x + y + z) / 3.)
                hit, point, *_ = bpy.context.scene.ray_cast(graph, camera, (center - camera).normalized())
                # A ray may land a few hundredths of a millimetre from the
                # triangle due to floating point precision at long range.
                visible.append(hit and (center - point).length < .0005)
            p = project(np.array(triangles, dtype=float), camera, aim)
            a, b = p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]
            area = abs(a[:, 0]*b[:, 1] - a[:, 1]*b[:, 0]) * .5
            seen = area[visible].sum()
            readings[angle][side] = {
                "visible_px2": round(float(seen), 2),
                "exposed_fraction": round(float(seen / max(1.e-8, area.sum())), 3),
            }
    return readings


def samples(clips, dense):
    for name, clip in clips.items():
        if name in ("death", "executed"):
            continue
        end = round(clip["duration"] * 60)
        ticks = set(round(end * i / 4) for i in range(5))
        if "contact" in clip:
            hit = round(clip["contact"] * 60)
            last = round(clip["activeEnd"] * 60)
            ticks.update((max(0, hit - 6), hit, (hit + last)//2, last))
            if dense:
                ticks.update(range(max(0, hit - 24), min(end, hit + 6) + 1))
        yield name, sorted(ticks)


def run(opts):
    model = STUDY if opts.study else CAST
    info = json.loads(model.with_suffix(".json").read_text(encoding="utf8"))
    digest = sha256(model.read_bytes()).hexdigest()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = 60
    bpy.ops.import_scene.gltf(filepath=str(model), merge_vertices=False, import_pack_images=True)
    rig = next(obj for obj in scene.objects if obj.type == "ARMATURE")
    meshes = [obj for obj in scene.objects if obj.type == "MESH" and
              obj.vertex_groups.get("mask") and any(m.name.split(".")[0] == "live coals" for m in obj.data.materials)]
    assert len(meshes) == 1, [(o.name, o.type) for o in scene.objects]
    body = meshes[0]
    eyes = eye_triangles(body)
    assert digest == sha256(model.read_bytes()).hexdigest()
    report = {"glb_sha256": digest, "distance_m": 4, "resolution": [1920, 1080],
              "triangles_per_eye": {key: len(group) for key, group in eyes.items()}, "poses": {}}
    poses = report["poses"]
    rig.data.pose_position = "REST"
    bpy.context.view_layer.update()
    poses["rest"] = inspect(body, eyes, opts.angles)
    assert all(eye["visible_px2"] > 12. for eye in poses["rest"][0].values()), poses["rest"][0]
    rig.data.pose_position = "POSE"
    rig.animation_data_create()
    rig.animation_data.use_nla = False
    for name, times in samples(info["clips"], opts.dense):
        rig.animation_data.action = None
        for bone in rig.pose.bones:
            bone.matrix_basis.identity()
        action = next(a for a in bpy.data.actions if a.name == name or a.name.startswith(name + "_"))
        rig.animation_data.action = action
        if action.slots:
            rig.animation_data.action_slot = action.slots[0]
        for tick in times:
            scene.frame_set(tick)
            poses[f"{name}-{tick}"] = inspect(body, eyes, opts.angles)
        print("PORTS_OK", name, len(times), flush=True)
    report["camera_positions"] = len(poses)*len(opts.angles)
    report["both_ports_hidden"] = {yaw: [label for label, views in poses.items()
                                             if all(q["visible_px2"] < 1. for q in views[yaw].values())]
                                     for yaw in opts.angles}
    report["contact_frames"] = {
        name: round(info["clips"][name]["contact"]*60)
        for name in info["clips"] if "contact" in info["clips"][name]
    }
    PLATES.mkdir(exist_ok=True, parents=True)
    path = PLATES / ("study-apertures.json" if opts.study else "actor-apertures.json")
    path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")
    print("PORTS_OK", path, len(poses), report["camera_positions"], flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--study", action="store_true")
    parser.add_argument("--dense", action="store_true", help="Check each tick from 400 ms before contact to 100 ms after")
    parser.add_argument("--angles", nargs="+", type=int, default=[-25, 0, 25])
    args = parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    if 0 not in args.angles:
        parser.error("Include the frontal view at 0 degrees")
    run(args)
