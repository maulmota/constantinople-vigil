"""Independent geometry, movement, action and reproducibility checks for the Bellfounder."""
import argparse
import hashlib
import io
import json
import re
import tempfile
from PIL import Image
from inspection import Skin, Motion, norm, dot, surface_error, digest
from casting import *

def value(x,digits=4):
    return round(float(x),digits)

def measure_geometry(s):
    assert s.tris<=110000
    assert len(s.glb.joints)<=60 and 7<=len(s.glb.doc['materials'])<=12
    assert len(s.glb.doc['images'])==6
    maps={}
    for item in s.glb.doc['images']:
        info=s.glb.doc['bufferViews'][item['bufferView']]
        offset=info.get('byteOffset',0)
        data=s.glb.bin[offset:offset+info['byteLength']]
        with Image.open(io.BytesIO(data)) as im:
            assert im.mode=='RGB' and im.size==(1024,1024)
            im.verify()
        maps[item['name']]=hashlib.sha256(data).hexdigest()
    assert set(s.meta['sockets'])==set(('head','chest','rim','rimRight','rimFront','crack',
              'clapper','furnace','weaponBase','weaponTip','mallet_head','strike','handR','handL','footR','footL'))
    assert s.meta['height']==HEIGHT
    ymax=max(v[:,1].max()+s.glb.bind[b][1] for b,v in s.vertices.items())
    ymin=min(v[:,1].min()+s.glb.bind[b][1] for b,v in s.vertices.items())
    assert abs(ymin)<1e-5 and abs(ymax-HEIGHT)<1e-5
    # The four curled phalanges have a copper grip 57 mm in radius. Skin on
    # each finger has to reach the wrap. A small overlap seats each pad.
    uid=s.glb.joints.index('handR')
    attrs=next(a for name,a,f,m in s.glb.meshes() if name=='bell metal')
    points=attrs['POSITION'][attrs['JOINTS_0'][:,0]==uid]-s.glb.bind['handR']
    hand=[]
    for y in (-.12,-.04,.04,.12):
        pad=points[(np.abs(points[:,1]-y)<.039)&(points[:,2]>0.)]
        gap=norm(pad[:,[0,2]])-.057
        assert len(pad)>24 and gap.min()>-.006 and min(abs(gap))<.001
        hand.append(dict(pad_height_mm=value(y*1000.),nearest_mm=value(min(abs(gap))*1000.),
                         deepest_seat_mm=value(-gap.min()*1000.)))
    return dict(triangles=s.tris,joints=len(s.glb.joints),materials=len(s.glb.doc['materials']),
                height_m=HEIGHT,maps=maps,fist=hand)

def landing(c):
    """Foot pivots relative to intended motion, with and without contact cancellation."""
    measures=[]
    for side,_ in SIDES:
        p=c.p['foot'+side]
        if c.label=='walk':
            phase=(c.t/WALK_TIME+(.5 if side=='L' else 0.))%1.
            displacement=vec(0.,0.,(.275-phase)*SPEED*WALK_TIME)
            active=phase<=.55+1e-6
            gap=norm(p-SUPPORT[side]-displacement)
        else:
            active=np.ones(len(c.t),bool)
            gap=norm(p-SUPPORT[side])
        at_keys=active.copy()
        at_keys[1::2]=False
        measures.append([gap[at_keys].max(),gap[active].max()])
    return np.max(measures,axis=0)

def seam(a,b):
    pos=max(norm(a.p[k][-1]-b.p[k][0]) for k in a.p)
    rot=max(abs(a.m[k][-1]-b.m[k][0]).max() for k in a.p)
    assert pos<.000005 and rot<.000005,(a.label,b.label,pos,rot)
    return dict(translation_mm=value(pos*1000.,6),matrix_delta=value(rot,8))

def validate_moves(s):
    """If simulation source is present, check its move rows against the clip data."""
    text_path=HERE.parents[1]/'Source'/'Vigil'/'VigilMonsters.cpp'
    if not text_path.exists():return 'not in this checkout'
    source=text_path.read_text('utf-8-sig')
    pattern=r'[{]\s*TEXT\("(foundry_\w+)"\),\s*(\d+),\s*(\d+),\s*(\d+),'
    rows={k:(int(a),int(b),int(c)) for k,a,b,c in re.findall(pattern,source)}
    if not rows:return 'no Bellfounder move table yet'
    assert rows==ACTIONS,(rows,ACTIONS)
    return 'matched four C++ move rows'

def contacts(s,c):
    name=c.label
    expected=np.cumsum(ACTIONS[name])/1000.
    mark=c.mark
    np.testing.assert_allclose([mark['contact'],mark['activeEnd'],mark['duration']],expected)
    t=np.argmin(abs(c.t-mark['contact']))
    assert abs(c.t[t]-mark['contact'])<1.e-6
    hit=c.socket('strike')
    p=hit[t]
    results=dict(at_ms=int(round(c.t[t]*1000)),xyz_mm=np.round(p*1000,3).tolist())
    keys=['mallet_head']
    if name in ('foundry_toll','foundry_echo'):
        keys+=['bell']
        local=c.in_bell(hit)[t]
        np.testing.assert_allclose(local,polar(radians(STRIKE_YAW))*LIP_RADIUS+Y*LIP_Y,atol=.00001)
        results.update(lip_yaw_deg=value(degrees(np.arctan2(local[0],local[2]))),
                       lip_radius_mm=value(norm(local[[0,2]])*1000.))
    elif name=='foundry_sweep':
        active=(c.t>=mark['contact']-1e-8)&(c.t<=mark['activeEnd']+1e-8)
        x,y,z=hit[active].T
        assert len(x)==43
        yaw=np.degrees(np.arctan2(x,z))
        aerr=abs(yaw-np.linspace(-105,15,len(x)))
        rerr=abs(np.hypot(x,z)-4.4)
        assert rerr.max()<.0005 and aerr.max()<.003
        assert y.min()>.90 and y.max()<.99
        results.update(arc_deg=np.round(yaw[[0,-1]],5).tolist(),
                      height_mm=np.round(y[[0,len(x)//2,-1]]*1000,3).tolist(),
                      radius_error_mm=value(rerr.max()*1000.),angle_error_deg=value(aerr.max(),5))
    else:
        assert name=='foundry_crush'
        np.testing.assert_allclose(p,[0.,0.,3.35],atol=.00001)
        ground=c.floor(s)['mallet_head']
        assert abs(ground[t])<.001
        peak=hit[t:t+19,1].max()
        assert .039<peak<.049
        results.update(hoist_m=value(c.socket('mallet_head')[:,1].max()+BULB),
                       rebound_mm=value(peak*1000.),floor_gap_mm=value(ground[t]*1000.))
    for key in keys:
        local=(p-c.p[key][t])@c.m[key][t]
        distance=surface_error(local,s.triangles[key])
        assert distance<.008,(name,key,distance)
        results[key+'_surface_mm']=value(distance*1000.)
    return results

def check(folder=OUTPUT):
    skin=Skin(folder)
    observations=measure_geometry(skin)
    motions={k:Motion(skin,k) for k in skin.glb.anims}
    assert set(motions)==set(ACTIONS)|{'walk','idle','staggered','death','executed','spawn','hit_light','hit_heavy'}
    assert motions['walk'].mark['travel']==[0,SPEED*WALK_TIME]
    assert set(ACTIONS)=={k for k,c in motions.items() if 'contact' in c.mark}
    loops=[k for k,c in motions.items() if c.mark['loop']]
    assert set(loops)=={'idle','walk','staggered'}
    seams={k:seam(motions[k],motions[k]) for k in loops}
    seams['toll_to_echo']=seam(motions['foundry_toll'],motions['foundry_echo'])
    details={}
    for k,c in motions.items():
        floor=min(min(y) for y in c.floor(skin).values())
        key,whole=landing(c)
        assert key<.00001 and whole<.00125,(k,key,whole)
        assert floor>-.0005,(k,floor)
        clearance=c.clearances()['hammer_shell'].min()
        assert clearance>-.0005,(k,clearance)
        bracer=c.bracer(skin).min()
        assert np.isfinite(bracer) and bracer>.012,(k,bracer)
        # The hammer's center is fixed to the hand. The striking normal
        # rotates on the sphere. Neither contact may slip in interpolation.
        hand,head,tip,hit=[c.socket(n) for n in ('handR','mallet_head','weaponTip','strike')]
        a=c.socket('rimRight')-c.socket('rim')
        b=c.socket('rimFront')-c.socket('rim')
        assert np.max(abs(dot(a,b)))<.000001
        error=max(np.max(abs(norm(x)-target)) for x,target in [
            (head-hand,MALLET_LENGTH),(tip-head,BULB),(hit-head,BULB),(a,LIP_RADIUS),(b,LIP_RADIUS)])
        assert error<.000001,(k,error)
        fastest=max(np.max(v) for keyname,v in c.velocity.items() if keyname!='hammer_contact')
        assert fastest<25.,(k,fastest)
        data=dict(samples=c.n,foot_key_mm=value(1000.*key,6),foot_including_midpoints_mm=value(1000.*whole),
                  lowest_vertex_mm=value(floor*1000.),mechanism_error_mm=value(error*1000.,6),
                  bracer_min_mm=value(1000.*bracer),shell_min_mm=value(1000.*clearance),
                  peak_joint_degrees_per_key=value(fastest))
        if k in ACTIONS:data['contact']=contacts(skin,c)
        details[k]=data
    report=dict(name='bellfounder',model_sha256=skin.sha,manifest_sha256=digest(folder/'bellfounder'/'model.json'),
                geometry=observations,gameplay=validate_moves(skin),clips=details,seams=seams,
                total_samples=sum(c.n for c in motions.values()),hz=120)
    return report

def reproduce():
    from foundry import build
    PROOF.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='verification-',dir=PROOF) as q:
        trial=Path(q).resolve()
        if trial.parent!=PROOF.resolve():raise RuntimeError('Unexpected temporary directory')
        build(trial)
        for file in ('model.glb','model.json'):
            if digest(OUTPUT/'bellfounder'/file)!=digest(trial/'bellfounder'/file):
                raise RuntimeError('Rebuild differs from published '+file)
    print('Both published files are reproducible.')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--rebuild',action='store_true')
    parser.add_argument('--report',action='store_true')
    args=parser.parse_args()
    record=check()
    print(record['model_sha256'],record['total_samples'],'poses',record['gameplay'])
    for label in ACTIONS:print(label,record['clips'][label]['contact'])
    if args.report:
        (HERE/'measurements.json').write_text(json.dumps(record,indent=2)+'\n',encoding='utf-8')
    if args.rebuild:reproduce()
