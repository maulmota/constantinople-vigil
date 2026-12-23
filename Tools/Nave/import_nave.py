"""UE 5.9 Python commandlet. Import source textures, probes and editable material graphs.

Only /Game/Nave is written. Shader source is embedded in the materials at editor
time, so the packaged game has no dependency on the tools or original workspace.
"""
import hashlib
import os
from pathlib import Path

import unreal as u


def make_nave():
    project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
    tools = project / 'Tools' / 'Nave'
    original = project.parent / 'Threejs'
    assets = u.get_editor_subsystem(u.EditorAssetSubsystem)
    edit = u.MaterialEditingLibrary
    factory = u.AssetToolsHelpers.get_asset_tools()
    target = '/Game/Nave'
    tex = target + '/Textures'
    force = os.environ.get('VIGIL_NAVE_FORCE') == '1'
    source_tag = 'VigilNaveSource'
    source_files = {name: original / 'source' / 'nave' / (name+'.png')
                    for name in ('quarry', 'grain', 'glass', 'scroll', 'peacocks')}
    probes = {name: original / 'public' / 'textures' / 'lighting' / (name+'.hdr')
              for name in ('gilded', 'drowned', 'burning')}
    shader_names = ('Masonry', 'Paving', 'Atmosphere', 'AtmospherePosition')
    shader_code = {key: (tools / (key+'.ush')).read_text(encoding='utf8') for key in shader_names}
    layers = {}

    def props(obj, **values):
        for key, value in values.items():
            obj.set_editor_property(key, value)
        return obj

    def lookup(path):
        return assets.load_asset(path) if assets.does_asset_exist(path) else None

    def stamp(obj, digest):
        assets.set_metadata_tag(obj, source_tag, digest)
        if not assets.save_loaded_asset(obj, False):
            raise RuntimeError('Cannot save ' + str(obj))

    def matches(obj, digest):
        return obj and not force and assets.get_metadata_tag(obj, source_tag) == digest

    def texture(name, file, cube):
        path = tex + '/' + name
        obj = lookup(path)
        cls = u.TextureCube if cube else u.Texture2D
        digest = hashlib.sha256(b'NVTexture02' + file.read_bytes()).hexdigest()
        if isinstance(obj, cls) and matches(obj, digest):
            return obj
        job = props(u.AssetImportTask(), filename=str(file), automated=True, save=False,
                    destination_path=tex, replace_existing=True, replace_existing_settings=True)
        if cube:
            # The source is an equirectangular RGBE panorama (unattended longlat import).
            props(job, factory=u.TextureFactory())
        factory.import_asset_tasks([job])
        found = list(job.get_objects())
        if not found or not isinstance(found[0], cls):
            raise RuntimeError(f'Expected {cls} from {file}, got {found}')
        obj = found[0]
        if cube:
            props(obj, srgb=False, max_texture_size=512, never_stream=True)
        else:
            # Packed data measurements. UE must not run an sRGB transfer on them.
            props(obj, compression_settings=u.TextureCompressionSettings.TC_MASKS,
                  srgb=False, never_stream=True, address_x=u.TextureAddress.TA_WRAP,
                  address_y=u.TextureAddress.TA_WRAP)
        stamp(obj, digest)
        return obj

    for name, file in source_files.items():
        layers[name] = texture(name, file, False)
    for name, file in probes.items():
        texture(name, file, True)

    def graph(label):
        name = 'M_' + label
        path = target + '/' + name
        mat = lookup(path)
        atmospheric = label == 'Atmosphere'
        masonry = label == 'Masonry'
        code = shader_code[label]
        signature = (tools / 'import_nave.py').read_bytes() + code.encode()
        if atmospheric:
            signature += shader_code['AtmospherePosition'].encode()
        digest = hashlib.sha256(signature).hexdigest()
        if isinstance(mat, u.Material) and matches(mat, digest):
            return
        if mat:
            if not isinstance(mat, u.Material):
                raise TypeError('Unrelated asset at ' + path)
            edit.delete_all_material_expressions(mat)
        else:
            mat = factory.create_asset(name, target, u.Material, u.MaterialFactoryNew())
        if not mat:
            raise RuntimeError('Cannot create ' + path)
        props(mat, two_sided=masonry or atmospheric)
        if atmospheric:
            props(mat, blend_mode=u.BlendMode.BLEND_ADDITIVE, shading_model=u.MaterialShadingModel.MSM_UNLIT)
        left_y = -1260

        def expr(cls, x=-1040, y=None, **values):
            nonlocal left_y
            if y is None:
                y = left_y
                left_y += 210
            obj = edit.create_material_expression(mat, getattr(u, 'MaterialExpression'+cls), x, y)
            if not obj:
                raise RuntimeError('Expression unavailable ' + cls)
            return props(obj, **values)

        def scalar(title, default=0.):
            return expr('ScalarParameter', parameter_name=title, default_value=float(default))

        def sampler(texture_name):
            return expr('TextureObject', texture=layers[texture_name],
                        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)

        def plug(node, pin, key):
            if not edit.connect_material_property(node, pin, getattr(u.MaterialProperty, 'MP_'+key)):
                raise RuntimeError(f'{path} could not connect {pin} to {key}')

        def custom(title, body, feeds, outputs=(), y=0):
            def size(n):
                return getattr(u.CustomMaterialOutputType, 'CMOT_FLOAT'+str(n))
            node = expr('Custom', x=-470, y=y, description=title, output_type=size(3), code=body)
            for pin, src in feeds.items():
                if edit.add_custom_input(node, pin) < 0 or not edit.connect_material_expressions(src, '', node, pin):
                    raise RuntimeError(f'{path} could not connect {pin}')
            for pin, count in outputs:
                if edit.add_custom_output(node, pin, size(count)) < 0:
                    raise RuntimeError(f'{path} could not add {pin}')
            return node

        common = dict(NvWorld=expr('WorldPosition'), NvTime=expr('Time'),
                      NvDawn=scalar('DawnSeconds', -1), NvSunSlope=scalar('DawnSlope', .1945),
                      NvMoon=scalar('Moon'), NvFire=scalar('Fire'), NvLevel=scalar('WaterLevel'),
                      NvSnuff=scalar('SnuffLamps'))
        if masonry or atmospheric:
            common.update(NvNight=scalar('NightGlass'), NvUv=expr('TextureCoordinate'),
                          NvPair=expr('TextureCoordinate', coordinate_index=1))
        if atmospheric:
            common.update(NvKind=expr('TextureCoordinate', coordinate_index=2),
                          NvCamera=expr('CameraPositionWS'))
            offset = custom('Wind, tide and clerestory shafts', shader_code['AtmospherePosition'], common, y=520)
            plug(offset, '', 'WORLD_POSITION_OFFSET')
            common['NvQuarry'] = sampler('quarry')
            common['NvLampMask'] = scalar('LampMask', 4095)
            common['NvMotes'] = scalar('MoteIntensity', 1)
            common['NvStudy'] = scalar('FaceStudy')
            light = custom('Dust, votive lights and ember rain', code, common, y=-390)
            plug(light, '', 'EMISSIVE_COLOR')
            plug(expr('Constant', x=-470, y=330, r=1.), '', 'OPACITY')
        else:
            common.update(NvEye=expr('CameraVectorWS'), NvQuarry=sampler('quarry'), NvGrain=sampler('grain'))
            if masonry:
                common.update(NvGlass=sampler('glass'), NvScroll=sampler('scroll'), NvPeacocks=sampler('peacocks'),
                              NvColour=expr('VertexColor'), NvLampMask=scalar('LampMask', 4095),
                              NvStudy=scalar('FaceStudy'))
            else:
                common['NvHotLine'] = scalar('HotLine', -1000)
                common['NvReveal'] = scalar('Reveal')
                common['NvWakes'] = scalar('Wakes')
                common['NvLampMask'] = scalar('LampMask',4095)
                common['NvFlow'] = expr('TextureObjectParameter', parameter_name='WaterResponse',
                                        texture=layers['quarry'], sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
            channels = [('NvLight', 3, 'EMISSIVE_COLOR'), ('NvRoughness', 1, 'ROUGHNESS'),
                        ('NvMetal', 1, 'METALLIC'), ('NvSlope', 3, 'NORMAL'),
                        ('NvAO', 1, 'AMBIENT_OCCLUSION'), ('NvSpec', 1, 'SPECULAR')]
            layer = custom('Mosaics and revetment' if masonry else 'Stone, tide and four rivers',
                           code, common, [(pin, n) for pin, n, _ in channels], y=-260)
            plug(layer, 'return', 'BASE_COLOR')
            for pin, _, key in channels:
                plug(layer, pin, key)
        errors = edit.recompile_material(mat)
        if errors:
            raise RuntimeError(path+' failed material compilation\n'+'\n'.join(map(str, errors)))
        stamp(mat, digest)
        u.log('VIGIL_NAVE_GRAPH ' + path + ' ' + digest[:16])

    for label in ('Masonry', 'Paving', 'Atmosphere'):
        graph(label)
    u.log('VIGIL_NAVE_IMPORTED 5 linear texture maps, 3 HDR cubemaps, 3 material graphs')


make_nave()
