"""Audit the actual exported Sounder against the generated material and pose records."""
from __future__ import annotations
import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import sys

import numpy as np
from PIL import Image
from paths import HERE,PROJECT,REVIEW,asset
sys.path.insert(0,str(PROJECT/'Tools/Portraits'))
from portrait_gltf import Model


def read(p):
    return json.loads(p.read_text(encoding='utf8'))


def digest(p):
    return sha256(p.read_bytes()).hexdigest()


def measured(model):
    """Mesh order and primitive grouping may change while the head stays identical."""
    i=model.joints.index('head')
    metrics={}
    for mesh in model.g['meshes']:
        for part in mesh['primitives']:
            a={key:model.read(k) for key,k in part['attributes'].items()}
            joint=np.sum((a['JOINTS_0']==i)*a['WEIGHTS_0'],axis=1)>.999
            faces=model.read(part['indices']).reshape(-1,3)
            active=joint[faces]
            assert np.array_equal(active.any(1),active.all(1))
            head=faces[active.all(1)]
            if not len(head):
                continue
            key=model.g['materials'][part['material']]['name']
            assert key not in metrics
            view=np.hstack([a[k] for k in ('POSITION','NORMAL','TEXCOORD_0','COLOR_0')])
            data=np.ascontiguousarray(view[head].astype('<f4'))
            assert np.isfinite(data).all()
            assert np.allclose(np.linalg.norm(data[:,:,3:6],axis=2),1.,atol=.00011)
            metrics[key]={'triangles':len(head),'sha256':sha256(data.tobytes()).hexdigest()}
    return metrics


def image_hashes(model):
    maps={}
    for entry in model.g['images']:
        raw=model.view(entry['bufferView'])
        key=entry['name']
        with Image.open(BytesIO(raw)) as im:
            size={'carving':768,'glasswork':192}.get(key.split('_')[0],512)
            assert im.mode=='RGB' and im.width==im.height==size
            if key.endswith('_normal'):
                q=np.asarray(im,dtype=float)/127.5-1.
                assert np.max(np.abs(np.linalg.norm(q,axis=2)-1.))<.008
                assert q[:,:,2].min()>.05
        maps[key]={'bytes':len(raw),'sha256':sha256(raw).hexdigest()}
    return maps


def prove_export(source,receipt,check):
    head=read(REVIEW/'headcheck.json')
    assert head['source_sha256']==digest(HERE/'look.py')
    model=Model(source)
    metrics=measured(model)
    maps=image_hashes(model)
    assert len(maps)==head['texture_count']==21
    assert sum(j['bytes'] for j in maps.values())==head['texture_bytes']<12000000
    assert sum(j['triangles'] for j in metrics.values())==head['head_triangles']<=18000
    if not check:
        trial=REVIEW/'Scratch/pilot/model.glb'
        assert trial.is_file(), 'Run trial.py before generating a new receipt'
        assert head['trial_sha256']==digest(trial)
        reference=Model(trial)
        assert image_hashes(reference)==maps
        assert measured(reference)==metrics
        expected={m['name']:m for m in reference.g['materials']}
        got={m['name']:m for m in model.g['materials']}
        for name in metrics:
            assert got[name]==expected[name],f'Head material changed for {name}'
    else:
        saved=read(receipt)
        assert maps==saved['maps'] and metrics==saved['geometry']
    return {'head':head,'maps':maps,'geometry':metrics}


def signals(digest_):
    data=read(REVIEW/'signals.json')
    assert data['model_sha256']==digest_
    cfg=read(asset().with_suffix('.json'))['clips']
    assert len(data['clips'])==4
    count=0
    worst={}
    for key,group in data['clips'].items():
        assert len(group)==9
        count+=(round(60*cfg[key]['contact'])-data['first_tick']+1)*len(group)
        for camera,rows in group.items():
            assert len(rows)==5
            for quantity,report in rows.items():
                assert not report['reversed'] and report['low']>0.
                if quantity not in worst or worst[quantity]['value_px']>report['low']:
                    worst[quantity]=dict(value_px=report['low'],clip=key,camera=camera,tick=report['low_tick'])
    return {'cases':count,'minimum':worst}


def apertures(digest_):
    out={}
    for distance in (4,8,12):
        data=read(REVIEW/f'eyes-{distance}m.json')
        assert data['model_sha256']==digest_ and data['dense']
        assert data['range_m']==distance
        summary=data['summary']
        minimum=min(e['minimum_eye_area'][0] for e in summary.values())
        assert minimum>0. and not any(e['both_ports_hidden'] for e in summary.values())
        out[str(distance)]=dict(samples=data['cameras'],poses=data['poses'],
            minimum_eye_area_px2=minimum,
            gate_front_px2=summary['0']['minimum_gate_eye_area'][0],
            gate_all_px2=min(e['minimum_gate_eye_area'][0] for e in summary.values()))
    return out


def plates(digest_):
    directory=REVIEW/'Checks/Lights'
    all_images={}
    for p in sorted(directory.glob('*.json')):
        capture=read(p)
        assert capture['model']==digest_,p
        for key in ('gilded','drowned','burning'):
            assert key in capture['states']
            path=directory/("{clip}-{tick}-{focus}-".format(**capture)+key+'-'+str(capture['angle'])+'.png')
            with Image.open(path) as im:
                assert im.width==capture['width']
                im.verify()
            all_images[path.name]=digest(path)
    assert len(all_images)>=18
    return all_images


def heads():
    views={}
    for shot in read(REVIEW/'Reference/shots.json'):
        record=read(REVIEW/'Reference/records'/(shot['id']+'.json'))
        path=REVIEW/'Reference'/record['file']
        assert digest(path)==record['sha256']
        angle=shot['target']['azimuth_deg']
        plate=REVIEW/f'Checks/Head/gilded-{angle}.png'
        with Image.open(plate) as im:
            im.verify()
        views[str(angle)]=dict(reference=record['file'],art=record['sha256'],render=digest(plate))
    assert set(views)=={'0','45','90','-45','-90'}
    return views


def main(check=False):
    receipt=REVIEW/'casting.json'
    src=asset()
    digest_=digest(src)
    result=prove_export(src,receipt,check)
    result.update(model_sha256=digest_,metadata_sha256=digest(src.with_suffix('.json')),
                  signals=signals(digest_),eyes=apertures(digest_),
                  lights=plates(digest_),angles=heads())
    assert digest(src)==digest_
    if check:
        assert result==read(receipt), 'A captured asset or record changed since the last full audit'
    else:
        receipt.write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
    print('Verified',digest_[:12],'with',len(result['maps']),'maps and',result['head']['head_triangles'],'head triangles')
    print(len(result['lights']),'lit views,',len(result['angles']),'matched head angles')
    print(result['signals']['cases'],'gate views,',sum(m['samples'] for m in result['eyes'].values()),'aperture views')
    return result


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--check',action='store_true',help='Use saved trial digests after cleanup')
    main(ap.parse_args().check)
