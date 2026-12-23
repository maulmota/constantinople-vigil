"""Regenerate the seven animation and geometry files in an isolated scratch path."""
import contextlib,io
import spear as sp

def main():
    sp.sys.addaudithook(sp.private_io)
    sp.tempfile.tempdir=str(sp.ROOT)
    final=sp.TARGET
    expected=sp.read(sp.QA/'verified.json')['files'] if (sp.QA/'verified.json').is_file() else {}
    with sp.tempfile.TemporaryDirectory(prefix='spear-check-',dir=sp.ROOT) as tmp:
        root=sp.Path(tmp).resolve()
        assert root.parent==sp.ROOT and root.name.startswith('spear-check-')
        try:
            sp.TARGET=root/'martim'
            with contextlib.redirect_stdout(io.StringIO()):
                sp.publish()
            generated=sorted(p.name for p in sp.TARGET.iterdir())
            assert generated==['arm_1.glb','arm_2.glb','arm_3.glb','grips.json','moves.glb','moves.json','spear.glb']
            for name in generated:
                sha=sp.digest(sp.TARGET/name)
                assert sha==sp.digest(final/name),name
                if expected:assert sha==expected[name],name
            icon=final/'icon.png'
            if expected:assert sp.digest(icon)==expected[icon.name]
            print('Verified',len(generated),'files byte for byte with an isolated rebuild.')
        finally:sp.TARGET=final

if __name__=='__main__':main()
