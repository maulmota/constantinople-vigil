"""Contract, surfaces and contact checks on the serialized model, never the authoring pose."""
import argparse
import json
from io import BytesIO
from PIL import Image
from inspection import *

BLADE=('heel','finA','finB','gate','lancet','lens')
YOKE=('carriage','sled')
OUT=REVIEW/'QA'

def max_gap(a,b):return float(length(np.asarray(a)-np.asarray(b)).max())
def gap(a,b,limit,what):
    error=max_gap(a,b)
    assert error<limit,(what,error,limit)
    return error
def match(a,b,start,end):
    p=max(max_gap(a.p[k][start],b.p[k][end]) for k in a.p)
    q=max(float(abs(a.m[k][start]-b.m[k][end]).max()) for k in a.m)
    assert max(p,q)<.00001,(a.label,b.label,p,q)
    return dict(position_m=p,basis_error=q)
def maximum_radius(s,m,pieces):
    maximum=0.
    for k in pieces:
        y=m.m[k][:,[0,2]]@s.hulls[k].T+m.p[k][:,[0,2],None]
        maximum=max(maximum,float(np.sqrt((y*y).sum(1).max())))
    return maximum

def surfaces(s):
    # Check the actual indexed mesh and each embedded image, without a renderer.
    d=s.glb.doc
    assert len(d['skins'])==1
    assert all(c['target']['path'] in ('translation','rotation') for a in d['animations'] for c in a['channels'])
    assert all(ch.get('interpolation','LINEAR')=='LINEAR' for a in d['animations'] for ch in a['samplers'])
    assert all('uri' not in b for b in d['buffers'])
    assert s.meta['model']=='model.glb' and s.glb.path.parent.name=='horologist'
    assert set(s.glb.anims)==set(ACTIONS)|set(STATES)
    assert len(s.glb.joints)==len(set(k.lower() for k in s.glb.joints))
    assert set(('head','eyes','caughtTooth','chest','axis','sun','moon','ratchet','tooth','handR',
        'handL','keyGrip','pawlGrip','needle','lens','heel','pivot','drop','receiver'))<=s.meta['sockets'].keys()
    dims={}
    for im in d['images']:
        assert im['mimeType']=='image/png' and 'uri' not in im
        block=d['bufferViews'][im['bufferView']]
        begin=block.get('byteOffset',0)
        with Image.open(BytesIO(s.glb.bin[begin:begin+block['byteLength']])) as tex:
            assert tex.mode=='RGB'
            dims[im['name']]=list(tex.size)
            tex.verify()
    assert len(dims)==21
    for mat in d['materials']:
        p=mat['pbrMetallicRoughness']
        colour=p['baseColorTexture']['index']
        orm=p['metallicRoughnessTexture']['index']
        norm=mat['normalTexture']['index']
        assert mat['occlusionTexture']['index']==orm
        assert len({orm,colour,norm})==3
    high=-1.
    low=1.
    raw=reverse=degenerate=0
    for key,attrs,faces,mat in s.glb.meshes():
        a,b,c=attrs['POSITION'][faces].transpose(1,0,2)
        cross=np.cross(b-a,c-a)
        degenerate+=int((length(cross)<1.e-10).sum())
        reverse+=int((dot(cross,attrs['NORMAL'][faces].sum(1))<0.).sum())
        h=attrs['POSITION'][:,1]
        high=max(high,float(h.max()))
        low=min(low,float(h.min()))
        raw+=len(h)
        assert np.all(attrs['JOINTS_0'][faces,0]==attrs['JOINTS_0'][faces[:,:1],0])
    assert abs(high-4.42)<.00001 and abs(low)<.00001,(low,high)
    assert degenerate==0 and reverse==0,(degenerate,reverse)
    offsets={}
    for k,tol in [('needle',.00001),('lens',.00001),('tooth',.00001),('caughtTooth',.0001)]:
        spec=s.meta['sockets'][k]
        error=surface_error(spec['offset'],s.triangles[spec['bone']])
        assert error<tol,(k,error)
        offsets[k]=error
    assert np.allclose(s.meta['sockets']['caughtTooth']['offset'],[.000942,-.081416,.144811],atol=.000001)
    assert np.allclose(s.meta['sockets']['eyes']['offset'],[0,.040,.094],atol=.000001)
    fingers={}
    for k in ('R','L'):
        hand=s.vertices['hand'+k]
        # Finger pads sampled in four axial bands across the actual 106 mm knob.
        rad=length(hand[:,:2])
        distances=[]
        for z in (-.078,-.026,.026,.078):
            rim=rad[abs(hand[:,2]-z)<.019]
            distances.append(float(rim.min()-.053))
        assert max(abs(np.array(distances)))<.005,(k,distances)
        # Confirm that the gripping cylinder is present on the rotating crank.
        knob=s.vertices['crank'+k]-s.meta['sockets']['grip'+k]['offset']
        ends=np.abs(length(knob[:,:2])-.053)<.00001
        assert ends.sum()>=40 and knob[ends,2].min()<-.12 and knob[ends,2].max()>.12
        fingers[k]=distances
    return dict(vertices=raw,triangles=s.tris,joints=len(s.glb.joints),height_m=high,
        bind_floor_m=low,degenerate_triangles=degenerate,reversed_vertex_normals=reverse,
        materials=[m['name'] for m in d['materials']],embedded_images=dims,
        socket_to_surface_m=offsets,pad_minus_handle_radius_m=fingers)

def working(s,m):
    label=m.label
    wind,active,recovery=ACTIONS[label]
    assert m.n==2*(wind+active+recovery)+1
    assert abs(m.mark['contact']*60-wind)<.0001
    assert abs(m.mark['activeEnd']*60-(wind+active))<.0001
    out={}
    for name,target in [('pivot',BASE),('axis',AXIS),('ratchet',RATCHET),('tooth',TOOTH)]:
        out[name+'_anchor_error_m']=gap(m.socket(name),target,1.e-5,name)
    if label in ('hour_sweep','hour_sweep_pair','hour_return','hour_sight'):
        sign=-1 if label=='hour_return' else 1
        first=0 if label=='hour_return' else wind*2
        last=(wind+active-1)*2
        if label=='hour_sweep_pair':last=m.n-1
        tick=np.arange(first,last+1)*.5
        if label=='hour_sight':angle=np.zeros_like(tick)
        else:angle=sign*(-78+156*np.clip((tick-wind)/27,0.,1.))
        direction=radius(np.radians(angle))
        side=radius(np.radians(angle+90))
        idx=slice(first,last+1)
        delta={}
        for name,d in [('heel',1.),('hingeA',1.+2.5/3),('hingeB',1.+5/3),('needle',3.5),('lens',3.5)]:
            delta[name]=gap(m.socket(name)[idx],BASE+d*direction,.00001,label+name)
        tip=m.socket('needle')[idx]
        reported=np.degrees(np.arctan2(tip[:,0],tip[:,2]))
        assert np.max(abs(reported-angle))<.0001
        mid=0.
        far=0.
        for key in BLADE:
            v=m.m[key][idx]@s.hulls[key].T+(m.p[key][idx]-BASE)[:,:,None]
            mid=max(mid,float(np.abs(np.einsum('ni,niv->nv',side,v)).max()))
            far=max(far,float(np.einsum('ni,niv->nv',direction,v).max()))
        assert mid<=.15001 and abs(far-3.5)<1.e-5,(mid,far)
        out['working']=dict(windup=wind,active=active,recovery=recovery,
             max_error_m=delta,half_width_m=mid,tip_reach_m=far,
             angle_error_degrees=float(abs(reported-angle).max()),
             samples=[dict(tick=int(tick[i]),degrees=float(reported[i]),
                       needle=tip[i].round(7).tolist()) for i in range(0,len(tick),2)])
    if label.startswith('hour_noon'):
        turn=np.minimum(np.arange(337)/96.,1)*30*(-1 if label.endswith('reverse') else 1)
        ratchet=m.m['ratchet'][:337]@Z
        gear_angle=np.degrees(np.arctan2(ratchet[:,0],ratchet[:,2]))
        sun=m.socket('sun')[:337]-AXIS
        sun_angle=np.degrees(np.arctan2(sun[:,0],sun[:,1]))-57.
        assert max(abs(gear_angle-turn).max(),abs(sun_angle-turn).max())<.0001
        events=[]
        for i,n in enumerate([88,128,168]):
            local=m.m['thorax'].transpose(0,2,1)@m.m['star'+str(i)]
            assert local[2*n-12,2,2]>.999 and local[2*n,2,2]<-.999
            events.append(dict(star=i,closed_at=n))
        out['index']=dict(total_degrees=float(gear_angle[-1]),max_gear_error_deg=float(abs(gear_angle-turn).max()),
              max_solar_error_deg=float(abs(sun_angle-turn).max()),stars=events)
    if label=='hour_eclipse':
        # Use real outer hoop vertex coordinates, independent of the bind transforms.
        widths=[]
        for k in ('circle0','circle1','circle2'):
            x=(m.m[k][96:145,0]@s.hulls[k].T)
            widths.append(float(abs(x).max()))
        assert max(widths)<.112,widths
        occult=gap(m.socket('sun')[120,:2],m.socket('moon')[120,:2],.00001,'occultation')
        assert m.socket('sun')[120,2]<-.75999 and m.socket('moon')[120,2]>.75999
        catch=gap(m.socket('drop')[164:179],m.socket('receiver')[164:179],.00005,'clepsydra')
        out['eclipse']=dict(half_width_at_ticks_48_to_72_m=widths,overlap_xy_error_m=occult,
             drop_travel_y_m=float(m.socket('drop')[0,1]-m.socket('drop')[164,1]),receiver_error_m=catch)
    return out

def grip_and_floor(s,m):
    label=m.label
    error={}
    for side,alias in [('R','keyGrip'),('L','pawlGrip')]:
        hand=m.socket('hand'+side)
        wrist=m.socket('wrist'+side)
        cuff=m.socket('cuff'+side)
        error[side]=dict(
            hand_to_grip_m=gap(hand,m.socket('grip'+side),1.e-6,'grip'),
            hand_to_effect_m=gap(hand,m.socket(alias),1.e-6,alias),
            wrist_key_m=gap(wrist[::2],cuff[::2],1.e-5,'wrist'),
            wrist_including_half_ticks_m=gap(wrist,cuff,.0035,'wrist between ticks'))
    assert max_gap(m.p['root'],O)<1.e-7
    assert np.allclose(m.m['root'],I)
    ground=m.floor(s)
    keymin=min(float(v[::2].min()) for v in ground.values())
    overall=min(float(v.min()) for v in ground.values())
    support=np.minimum(ground['footR'],ground['footL'])
    assert keymin>-.00001 and overall>-.001,(label,keymin,overall)
    assert max(abs(support[::2]))<.00001
    out=dict(duration=m.mark['duration'],samples_120Hz=m.n,grips=error,
             lowest_vertex_keys_m=keymin,lowest_including_half_ticks_m=overall,
             max_local_rotation_degrees_per_tick=float(max(v.max() for v in m.velocity.values())))
    if label not in ('hour_sight','hour_sweep','hour_sweep_pair','hour_return'):
        radial=maximum_radius(s,m,(*BLADE,*YOKE))
        assert radial<1.16,(label,radial)
        out['stowed_radius_m']=radial
    if m.mark['loop']:out['loop_join']=match(m,m,0,-1)
    if label in ('walk','walk_f'):
        assert m.mark['speed']==2.35 and m.mark['travel']==[0.,14.1]
        error=0.
        for k,side in SIDES:
            phase=0 if k=='R' else 30
            t=np.arange(m.n)/2
            age=(t+phase)%60.
            loaded=age<=32
            actual=m.socket('foot'+k)[loaded]
            expected=ankle(side)-STAND*Y+Z*(16.-age[loaded,None])*2.35/60
            error=max(error,gap(actual,expected,.0011,'rolling sole'))
        out['planted_position_error_m']=error
    if label in ('stagger','staggered'):
        kneel=slice(70,289)
        h=m.socket('chest')[kneel,1]
        assert max(abs(h-1.2))<.042
        for k,_ in SIDES:
            assert max(abs(ground['kneeCap'+k][kneel]))<.0001
        out['kneel']=dict(from_tick=35,through_tick=144,chest_height_range_m=[float(h.min()),float(h.max())])
    if label in ('death','executed'):
        # First strike at 91 (55 from execution), then the small damped
        # rebound settles within a tenth of a millimetre of the slate.
        strike=91 if label=='death' else 55
        assert abs(ground['armillary'][strike*2])<.00001
        assert abs(ground['armillary'][-1])<.0001
        assert abs(ground['kneeCapR'][-1])<.00001
        assert abs(ground['kneeCapL'][-1])<.00001
        out['finial_floor_m']=float(ground['armillary'][-1])
        normals=[]
        for i,b in enumerate(('circle0','circle1','circle2')):
            up=m.socket('zenith'+str(i))[-1]-m.socket('axis')[-1]
            right=m.socket('east'+str(i))[-1]-m.socket('axis')[-1]
            normals.append(unit(np.cross(right,up)))
        gap(normals,normals[0],.00001,'nesting normals')
    return out

def run(s):
    results=dict(model_sha256=s.sha,manifest_sha256=digest(s.glb.path.with_suffix('.json')),
                 metrics=surfaces(s),clips={},pairs={})
    mo={}
    for label in s.meta['clips']:
        m=mo[label]=Motion(s,label)
        assert m.n==2*round(60*m.mark['duration'])+1
        record=grip_and_floor(s,m)
        if label in ACTIONS:record.update(working(s,m))
        results['clips'][label]=record
    for label,alias in [('walk','walk_f'),('staggered','stagger')]:
        results['pairs'][alias]=match(mo[label],mo[alias],slice(None),slice(None))
    results['pairs']['handoff']=match(mo['hour_sweep_pair'],mo['hour_return'],-1,0)
    results['pairs']['identical_damaging_sweeps']=match(mo['hour_sweep_pair'],mo['hour_sweep'],slice(144,200),slice(144,200))
    results['pairs']['execution_continuity']=match(mo['death'],mo['executed'],slice(72,None),slice(None))
    # Execution is the death take from tick 36. Its upper hoops have begun
    # nesting, whereas a surviving jam keeps its clock running. Check that
    # every bodily contact, sleeve, heel, finger and mask starts in place.
    executed,jam=mo['executed'],mo['staggered']
    free={'circle0','circle1','circle2','sunSpindle','moonSpindle','sun','moon','occultor'}
    keys=set(executed.p)-free
    body=max(max_gap(executed.p[k][0],jam.p[k][72]) for k in keys)
    turn=max(float(abs(executed.m[k][0]-jam.m[k][72]).max()) for k in keys)
    travel=max(max_gap(executed.p[k][0],jam.p[k][72]) for k in free)
    assert max(body,turn)<.00001 and travel<.009
    results['pairs']['execution_start']=dict(body_position_error_m=body,
        body_basis_error=turn,already_nesting_orbital_offset_m=travel)
    clips=list(results['clips'].values())
    grips=[entry for c in clips for entry in c['grips'].values()]
    results['summary']=dict(clips=len(clips),samples_120Hz=sum(c['samples_120Hz'] for c in clips),
        damage_ticks=sum(ACTIONS[n][1] for n in ('hour_sweep','hour_sweep_pair','hour_sight','hour_return')),
        max_hand_error_m=max(g['hand_to_grip_m'] for g in grips),
        max_wrist_key_error_m=max(g['wrist_key_m'] for g in grips),
        max_wrist_error_m=max(g['wrist_including_half_ticks_m'] for g in grips),
        max_radius_when_stowed_m=max(c.get('stowed_radius_m',0.) for c in clips),
        min_ground_keys_m=min(c['lowest_vertex_keys_m'] for c in clips),
        min_ground_with_midpoints_m=min(c['lowest_including_half_ticks_m'] for c in clips))
    return results

def save_json(path,value):
    path.parent.mkdir(exist_ok=True,parents=True)
    path.write_text(json.dumps(value,indent=2,allow_nan=False)+'\n',encoding='utf8')

if __name__=='__main__':
    report=run(Skin(BANK))
    save_json(OUT/'movement.json',report)
    print(json.dumps(report['summary'],indent=2))
