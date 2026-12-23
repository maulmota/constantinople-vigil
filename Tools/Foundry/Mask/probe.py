"""Render a one-metre test casting or the exported boss with Vigil's HDR probes.

Use Threejs/tools/blender.mjs. No external files are read except Vigil's own
lighting and optional local model. All images go to Saved/Next/Foundry/Mask.
"""
import argparse
from math import cos, pi, radians, sin, tau
from pathlib import Path
import sys

import bpy
import numpy as np
from mathutils import Vector


HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[2]
PLATES = PROJECT / "Saved/Next/Foundry/Mask"
HDR = PROJECT.parent / "Threejs/public/textures/lighting"
CAST = HERE.parent / "Models/bellfounder/model.glb"
STUDY = PLATES.parent / "Study/bellfounder/model.glb"

# Direct colours, powers, and camera offsets from FVigilNave::Light and
# FVigilNave::Update. Cycles and Unreal tone mapping and BRDFs are distinct.
LIGHTS = {
    "gilded": (1.36, ((1., .769, .54), 8.95), ((1., .815, .652), 1.34),
               ((.85, .9, 1.), .965), ((.51, .681, 1.), 1.59)),
    "drowned": (1.57, ((.24, .489, .93), 3.4), ((.28, .546, 1.), .77),
                ((.78, .874, 1.), 4.85), ((.343, .783, 1.), 8.4)),
    "burning": (1.21, ((.86, .389, .17), 2.36), ((1., .452, .184), 1.05),
                ((.85, .66, .52), .965), ((1., .604, .27), 1.59)),
}


def game_camera(yaw, distance=4.):
    """Settled 56° vertical lock-on in FVigilCamera::Update.

    A melee fighter is distance metres from the boss on level open ground.
    The camera has settled to its 5.2-metre boom, with no collision, shake,
    mirrors or shooter aim. Coordinates are Blender world axes.
    """
    def position(right, behind, height):
        return Vector((right*cos(yaw) - behind*sin(yaw),
                       -right*sin(yaw) - behind*cos(yaw), height))

    eye = position(.5, distance + 5.2*cos(.06), 1.64 + 5.2*sin(.06))
    aim = position(.45, distance - 6.*cos(.06), 2.12 - 6.*sin(.06))
    return eye, aim


def metal(style, tint, metallic=.83, roughness=.60):
    """Mirror glTF PBR factors, including the normal scale used by Casting."""
    mat = bpy.data.materials.new(style + tint)
    if mat.node_tree is None:
        mat.use_nodes = True
    graph = mat.node_tree
    node = graph.nodes.new
    link = graph.links.new
    pbr = graph.nodes.get("Principled BSDF")

    def sample(key):
        source = node("ShaderNodeTexImage")
        image = bpy.data.images.load(str(PLATES / f"{style}-{key}.png"), check_existing=True)
        image.colorspace_settings.name = "sRGB" if key == "base" else "Non-Color"
        source.image = image
        return source.outputs[0]

    def linear(byte):
        x = byte / 255.
        return x / 12.92 if x < .04045 else ((x + .055)/1.055)**2.4

    pigment = node("ShaderNodeMixRGB")
    pigment.blend_type = "MULTIPLY"
    pigment.inputs[0].default_value = 1.
    pigment.inputs[2].default_value = (*map(linear, bytes.fromhex(tint)), 1.)
    link(sample("base"), pigment.inputs[1])
    link(pigment.outputs[0], pbr.inputs["Base Color"])
    read = node("ShaderNodeSeparateColor")
    link(sample("orm"), read.inputs[0])
    for k, scale, socket in ((1, roughness, "Roughness"), (2, metallic, "Metallic")):
        mult = node("ShaderNodeMath")
        mult.operation = "MULTIPLY"
        link(read.outputs[k], mult.inputs[0])
        mult.inputs[1].default_value = scale
        link(mult.outputs[0], pbr.inputs[socket])
    normal = node("ShaderNodeNormalMap")
    normal.inputs["Strength"].default_value = .46
    link(sample("normal"), normal.inputs["Color"])
    link(normal.outputs[0], pbr.inputs["Normal"])
    return mat


def casting():
    """Small turned bronze trial with rolled gilded beads and fluted shoulders."""
    bronze = metal("patinated", "B48655")
    gilt = metal("chased", "FED077")
    dark = metal("patinated", "514D4D", .65, .66)
    broad = metal("chased", "DF9950", .75, .57)
    profile = [
        (.055,.424,dark),(.037,.435,gilt),(.029,.453,gilt),(.031,.459,gilt),
        (.046,.465,gilt),(.068,.462,bronze),(.078,.445,dark),(.083,.435,gilt),
        (.096,.436,gilt),(.105,.432,bronze),(.14,.406,bronze),(.18,.387,bronze),
        (.215,.374,bronze),(.25,.365,bronze),(.30,.356,bronze),(.35,.350,bronze),
        (.395,.345,bronze),(.425,.342,gilt),(.43,.345,gilt),(.442,.344,dark),
        (.448,.334,bronze),(.47,.334,gilt),(.474,.339,gilt),(.485,.338,dark),
        (.495,.332,broad),(.507,.328,broad),(.524,.322,broad),(.55,.310,broad),
        (.585,.285,broad),(.606,.26,broad),(.618,.235,dark),(.620,.207,gilt),
        (.635,.203,gilt),(.644,.196,dark),(.645,.177,bronze),(.665,.167,bronze),
        (.704,.162,bronze),(.717,.164,gilt),(.733,.171,gilt),(.755,.171,gilt),
        (.773,.16,bronze),(.786,.136,bronze),(.788,.082,dark),(.771,.075,dark),
        (.63,.085,dark),(.607,.149,dark),(.57,.208,dark),(.55,.247,dark),
        (.45,.292,dark),(.25,.314,dark),(.1,.38,dark),(.055,.424,dark),
    ]
    rings = 288
    pos, uv, polys, faces = [], [], [], []
    for j, (height, radius, material) in enumerate(profile):
        for i in range(rings):
            a = tau*i/rings
            stripe = sin(pi * min(1., max(0., (height - .48)/.14))) if j < 32 else 0.
            r = radius - stripe * .012 * sin(12.*a)**4
            pos.append((sin(a)*r, -cos(a)*r, height))
            if j == len(profile) - 1:
                continue
            k = j*rings + i
            m = j*rings + (i+1) % rings
            polys.append((k, m, m+rings, k+rings))
            faces.append(material)
            # Blender flips V from glTF so height directly is correct here.
            uv.extend([(2.*i/rings, height), (2.*(i+1)/rings, height),
                       (2.*(i+1)/rings, profile[j+1][0]), (2.*i/rings, profile[j+1][0])])
    mesh = bpy.data.meshes.new("Material trial")
    mesh.from_pydata(pos, [], polys)
    obj = bpy.data.objects.new("Sample casting", mesh)
    bpy.context.collection.objects.link(obj)
    for mat in (bronze, gilt, dark, broad):
        mesh.materials.append(mat)
    for poly, material in zip(mesh.polygons, faces):
        poly.material_index = mesh.materials.find(material.name)
        poly.use_smooth = True
    coords = mesh.uv_layers.new()
    for corner, point in zip(coords.data, uv):
        corner.uv = point
    mesh.update()


def lamp(scene, name):
    light = bpy.data.lights.new(name, type="SUN")
    obj = bpy.data.objects.new(name, light)
    scene.collection.objects.link(obj)
    return obj


def orient(light, ray, settings, size):
    light.rotation_euler = Vector(ray).to_track_quat("-Z", "Y").to_euler()
    light.data.color, light.data.energy = settings
    light.data.angle = radians(size)


def world(scene, show_room):
    scene.world = bpy.data.worlds.new("Nave")
    if scene.world.node_tree is None:
        scene.world.use_nodes = True
    graph = scene.world.node_tree
    node, link = graph.nodes.new, graph.links.new
    env = node("ShaderNodeTexEnvironment")
    background = graph.nodes.get("Background")
    link(env.outputs[0], background.inputs["Color"])
    if show_room:
        # The loaded Radiance panorama also supplies the visible background.
        # A shadow catcher receives the real posed mesh's contact shadows.
        bpy.ops.mesh.primitive_plane_add(size=72., location=(0., 0., -.006))
        floor = bpy.context.object
        floor.name = "Review floor"
        floor.is_shadow_catcher = True
        return env, background
    camera = node("ShaderNodeLightPath")
    neutral = node("ShaderNodeBackground")
    neutral.inputs["Color"].default_value = (.026, .027, .030, 1.)
    mix = node("ShaderNodeMixShader")
    link(camera.outputs["Is Camera Ray"], mix.inputs[0])
    link(background.outputs[0], mix.inputs[1])
    link(neutral.outputs[0], mix.inputs[2])
    link(mix.outputs[0], graph.nodes.get("World Output").inputs["Surface"])
    return env, background


def actor_points(scene):
    """Fit the real posed extent, including the farthest clapper or tine."""
    graph = bpy.context.evaluated_depsgraph_get()
    points = []
    for mesh in scene.objects:
        if mesh.type != "MESH" or mesh.hide_render or not mesh.vertex_groups:
            continue
        state = mesh.evaluated_get(graph)
        coords = np.empty(3*len(state.data.vertices), dtype=np.float32)
        state.data.vertices.foreach_get("co", coords)
        matrix = np.asarray(state.matrix_world)
        points.append(coords.reshape((-1, 3)) @ matrix[:3, :3].T + matrix[:3, 3])
    return np.concatenate(points)


def render(config):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = 60
    prefix = ""
    arm = None
    if config.focus in ("sample", "detail"):
        casting()
    else:
        model = STUDY if config.study else CAST
        prefix = "study-" if config.study else ""
        result = bpy.ops.import_scene.gltf(filepath=str(model), merge_vertices=False, import_pack_images=True)
        assert result == {"FINISHED"}
        arm = next(o for o in scene.objects if o.type == "ARMATURE")
        if arm.animation_data:
            arm.animation_data.action = None
            arm.animation_data.use_nla = False
        for bone in arm.pose.bones:
            bone.matrix_basis.identity()
        if config.clip:
            label = config.clip
            action = next(a for a in bpy.data.actions if a.name == label or a.name.startswith(label + "_"))
            arm.animation_data_create()
            arm.animation_data.action = action
            if action.slots:
                arm.animation_data.action_slot = action.slots[0]
            scene.frame_set(config.tick)
            prefix += f"{label}-{config.tick}-"
        else:
            arm.data.pose_position = "REST"
    target, extent, pitch = {
        "sample": ((0, 0, .40), 1.12, 9),
        "detail": ((0, -.315, .46), .55, 5),
        "face": ((0, -.219, 3.355), 1.80, 5),
        "actor": ((0, 0, 2.12), 5.35, 4),
        "lip": ((0, 0, 1.82), 2.90, 2),
        "combat": ((0, 0, 0), 1., 0.),
        "nave": ((0, 0, 0), 1., 0.),
    }[config.focus]
    if config.extent:
        extent = config.extent
    target = Vector(target)
    points = actor_points(scene) if config.focus == "actor" else None
    if arm is not None and config.focus == "face" and config.clip:
        target = arm.matrix_world @ arm.pose.bones["mask"].head
    camera = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    scene.collection.objects.link(camera)
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = extent
    scene.camera = camera
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.max_bounces = 3
    scene.cycles.samples = config.samples
    scene.cycles.use_denoising = True
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = scene.render.resolution_y = config.size
    if config.focus in ("combat", "nave"):
        camera.data.type = "PERSP"
        camera.data.sensor_fit = "VERTICAL"
        camera.data.angle_y = radians(56.)
        scene.render.resolution_y = round(config.size*9/16)
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.render.use_persistent_data = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = config.exposure
    source, sky = world(scene, config.focus == "nave")
    sun, bounce, fill, rim = [lamp(scene, name) for name in ("Window", "Bounce", "Fill", "Rim")]
    PLATES.mkdir(parents=True, exist_ok=True)
    for state in config.states:
        blue = state == "drowned"
        probe, s, b, f, r = LIGHTS[state]
        source.image = bpy.data.images.load(str(HDR / (state + ".hdr")))
        sky.inputs["Strength"].default_value = probe
        orient(sun, (-40, -17, -30), s, 4.)
        orient(bounce, (-.46, -.19, -1), b, 50.)
        for angle in config.angles:
            yaw = radians(angle)
            if config.focus == "detail":
                target = Vector((-.315*sin(yaw), -.315*cos(yaw), .46))
            camera.location = target + 8.*Vector((-sin(yaw), -cos(yaw), sin(radians(pitch))))
            if config.focus in ("combat", "nave"):
                camera.location, target = game_camera(yaw)
            camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
            if points is not None:
                axes = np.array(camera.rotation_euler.to_matrix())[:, :2]
                projected = (points - np.array(target)) @ axes
                low, high = projected.min(axis=0), projected.max(axis=0)
                camera.location += Vector(axes @ ((low + high)*.5))
                camera.data.ortho_scale = config.extent or float((high - low).max()*1.15)

            def ray(elevation, azimuth):
                az = yaw + radians(azimuth)
                el = radians(elevation)
                return sin(az)*cos(el), cos(az)*cos(el), sin(el)

            orient(fill, ray(-23, 19) if blue else ray(-31, 24), f, 24.)
            orient(rim, ray(-15, 140) if blue else ray(-22, 151), r, 15.)
            destination = PLATES / f"{prefix}{config.focus}-{state}-{angle}.png"
            scene.render.filepath = str(destination)
            bpy.ops.render.render(write_still=True)
            print("MASK_OK", destination, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--focus", choices=("sample", "detail", "face", "actor", "lip", "combat", "nave"), default="sample")
    parser.add_argument("--states", nargs="+", choices=tuple(LIGHTS), default=list(LIGHTS))
    parser.add_argument("--angles", nargs="+", type=int, default=[0])
    parser.add_argument("--size", type=int, default=780)
    parser.add_argument("--samples", type=int, default=10)
    parser.add_argument("--exposure", type=float, default=-.6)
    parser.add_argument("--extent", type=float)
    parser.add_argument("--study", action="store_true", help="Use Foundry's offline study")
    parser.add_argument("--clip", help="Check one animation in 60 Hz ticks")
    parser.add_argument("--tick", type=int, default=0)
    options = parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    if not 32 <= options.size <= 1024:
        parser.error("Use 32 to 1024 pixels")
    if options.clip and (not options.clip.replace("_", "").isalnum() or options.focus in ("sample", "detail")):
        parser.error("Use an animation name for the boss, outside the isolated trial casting")
    render(options)
