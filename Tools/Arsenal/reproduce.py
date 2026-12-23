"""Rebuild the seven base kits privately and compare with their published GLBs.

Run as a standalone script. Redirect rigio's output directories before loading
the generators. No game assets, published files, or existing proofs are changed.
For the mattock, crossbow and codex, see Armaments/README.md and run
armswork.py, motion_alt.py and verify_alt.py in that subdirectory.
"""
import tempfile
from pathlib import Path
import rigio

def run():
    published=rigio.OUT
    work=rigio.HERE/'work'
    work.mkdir(exist_ok=True)
    if work.resolve().parent!=rigio.HERE:
        raise RuntimeError('Unexpected scratch directory')
    with tempfile.TemporaryDirectory(prefix='armory_',dir=work) as temporary:
        folder=Path(temporary).resolve()
        if folder.parent!=work.resolve():
            raise RuntimeError('Unexpected temporary path')
        rigio.OUT=folder/'out'
        rigio.QA=folder/'checks'
        import weapons, dress, gear, motion, verify
        for generator in (weapons, dress, gear, motion):
            for kind in (dress.PATTERNS if generator is dress else rigio.SOURCES):
                generator.make(kind)
        # The tailored quiver, neckline and apron retain the complete grip
        # manifest. Run after the equipment generator has filled each slot.
        import fitting
        for kind in fitting.MATERIAL:fitting.rebuild(kind)
        verify.main()
        def files(folder):
            return {f.relative_to(folder) for hero in rigio.SOURCES for f in (folder/hero).glob('*')
                    if f.is_file() and f.suffix in ('.json','.mjs','.glb')}
        rebuilt=files(rigio.OUT)
        expected=files(published)
        changed=[]
        for name in sorted(rebuilt & expected):
            a=rigio.OUT/name
            b=published/name
            if a.suffix=='.json':
                same=rigio.read(a)==rigio.read(b)
            else:
                same=rigio.digest(a)==rigio.digest(b)
            if not same:changed.append(name.as_posix())
        if changed or rebuilt!=expected:
            raise RuntimeError(f'Rebuild differs. Changed {changed}, missing {expected-rebuilt}, extra {rebuilt-expected}')
        print('Reproduced',len(rebuilt),'base armory inputs from scratch')
        print('For alternate weapon kits, follow Armaments/README.md.')

if __name__=='__main__':run()
