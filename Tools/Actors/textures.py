"""Decode embedded glTF texture bytes once for USkeletalMesh asset creation."""
import os
import struct
from pathlib import Path

from PIL import Image


def write_bgra(destination, image):
    with destination.with_suffix('.bgra.tmp').open('wb') as out:
        out.write(struct.pack('<ii', *image.size))
        out.write(image.tobytes('raw', 'BGRA'))
    os.replace(destination.with_suffix('.bgra.tmp'), destination.with_suffix('.bgra'))


def main():
    stage = Path(__file__).resolve().parent / 'Import'
    stage.mkdir(exist_ok=True)
    for suffix, rgba in [('C', (255, 255, 255, 255)), ('M', (255, 255, 255, 255)), ('N', (128, 128, 255, 255))]:
        write_bgra(stage / ('T_' + suffix + '_Neutral'), Image.new('RGBA', (4, 4), rgba))
    files = list(stage.glob('T_*.image'))
    decoded_size = 0
    for path in files:
        with Image.open(path) as src:
            image = src.convert('RGBA')
        if path.name.startswith('T_N_'):
            # glTF tangent normals use +Y; UE uses the DirectX tangent convention.
            r, g, b, a = image.split()
            image = Image.merge('RGBA', (r, g.point(lambda x: 255-x), b, a))
        write_bgra(path, image)
        decoded_size += image.width * image.height * 4
        path.unlink()
    print(f'Decoded {len(files)} embedded PBR maps ({decoded_size / 2**20:.1f} MiB temporary)')


if __name__ == '__main__':
    main()
