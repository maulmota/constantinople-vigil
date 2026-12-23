"""Compare a clean scratch rebuild to the issued pair without replacing either file."""
import platform
import scipy
import PIL
import tempfile
import horologist
from measure import BANK, HERE, REVIEW, OUT, save_json, digest, np

def main():
    REVIEW.mkdir(parents=True,exist_ok=True)
    root=REVIEW.resolve()
    temp=type(root)(tempfile.mkdtemp(prefix='rebuild-',dir=root)).resolve()
    if temp.parent!=root or not temp.name.startswith('rebuild-'):raise ValueError(temp)
    target=temp/'horologist'
    logs={}
    try:
        horologist.save(horologist.model(),temp)
        for f in ('model.json','model.glb'):
            ref=BANK/'horologist'/f
            test=target/f
            expected=digest(ref)
            actual=digest(test)
            assert actual==expected,(f,actual,expected)
            logs[f]=dict(bytes=ref.stat().st_size,sha256=actual,rebuild_equal=True)
            print(f,actual)
        source=['casting.py','gnomon.py','hands.py','horologist.py','inlay.py','motion.py',
                'orrery.py','procession.py','score.py','workshop.py']
        inputs={f'Model/{name}':digest(HERE/name) for name in source}
        inputs.update({f'Mask/{name}':digest(HERE.parent/'Mask'/name) for name in ('face.py','finish.py')})
        inputs['Tools/Monsters/studio.py']=digest(horologist.PROJECT/'Tools/Monsters/studio.py')
        save_json(OUT/'rebuild.json',dict(versions=dict(python=platform.python_version(),numpy=np.__version__,
             scipy=scipy.__version__,pillow=PIL.__version__),inputs=inputs,outputs=logs))
    finally:
        # Only this fresh directory and its two known products may be removed.
        if target.is_dir() and target.resolve()==temp/'horologist':
            for name in ('model.json','model.glb'):
                file=target/name
                if file.is_file() and file.resolve()==target/name:file.unlink()
            target.rmdir()
        temp.rmdir()

if __name__=='__main__':main()
