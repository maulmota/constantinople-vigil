"""Run in the Vigil Unreal editor commandlet after atlas.py.

UV0 addresses an inset tile. UV1.x is local emissive intensity, UV1.y is
coverage (or metalness in the opaque stream). This keeps full HDR range
without per-object instances. All data live in the cooked materials.
"""
from pathlib import Path
import unreal as ue

ROOT = "/Game/Effects"
SOURCE = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Tools" / "Effects"
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary


def require(value, why):
    if not value:
        raise RuntimeError("Vigil effects: " + why)
    return value


def save(asset):
    name = asset.get_path_name()
    require(name.startswith(ROOT + "/"), name)
    require(assets.save_loaded_asset(asset, False), "could not save " + name)
    return asset


def atlas():
    path = SOURCE / "T_VigilMatter.png"
    require(path.exists(), "missing " + str(path))
    task = ue.AssetImportTask()
    task.set_editor_properties(dict(automated=True, save=False, replace_existing=True,
                                    filename=str(path), destination_path=ROOT))
    tools.import_asset_tasks([task])
    texture = require(assets.load_asset(ROOT + "/" + path.stem), "texture import")
    require(isinstance(texture, ue.Texture2D), "expected Texture2D")
    texture.set_editor_properties(dict(never_stream=True, srgb=True,
                                       compression_settings=ue.TextureCompressionSettings.TC_DEFAULT))
    return save(texture)


def build(name, texture, blend):
    path = ROOT + "/" + name
    if assets.does_asset_exist(path):
        material = assets.load_asset(path)
        require(isinstance(material, ue.Material), "unexpected asset " + path)
        edit.delete_all_material_expressions(material)
    else:
        material = require(tools.create_asset(name, ROOT, ue.Material, ue.MaterialFactoryNew()), path)
    lit = blend == ue.BlendMode.BLEND_OPAQUE
    model = ue.MaterialShadingModel.MSM_DEFAULT_LIT if lit else ue.MaterialShadingModel.MSM_UNLIT
    material.set_editor_properties(dict(two_sided=True, blend_mode=blend, shading_model=model))
    if blend == ue.BlendMode.BLEND_ADDITIVE:
        material.set_editor_property("enable_responsive_aa", True)

    def expr(kind, x, y, **settings):
        node = require(edit.create_material_expression(material, getattr(ue, "MaterialExpression" + kind), x, y), kind)
        if settings:
            node.set_editor_properties(settings)
        return node

    def connect(lhs, rhs, pin="", output=""):
        require(edit.connect_material_expressions(lhs, output, rhs, pin), f"{name} {output} -> {pin}")

    def plug(node, prop):
        require(edit.connect_material_property(node, "", getattr(ue.MaterialProperty, "MP_" + prop)), name + " " + prop)

    source = expr("TextureSample", -980, -230, texture=texture, sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
    tint = expr("VertexColor", -980, 70)
    params = expr("TextureCoordinate", -980, 350, coordinate_index=1)
    power = expr("ComponentMask", -685, 235, r=True, g=False, b=False, a=False)
    factor = expr("ComponentMask", -685, 404, r=False, g=True, b=False, a=False)
    connect(params, power)
    connect(params, factor)
    colour = expr("Multiply", -602, -153)
    connect(source, colour, "A")
    connect(tint, colour, "B")
    glow = expr("Multiply", -336, 125)
    connect(colour, glow, "A")
    connect(power, glow, "B")
    plug(glow, "EMISSIVE_COLOR")
    if lit:
        plug(colour, "BASE_COLOR")
        plug(factor, "METALLIC")
        finish = expr("LinearInterpolate", -350, -356, const_a=.51, const_b=.185)
        connect(factor, finish, "Alpha")
        plug(finish, "ROUGHNESS")
    else:
        alpha = expr("Multiply", -335, 366)
        connect(source, alpha, "A", "A")
        connect(factor, alpha, "B")
        plug(alpha, "OPACITY")
    edit.recompile_material(material)
    return save(material)


def run():
    if not assets.does_directory_exist(ROOT):
        require(assets.make_directory(ROOT), "create directory")
    texture = atlas()
    for name, mode in (("M_VigilChip", ue.BlendMode.BLEND_OPAQUE),
                       ("M_VigilVeil", ue.BlendMode.BLEND_TRANSLUCENT),
                       ("M_VigilGlow", ue.BlendMode.BLEND_ADDITIVE)):
        mat = build(name, texture, mode)
        ue.log("VIGIL_FX_SAVED " + mat.get_path_name())
    ue.log("VIGIL_FX_IMPORT_OK 1 atlas, 3 materials")


run()
