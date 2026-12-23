"""Offline checks for the native geometry and material code. No Unreal process needed."""
from collections import Counter
from math import atan2, cos, isfinite, radians, sin, tan
from pathlib import Path
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent


def fighter_framing(wicks):
    # The paired stands frame the preview. Their centres need to stay in
    # the opening between the class list and the fighter's equipment panel.
    pitch = atan2(-23,354)
    scale = 540 / tan(radians(19))
    centres = []
    lamps = []
    # The portrait range isolates just the two seven-light stands. No
    # architectural sconces share their strip of the hall.
    assert len(wicks) > 2*7*11*7
    assert sum(2490 < x < 2700 for x,y,z in wicks) == 2*7*11*7
    for side, expected in ((1,575),(-1,1140)):
        lamp = [(x,y,z) for x,y,z in wicks if 2490 < x < 2700 and y*side>0]
        assert len(lamp)==7*11*7
        x,y,z = (sum(axis)/len(lamp) for axis in zip(*lamp))
        depth = (3404-x)*cos(pitch)+(z-122)*sin(pitch)
        px = 960 + scale * (-26-y) / depth
        py = 540 - scale * ((z-122)*cos(pitch)-(3404-x)*sin(pitch)) / depth
        assert 508 < px < 1190 and abs(px-expected)<35 and 190 < py < 290
        centres.append((round(px),round(py)))
        lamps.append((x,y,z))
    print('1920x1080 fighter preview, lamp centres:', *centres)
    # In the mirror close-up the tallest and shortest fighters have different
    # eye heights. Keep both light sources clear of the visible head.
    pitch = atan2(-6,164)
    scale = 540 / tan(radians(13))
    offset = .33 * 164 * tan(radians(13)) * 16 / 9
    for eye in (154,162,174):
        def project(x,y,z):
            dz = z-eye-3
            depth = (3214-x)*cos(pitch)+dz*sin(pitch)
            return (960 + scale * (offset-y)/depth,
                    540 - scale * (dz*cos(pitch)-(3214-x)*sin(pitch))/depth)
        hx,hy = project(3050,0,eye)
        assert 1274 < hx < 1280 and 493 < hy < 501
        for light in lamps:
            lx,ly = project(*light)
            assert abs(lx-hx)>185 and 180 < ly < 330
    print('1920x1080 mirror close-up, head centre:', (round(hx),round(hy)))


def choice_framing(vertices):
    # Both extrema of the spectator slide. Test the final packed meshes
    # against the space the 1920x1080 choice screen leaves for the ritual.
    pitch = radians(-13.29)
    scale = 540 / tan(radians(48.98 / 2))
    boxes = []
    for side, target in ((-1, .18), (1, .63)):
        left, top, right, bottom = 1920, 1080, 0, 0
        for x, y, z in vertices:
            if y * side <= 0:
                continue
            depth = (x - 296)*cos(pitch) + (z - 170)*sin(pitch)
            assert depth > 0
            screen_y = 540 - scale * ((z - 170)*cos(pitch) - (x - 296)*sin(pitch)) / depth
            top, bottom = min(top, screen_y), max(bottom, screen_y)
            left = min(left, 960 + scale * (y - 226) / depth)
            right = max(right, 960 + scale * (y - 196) / depth)
        assert 0 < left < right < 1920 and 108 < top < bottom < 428
        assert abs((left + right) / 3840 - target) < .018
        assert abs((top + bottom) / 2160 - .26) < .01
        boxes.append(tuple(round(v) for v in (left, top, right, bottom)))
    print('1920x1080 choice bounds, full motion:', *boxes)


def geometry():
    blob = (HERE.parents[1] / 'Content' / 'Nave' / 'Data' / 'Nave.vng').read_bytes()
    magic, sections = struct.unpack_from('<4sI', blob)
    assert (magic, sections) == (b'NVG2', 5)
    entry = struct.Struct('<3f3bB3bB2f4B')
    assert entry.size == 32
    flags, count, triangles, high, cursor = Counter(), 0, 0, 0, 8
    lamp_centres = [[0., 0., 0.] for _ in range(12)]
    choice_vertices, hall_wicks, terminals = [], [], set()
    for section in range(sections):
        key, nv, ni = struct.unpack_from('<3I', blob, cursor)
        assert section == key and 0 < nv < 500000 and 0 < ni < 2000000 and not ni % 3
        cursor += 12
        for _ in range(nv):
            x, y, z, nx, ny, nz, flip, tx, ty, tz, finish, u, v, *_ = entry.unpack_from(blob, cursor)
            cursor += entry.size
            assert all(map(isfinite, (x,y,z,u,v)))
            assert abs(nx**2+ny**2+nz**2-127**2) < 265
            assert abs(tx**2+ty**2+tz**2-127**2) < 265
            assert abs(nx*tx+ny*ty+nz*tz) < 250
            assert flip in (0,1) and 0 <= finish <= 28
            if section == 3 and finish == 22:
                hall_wicks.append((x,y,z))
            if section == 4:
                assert 1570 < x < 1830 and 315 < abs(y) < 680 and 0 <= z < 310
                assert (finish not in (25,27) or y < 0) and (finish not in (26,28) or y > 0)
                choice_vertices.append((x, y, z))
            if 7 <= finish <= 18:
                for i, value in enumerate((x, y, z)):
                    lamp_centres[finish - 7][i] += value
            flags[finish] += 1
            if section == 2:
                high = max(high, z)
                radius2 = x*x+y*y
                if finish == 0 and radius2 > 405**2:
                    assert 408**2 < radius2 < 575**2 and 5370 < z < 5440
                    terminals.add(int((atan2(-y,x)/radians(360) % 1)*40))
        assert max(struct.unpack_from(f'<{ni}I', blob, cursor)) < nv
        cursor += ni * 4
        count += nv
        triangles += ni // 3
    assert cursor == len(blob)
    assert abs(high - 5500) < .001
    assert terminals == set(range(40)), 'Missing dome rib terminal'
    assert all(flags[k] > 100 for k in (25,26,27,28))
    expected = [(1500,750),(1500,-750),(500,1050),(900,0),(500,-1050),
                (0,500),(0,-500),(-500,1050),(-900,0),(-500,-1050),(-1500,750),(-1500,-750)]
    for index, xy in enumerate(expected):
        assert flags[7+index] == 640
        for axis in (0, 1):
            assert abs(lamp_centres[index][axis]/640 - xy[axis]) < .01
        height = 900 if index in (3,8) else 800 if index in (5,6) else 700
        assert abs(lamp_centres[index][2]/640 - height - 23.125)<.02
    print(f'NVG2 OK: {count:,} vertices, {triangles:,} triangles, 12 rings, {high/100:g} m crown')
    print('sha256',hashlib.sha256(blob).hexdigest())
    fighter_framing(hall_wicks)
    choice_framing(choice_vertices)


def shaders():
    # This checks HLSL syntax and types independently. The UE shader compiler
    # remains authoritative for permutation coverage and material graph wiring.
    dxc = shutil.which('dxc')
    if not dxc:
        base = Path(os.environ.get('ProgramFiles(x86)', 'C:/Program Files (x86)')) / 'Windows Kits/10/bin'
        dxc = next(iter(sorted(base.glob('10.*/x64/dxc.exe'), reverse=True)), None)
    if not dxc:
        raise RuntimeError('Install a Windows SDK with dxc.exe to test HLSL')
    compile((HERE/'import_nave.py').read_text(encoding='utf8'), 'import_nave.py', 'exec')
    scalar = ['NvMoon', 'NvFire', 'NvLampMask', 'NvLevel', 'NvHotLine', 'NvTime', 'NvReveal', 'NvWakes',
              'NvDawn', 'NvSunSlope', 'NvMotes', 'NvStudy', 'NvSnuff', 'NvNight', 'NvLiving']
    pair = ['NvPair','NvKind','NvUv']
    vector = ['NvEye','NvWorld','NvColour','NvCamera']
    maps = ['NvQuarry','NvGrain','NvGlass','NvScroll','NvPeacocks','NvFlow','NvWriting','NvGlassView']
    declaration = '#define Texture2DSample(tex,sampler,uv) tex.Sample(sampler,uv)\n'
    declaration += '#define Texture2DSampleLevel(tex,sampler,uv,mip) tex.SampleLevel(sampler,uv,mip)\n'
    declaration += '#define Texture2DSampleGrad(tex,sampler,uv,x,y) tex.SampleGrad(sampler,uv,x,y)\n'
    declaration += 'struct FView { float4 GlobalClippingPlane; }; FView ResolvedView;\n'
    declaration += ''.join(f'Texture2D {name}; SamplerState {name}Sampler;\n' for name in maps)
    declaration += f'float {",".join(scalar)}; float2 {",".join(pair)}; float3 {",".join(vector)};\n'
    outputs = 'out float3 NvLight,out float NvRoughness,out float NvMetal,out float3 NvSlope,out float NvAO,out float NvSpec'
    with tempfile.TemporaryDirectory(dir=HERE) as scratch:
        for file in sorted(HERE.glob('*.ush')):
            vertex = file.stem == 'AtmospherePosition'
            fitting = file.stem in ('BurnishedBronze','FirstVictors')
            shaded = fitting or file.stem in ('Masonry', 'Paving')
            args = outputs.replace('out float NvAO,','') if fitting else outputs
            hlsl = declaration + 'float3 layer('+(args if shaded else '')+') {\n'
            hlsl += file.read_text(encoding='utf8') + '\n}\n'
            hlsl += 'float4 main() : ' + ('SV_Position' if vertex else 'SV_Target') + '{\n'
            if shaded:
                pins = 'light,a,b,n,d' if fitting else 'light,a,b,n,c,d'
                hlsl += 'float3 light,n; float a,b,c=0,d; float3 albedo=layer('+pins+'); return float4(albedo+n+light,a+b+c+d); }'
            else:
                hlsl += 'return float4(layer(),1); }'
            source = Path(scratch)/'check.hlsl'
            source.write_text(hlsl, encoding='utf8')
            argv = [str(dxc), '-WX', '-T', 'vs_6_0' if vertex else 'ps_6_0', '-E', 'main',
                    '-Fo', str(Path(scratch)/'check.dxil'), str(source)]
            result = subprocess.run(argv, capture_output=True, text=True)
            if result.returncode:
                raise RuntimeError(file.name+'\n'+result.stdout+result.stderr)
            print('DXC OK:', file.name)


def assets(surfaces=False):
    # The import stamps its SHA-256 signature in the editor package metadata.
    # Check the exact source version of each saved asset before starting a cook.
    folder = HERE.parents[1] / 'Content' / 'Nave'
    original = HERE.parents[2] / 'Threejs'

    def verify(name, signature, required, tag=b'VigilNaveSource'):
        file = folder / (name+'.uasset')
        data = file.read_bytes()
        digest = hashlib.sha256(signature).hexdigest().encode()
        assert tag in data and digest in data, f'Stale editor import: {file}'
        for field in required:
            assert field in data, f'Missing {field!r} in {file}'

    for name in ('quarry','grain','glass','scroll','peacocks'):
        source = original / 'source' / 'nave' / (name+'.png')
        verify('Textures/'+name, b'NVTexture02'+source.read_bytes(), (b'Texture2D',b'TC_Masks'))
    for name in ('gilded','drowned','burning'):
        source = original / 'public' / 'textures' / 'lighting' / (name+'.hdr')
        verify('Textures/'+name, b'NVTexture02'+source.read_bytes(), (b'TextureCube',))
    for label, pins in [('Masonry',(b'NvLampMask',b'VertexColor',b'NvStudy',b'FaceStudy')),
                        ('Paving',(b'NvSlope',b'WaterResponse',b'NvReveal',b'NvLampMask')),
                        ('Atmosphere',(b'NvKind',b'NvCamera',b'Wind, tide',b'NvMotes',b'NvStudy',b'FaceStudy'))]:
        code = (HERE/'import_nave.py').read_bytes() + (HERE/(label+'.ush')).read_text(encoding='utf8').encode()
        if label=='Atmosphere':
            code += (HERE/'AtmospherePosition.ush').read_text(encoding='utf8').encode()
        if label!='Paving':
            pins += (b'NvNight',b'NightGlass')
        verify('M_'+label, code, pins + (b'WorldPosition',b'NvMoon',b'NvTime',b'NvDawn',b'NvSunSlope',
                                        b'NvSnuff',b'SnuffLamps'))
    print('UE editor assets OK: 5 masks, 3 cubemaps, 3 matching material graphs')
    if surfaces:
        importer = HERE/'import_narthex_surfaces.py'
        compile(importer.read_text(encoding='utf8'), importer.name, 'exec')
        for label, pins in [('BurnishedBronze',(b'GlassView', b'Living')), ('FirstVictors',(b'Inscription',))]:
            code = importer.read_bytes() + (HERE/(label+'.ush')).read_text(encoding='utf8').encode()
            verify('M_'+label, code, pins, b'VigilNarthexSurface')
        print('UE editor assets OK: bronze and victors match the two fitted surfaces')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assets', action='store_true', help='Also verify the imported editor packages')
    parser.add_argument('--surfaces', action='store_true', help='Verify all assets including the two Narthex fittings')
    options = parser.parse_args()
    geometry()
    shaders()
    if options.assets or options.surfaces:
        assets(options.surfaces)
