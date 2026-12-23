"""Audit the actual actor packet at 60 Hz and each interpolated half-key."""
from inspection import *
from audit import clearances
from galley import CUT,deck_drop
from PIL import Image
import io, hashlib, json, argparse, tempfile

def peak(v,mult=1.,precision=6):
    return round(float(np.max(v)*mult),precision)

def seam(c,d):
    gap=max(norm(c.p[key][-1]-d.p[key][0]) for key in c.p)
    rotation=max(abs(c.m[key][-1]-d.m[key][0]).max() for key in c.m)
    assert gap<.000001 and rotation<.000001,(c.label,d.label,gap,rotation)
    return dict(translation_mm=peak(gap,1000),matrix_delta=peak(rotation,1.,8))

def geometry(s):
    assert 85000<=s.tris<110000
    assert len(s.glb.joints)<=60
    assert 7<=len(s.glb.doc['materials'])<=12
    assert s.meta['height']==HEIGHT
    images={}
    for item in s.glb.doc['images']:
        info=s.glb.doc['bufferViews'][item['bufferView']]
        offset=info.get('byteOffset',0)
        data=s.glb.bin[offset:offset+info['byteLength']]
        with Image.open(io.BytesIO(data)) as im:
            assert im.mode=='RGB' and im.size[0]==im.size[1]
            im.verify()
        images[item['name']]=hashlib.sha256(data).hexdigest()
    assert len(images)==21
    assert set(s.meta['sockets'])==({'head','chest','keel','bow'}|{
        tag+k for k,sign in SIDES for tag in ('hand','grip','lock','vane',*BLADE.keys())})
    outline,grips={},{}
    for k,sign in SIDES:
        points=s.vertices['oar'+k]
        for name in BLADE:
            q=s.meta['sockets'][name+k]['offset']
            dist=min(norm(points-q))
            assert dist<.000001
            outline[name+k]=peak(dist,1000.)
        hand=s.vertices['hand'+k]
        local=hand@palm(sign,bind(sign)[:,1],s.glb.bind['lower'+k],s.glb.bind['hand'+k])
        # The core has 49.5 mm radius. Seven raised turns of waxed cord
        # extend to 53.2 mm. Pads can nest between neighbouring turns.
        grips[k]=[]
        for y in (-.078,-.026,.026,.078):
            test=(abs(local[:,1]-y)<.019)&(local[:,2]<-.005)
            gap=norm(local[test][:,[0,2]])-.0495
            assert len(gap)>50 and -.0045<gap.min()<.0038,(k,y,gap.min())
            grips[k].append(peak(gap.min(),1000))
    return dict(triangles=s.tris,joints=len(s.glb.joints),materials=len(s.glb.doc['materials']),
              maps=images,marker_to_blade_vertex_mm=outline,grip_core_seating_mm=grips)

def deck_gap(s,m,k):
    from galley import CUT,deck_drop
    v=s.vertices['hand'+k]
    floor=1e5
    height=(m.m['hand'+k][:,1,:]@s.hulls['hand'+k].T).min(1)+m.p['hand'+k][:,1]
    for i in np.where(height<.878)[0]:
        q=v@m.m['hand'+k][i].T+m.p['hand'+k][i]
        p=(q-m.p['keel'][i])@m.m['keel'][i]+KEEL
        x,y,z=p.T
        w,l,h=CUT(z).T
        base=np.where(abs(x)<w,h+.018-deck_drop(x,z),h-.05)
        floor=min(floor,(y-np.where(abs(z-.18)<.091,np.maximum(base,.805),base)).min())
    return floor if floor<1e4 else float(height.min())-.805

def check(s):
    geometry_data=geometry(s)
    motions={k:Motion(s,k) for k in s.glb.anims}
    assert set(motions)==set(ACTIONS)|{name for name,_,_ in STATES}
    seams={}
    for k,d,loop in STATES:
        m=motions[k]
        assert m.mark['loop']==loop and abs(m.mark['duration']-d)<1e-5
        if loop:seams[k]=seam(m,m)
    for a,b in [('port','starboard'),('starboard','port')]:
        seams[a+'_then_'+b]=seam(motions['sounder_'+a],motions['sounder_'+b+'_end'])
    details={}
    for name,m in motions.items():
        assert m.n==round(120*m.mark['duration'])+1
        lo=min(np.min(f) for f in m.floor(s).values())
        assert lo>-.00001,(name,'floor penetration',lo)
        speed=max(np.max(v) for v in m.velocity.values())
        assert speed<14.,(name,'angular step',speed)
        arms={}
        for k,sign in SIDES:
            gap=norm(m.socket('hand'+k)-m.socket('grip'+k))
            assert gap.max()<.0016 and gap[::2].max()<.000001
            for a,b,dist in [('lock','blade',OUTBOARD),('lock','grip',GRIP)]:
                assert abs(norm(m.socket(a+k)-m.socket(b+k))-dist).max()<.000001
            clearance=clearances(s,m,k)
            assert clearance[1]>.005
            over_deck=deck_gap(s,m,k)
            assert over_deck>.004,(name,k,over_deck)
            arms[k]=dict(key_error_mm=peak(gap[::2],1000.),raw_half_key_error_mm=peak(gap,1000.),
              forearm_clearance_mm=peak(clearance[1],1000.),wrist_angle_deg=peak(clearance[0]),
              palm_deck_margin_mm=peak(over_deck,1000.))
        line=dict(samples=m.n,floor_mm=peak(lo,1000.),arms=arms,max_degrees_per_key=peak(speed))
        if name in ACTIONS:
            w,a,r=ACTIONS[name]
            assert np.allclose([m.mark['contact'],m.mark['activeEnd'],m.mark['duration']],
                               [w*.001,(w+a)*.001,(w+a+r)*.001])
            active=(m.t>=w*.001-1e-6)&(m.t<=(w+a)*.001+1.e-6)
            goal=[]
            for k,sign in SIDES:
                blade=m.socket('blade'+k)
                if name=='sounder_scull':
                    alpha=np.radians(15.+270.*(m.t[active]-w*.001))
                    ref=vec(sign*(.825+ARC*np.sin(alpha)),.42,.18+ARC*np.cos(alpha))
                elif ('port' in name and sign>0) or ('starboard' in name and sign<0):
                    other='L' if k=='R' else 'R'
                    foretell=(m.t>=.3-1.e-6)&(m.t<=w*.001+1.e-6)
                    flag=m.socket('vane'+k)-m.socket('vane'+other)
                    tip=blade-m.socket('blade'+other)
                    assert flag[foretell,1].min()>.95 and tip[foretell,1].min()>.17
                    line['signal']=dict(safe=k,minimum_flag_above_m=peak(flag[foretell,1].min()),
                        minimum_tip_above_m=peak(tip[foretell,1].min()),
                        lifted_blade_y_m=peak(blade[active,1]))
                    continue
                else:ref=V(sign*GOAL_X,0,GOAL_Z)
                goal.append(norm(blade[active]-ref).max())
            assert max(goal)<.000002,(name,goal)
            line['surface_error_mm']=peak(goal,1000.)
        if name=='walk':
            assert m.mark['speed']==SPEED and m.mark['travel']==[0.,3.6]
            z=[]
            for k,sign in SIDES:
                toe=m.socket('blade'+k)[22:135:2]
                assert abs(toe[:,1]).max()<.000001
                z.append(np.ptp(toe[:,2]+m.t[22:135:2]*SPEED))
            assert max(z)<.000001
            line['drive_slip_mm']=peak(z,1000.)
        details[name]=line
    result=dict(model_sha256=s.sha,metadata_sha256=digest(s.glb.path.with_suffix('.json')),
          geometry=geometry_data,samples=sum(x.n for x in motions.values()),seams=seams,
          clips=details)
    print('Verified',result['samples'],'poses at 120 Hz.',s.tris,'triangles,',len(seams),'closed transitions.')
    return result

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--report',action='store_true')
    parser.add_argument('--rebuild',action='store_true')
    opts=parser.parse_args()
    result=check(Skin(MODEL_BANK))
    if opts.rebuild:
        from sounder import model
        with tempfile.TemporaryDirectory(dir=PROOF) as tmp:
            previous=host.OUT
            try:
                host.OUT=Path(tmp)
                model().save()
            finally:host.OUT=previous
            for ext in ('json','glb'):
                f=Path('sounder')/('model.'+ext)
                assert digest(Path(tmp)/f)==digest(MODEL_BANK/f),f
            print('Byte-identical GLB and manifest.')
    if opts.report:(HERE/'measurements.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
