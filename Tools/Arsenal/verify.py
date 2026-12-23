"""Check the serialized armory independently of Unreal build and render jobs.

The report covers the exported GLBs that the actor staging tool consumes.
All distances are measured in world millimetres after applying hero scale.
"""
import re
from scipy.spatial import cKDTree
from posing import Doll, dots, body_skin
from surfaces import NAMES
from weapons import *

SLOTS=('weapon','head','body','hands','feet','charm')
GRADES=('Plain','Worked','Gilded','Imperial')
ROOT=HERE.parents[1]
ITEMS=read(ROOT/'Content/Rules/items.json')
TIMING=re.compile(r'^\|\s+(\w+)\s+\|\s+(\d+)\s+\|\s+(\d+)\s+\|\s+(\d+)\s+\|',re.M)
ACTIONS={name:np.cumsum([int(a),int(b),int(c)])/1000.
         for name,a,b,c in TIMING.findall((HERE.parent/'Combat/Actions.md').read_text(encoding='utf-8'))}

def geometry(kind,filename,skinned):
    path=OUT/kind/filename
    source=Reader(path)
    assert bool(source.joints)==skinned,path
    if skinned:assert source.joints==rig(kind).joints,path
    # The original woven garments deliberately repeat paint beyond UV 0..1.
    # Keep their exact UV and triangle arrays, including dormant vertices.
    repeats={}
    if filename=='dress.glb' and kind in ('toxotes','kandelaptes'):
        from fitting import MATERIAL
        repeats={n:(a['TEXCOORD_0'],f) for n,a,f,_ in rig(kind).meshes() if n in MATERIAL[kind]}
        assert set(repeats)==set(MATERIAL[kind]),path
    original_paint=bool(repeats)
    count=0
    for name,a,indices,mat in source.meshes():
        p=a['POSITION']
        assert all(np.all(np.isfinite(v)) and len(v)==len(p) for v in a.values()),path
        assert len(p)>2 and np.max(abs(p))<4,path
        assert np.min(indices)>=0 and np.max(indices)<len(p),path
        assert np.max(abs(norm(a['NORMAL'])-1.))<.001,path
        if original_paint:
            assert name in repeats,(path,name)
            uv,faces=repeats.pop(name)
            assert np.array_equal(uv,a['TEXCOORD_0']) and np.array_equal(indices,faces),(path,name)
        else:
            assert np.min(a['TEXCOORD_0'])>=0 and np.max(a['TEXCOORD_0'])<=1,path
        if filename=='flask.glb':
            base=(np.abs(p[:,1]+.172)<1e-6)&(norm(p[:,[0,2]])<1e-6)
            assert np.count_nonzero(base)==1 and np.allclose(a['NORMAL'][base],-Y),path
        if skinned:
            assert np.max(abs(a['WEIGHTS_0'].sum(1)-1.))<.0001,path
            assert np.min(a['WEIGHTS_0'])>=0 and np.max(a['JOINTS_0'])<len(source.joints),path
        count+=len(indices)
    assert count>0 and not repeats,path
    return count

def equipment(kind,spec):
    props={name:p for name,p in spec.items() if isinstance(p,dict) and 'bone' in p}
    ref=original_props(kind).get('primary') or props['primary']
    items=[row for row in ITEMS if row.get('hero',kind)==kind]
    assert len(items)==len(SLOTS)*len(GRADES),kind
    assert 'flask' in props and 'flaskGripPose' in spec
    if kind in NEW:
        assert set(spec['sockets'])>=set(('weaponTip','weaponBase','handL','handR','shield'))
        assert 'primary' in props and 'gripPose' in spec
        assert ('secondary' in props)==(kind in SECONDARY)
        assert ('support' in spec['sockets'])==(kind in SUPPORT)
        if kind=='alchemist':assert spec['sockets']['muzzle']==spec['sockets']['weaponTip']
        for side,key in [('r','primary'),('l','secondary')]:
            if key in props:
                assert norm(props[key]['offset']-grip(kind,side))<1e-7
                assert np.allclose(qmat(props[key]['rotation']),palm(kind,side),atol=1e-7)
    for group in ['flaskGripPose','gripPose']:
        for name,q in spec.get(group,{}).items():
            assert name in rig(kind).joints and abs(norm(q)-1.)<1e-6,(kind,group,name)
    for name,p in spec.get('sockets',{}).items():
        assert p['bone'] in rig(kind).joints and np.isfinite(p['offset']).all(),(kind,name)
    groups={}
    files={}
    for key,prop in props.items():
        path=prop.get('file',key+'.glb')
        files[path]=geometry(kind,path,False)
        assert prop['bone'] in rig(kind).joints and np.isfinite(prop['offset']).all(),(kind,key)
        assert abs(norm(prop['rotation'])-1.)<1e-6 and np.min(prop['scale'])>0,(kind,key)
        if 'slot' in prop:
            slot,grade=prop['slot'],prop['grade']
            assert 0<=slot<6 and 0<=grade<4,(kind,key)
            if slot==0:
                for field in ('bone','offset','rotation','scale'):
                    assert prop[field]==ref[field],(kind,key,field)
            groups[key]=prop
    if (OUT/kind/'dress.glb').exists():
        files['dress.glb']=geometry(kind,'dress.glb',True)
    assert {p.name for p in (OUT/kind).glob('*.glb')}==set(files)|{'clips.glb'},kind
    # Each slot is independent. Ascending weapon fittings are cumulative, while
    # an exclusive charm replaces its predecessor at each grade.
    pieces={}
    for s,slot in enumerate(SLOTS):
        sets=[]
        for g,grade in enumerate(GRADES):
            row,=[r for r in items if r['slot']==slot and r['grade']==grade]
            visible=[key for key,p in groups.items() if p['slot']==s and
                     (p['grade']==g or (p.get('atLeast') and p['grade']<g))]
            assert visible or (g==0 and slot!='charm'),(kind,slot,grade)
            if s==5:assert len(visible)==1
            if s in (2,3,4):
                assert all(key[:-1]+('l' if key.endswith('r') else 'r') in visible for key in visible)
            pieces[row['id']]=visible
            sets.append(tuple(visible))
        assert len(set(sets))==4,(kind,slot)
    return dict(meshes=len(files),triangles=sum(files.values()),wearables=len(groups),items=pieces)

def stats(samples):
    flat=np.concatenate(list(samples.values()))
    worst=max(samples,key=lambda k:np.max(samples[k]))
    return dict(samples=len(flat),peak=round(float(flat.max()),4),p95=round(float(np.percentile(flat,95)),4),worst=worst)

def nearest_triangle(vertices,triangles):
    """Unsigned point-to-surface distances, including the edge Voronoi regions."""
    p=np.asarray(vertices)[:,None,:]
    a,b,c=triangles.transpose(1,0,2)
    n=unit(np.cross(b-a,c-a))
    best=abs(dots(p-a,n))
    inside=np.broadcast_to(norm(n)>.99,best.shape).copy()
    side=np.full(best.shape,np.inf)
    for start,end in [(a,b),(b,c),(c,a)]:
        v=end-start
        q=p-start
        inside &= dots(np.cross(v,q),n)>=0
        fraction=np.clip(dots(q,v)/np.maximum(1e-20,dots(v,v)),0.,1.)
        side=np.minimum(side,norm(q-fraction[...,None]*v))
    return np.where(inside,best,side).min(1)

def support_span(mesh,faces,scale,station):
    """Measure the cylindrical hide panel between its two bevels.

    Take the triangles that cross the nominal support station. Restricting
    them to leather excludes the timber shaft and the overlaid cord spiral.
    """
    uv=np.floor(mesh['TEXCOORD_0']*4).astype(int)
    hide=(uv[:,0]+4*uv[:,1])==NAMES.index('hide')
    y=mesh['POSITION'][:,1]*scale
    tri=y[faces[hide[faces].all(1)]]
    span=tri[(tri.min(1)<station)&(tri.max(1)>station)]
    assert len(span)>0,station
    return np.array([span.min(),span.max()])

def finger_contacts(kind,spec,clips):
    """Check skinned finger pads against real triangles, not just sockets.

    Six skin samples closest to the handle axis represent each pad. This
    measures proximity, not pressure or signed penetration through the wrap.
    """
    face=HERE.parent/'Portraits'/'out'/kind/'face.glb'
    full_hands=face.exists() and 'Hands' in read(face.with_suffix('.json')).get('hide',[])
    body=Reader(face) if full_hands else rig(kind)
    assert body.joints==rig(kind).joints
    attrs=next(a for name,a,_,_ in body.meshes() if name.endswith('Hands'))
    ids=attrs['JOINTS_0'][np.arange(len(attrs['POSITION'])),attrs['WEIGHTS_0'].argmax(1)]
    result={}
    support=None
    for key,side in [('flask','r')]+([('primary','r'),('secondary','l')] if kind in NEW else []):
        sip=key=='flask'
        prop=key if key in spec else 'primary'
        data=spec[prop]
        d=Doll(kind,[.63 if sip else .35]).read(clips,'flask' if sip else 'idle')
        for bone,rotation in spec['flaskGripPose' if sip else 'gripPose'].items():
            d.loc[bone]=d.m(qmat(rotation))
        d.fk()
        origin=d.socket(data['bone'],data['offset'])[0]
        orient=d.world[data['bone']][0]@qmat(data['rotation'])
        scale=np.asarray(data['scale'])*SCALE[kind]
        center=((d.socket('hand_'+side,grip(kind,side))[0]-origin)@orient)*SCALE[kind]
        offset=np.array([0.,center[1],0.])
        hand=(body_skin(d,attrs,[0])[0]-origin)@orient*SCALE[kind]-offset
        radius=norm(hand[:,[0,2]])
        pads=[]
        for finger in ('index','middle','ring','pinky','thumb'):
            joints=[body.joints.index(f'{finger}_0{i}_{side}') for i in (1,2,3)]
            indices=np.flatnonzero(np.isin(ids,joints)&(abs(hand[:,1])<.065))
            assert len(indices)>=6,(kind,key,finger)
            pads.append(hand[indices[np.argsort(radius[indices])[:6]]])
        _,a,f,_=next(Reader(OUT/kind/(prop+'.glb')).meshes())
        if key=='secondary' and prop=='primary':
            # Finger rotations stay fixed during slides. Preserve the actual
            # six skin points on each finger, in the support wrist's frame.
            local=(np.asarray(pads)-center+offset)@orient.T@d.world['hand_l'][0]
            support=(support_span(a,f,scale[1],SUPPORT[kind]),local)
        tri=(a['POSITION']*scale-offset)[f]
        tri=tri[(tri[:,:,1].min(1)<.07)&(tri[:,:,1].max(1)>-.07)&
                (norm(tri[:,:,[0,2]]).min(1)<.037)]
        assert len(tri),(kind,key)
        contact=nearest_triangle(np.concatenate(pads),tri).reshape(5,6).min(1)*1000
        assert np.max(contact)<4.,(kind,key,contact)
        result['support' if key=='secondary' and prop=='primary' else key]=contact.round(3).tolist()
    return result,support

def hem_clearance(kind,clips,key,times):
    """Sample Martim's moving hose and woven hem at matching heights/angles.

    Estimate local radius by inverse-distance weighting five nearby cloth
    vertices. Exclude the unbounded edge under the hem. This flags large
    penetrations and complements the frontal and profile render checks.
    """
    d=Doll(kind,times).read(clips,key)
    layers={}
    for label,attrs,_,_ in d.rig.meshes():
        if label not in ('Homespun','Hose'):continue
        y=attrs['POSITION'][:,1]
        vertices=np.flatnonzero((y>.49)&(y<.77))
        surface=body_skin(d,attrs,np.arange(d.n),vertices)
        layers[label]=mv(tr(d.world['pelvis'])[:,None,:,:],surface-d.pos['pelvis'][:,None,:])
    def features(p):
        x,y,z=p.T
        radius=np.hypot(x,z-.03)
        return vec(x/radius*.24,y,(z-.03)/radius*.24),radius
    coverage=[]
    for shirt,legs in zip(layers['Homespun'],layers['Hose']):
        u,outer=features(shirt)
        v,inner=features(legs)
        dist,idx=cKDTree(u).query(v,k=5)
        gap=np.average(outer[idx],axis=1,weights=1./(dist+.006))-inner
        active=(dist[:,0]<.045)&(v[:,1]>np.min(u[:,1])+.02)
        coverage.extend(gap[active])
    return round(1000.*min(coverage),3)

def animation(kind,spec):
    clips=Reader(OUT/kind/'clips.glb')
    marks=read(OUT/kind/'clips.json')['clips']
    assert set(clips.anims)==set(marks),kind
    assert clips.names==rig(kind).joints,kind
    assert 'flask' in marks
    if kind in NEW:
        assert set(marks)>=set(('idle','idle_combat','walk_f','run_f','dodge_f','charge','guard','execute'))
    seam={}
    radial={}
    radial_between={}
    margin={}
    angle={}
    pads,support=finger_contacts(kind,spec,clips)
    tip_at_hit={}
    hem={}
    keys=0
    for key,mark in marks.items():
        curves=clips.tracks(key)
        duration=mark['duration']
        times=max((t for t,x in curves.values()),key=len)
        keys+=len(times)
        assert abs(times[-1]-duration)<2e-5,(kind,key,times[-1],duration)
        for (bone,channel),(t,v) in curves.items():
            assert bone in rig(kind).joints and len(v)==len(t)
            assert t[0]==0 and np.all(np.diff(t)>0) and np.isfinite(v).all()
            if channel=='rotation':assert np.max(abs(norm(v)-1.))<1e-5
        if key in ACTIONS:
            expected=ACTIONS[key]
            actual=[mark['contact'],mark['activeEnd'],duration]
            assert np.allclose(expected,actual,atol=.0001),(kind,key,expected,actual)
            d=Doll(kind,[mark['contact']]).read(clips,key)
            tip=spec['sockets']['weaponTip']
            tip_at_hit[key]=np.round(d.socket(tip['bone'],tip['offset'])[0]*1000*SCALE[kind],1).tolist()
        if mark.get('loop'):
            d=Doll(kind,[mark.get('loopStart',0.),duration]).read(clips,key)
            seam[key]=np.array([norm(d.pos[j][1]-d.pos[j][0]) for j in
                        ('hand_l','hand_r','foot_l','foot_r','head')])*SCALE[kind]*1000.
        if kind=='martim' and key in ('idle','flask'):
            hem[key]=hem_clearance(kind,clips,key,times[::6])
            assert hem[key]>0.,(kind,key,hem[key])
        if key=='flask':
            d=Doll(kind,np.linspace(.487,.732,35)).read(clips,key)
            p=spec['flask']
            mouth={'martim':[0,-.045,.139],'toxotes':[0,-.041,.123],
                   'kandelaptes':[0,-.039,.127]}[SOURCES[kind]]
            lip=d.socket(p['bone'],p['offset']+.066*p['scale'][1]*qmat(p['rotation'])[:,1])
            lip_error=norm(lip-d.socket('head',mouth))*1000.*SCALE[kind]
            # Check the arm segment against the head as well as the bottle.
            # A perfectly aligned lip can hide a mirrored, self-intersecting
            # elbow behind the head when only the hand target is constrained.
            e=d.pos['lowerarm_r']
            v=d.pos['hand_r']-e
            h=d.socket('head',[0,.02,.016])
            q=np.clip(dots(h-e,v)/dots(v,v),0.,1.)
            clearance=float(np.min(norm(h-e-q[:,None]*v))*1000.*SCALE[kind])
            assert clearance>140.,(kind,key,clearance)
            continue
        if kind in SUPPORT:
            halfway=(times[1:]+times[:-1])*.5
            d=Doll(kind,np.r_[times,halfway]).read(clips,key)
            prop=spec['primary']
            axis=(d.world[prop['bone']]@qmat(prop['rotation']))[:,:,1]
            gap=d.socket('hand_l',grip(kind,'l'))-d.socket(prop['bone'],prop['offset'])
            axial=dots(axis,gap)
            # Measure the median skin contact of each digit along the real
            # wrapped cylinder at every key and midpoint, including wrist tilt.
            wrap,local=support
            direction=mv(tr(d.world['hand_l']),axis)
            projected=direction@local.reshape(-1,3).T
            centres=axial[:,None]*SCALE[kind]+np.median(projected.reshape(-1,5,6),axis=2)
            margin[key]=np.minimum(centres-wrap[0],wrap[1]-centres).min(1)*1000.
            angle[key]=np.degrees(np.arccos(np.clip(direction@palm(kind,'l')[:,1],-1.,1.)))
            assert margin[key].min()>0.,(kind,key,margin[key].min())
            assert angle[key].max()<1.,(kind,key,angle[key].max())
            error=norm(gap-axial[:,None]*axis)*1000.*SCALE[kind]
            radial[key]=error[:len(times)]
            radial_between[key]=error[len(times):]
    result=dict(clips=len(marks),keys=keys,contact_mm=tip_at_hit,flask_lip_mm=round(float(lip_error.max()),4),
                forearm_to_head_mm=round(clearance,2),pad_to_handle_mm=pads)
    assert result['flask_lip_mm']<1.,kind
    if hem:result['estimated_hem_margin_mm']=hem
    if seam:
        result['loop_joint_mm']=stats(seam)
        assert result['loop_joint_mm']['peak']<1.,kind
    if radial:
        result['support_mm']=stats(radial)
        result['support_half_key_mm']=stats(radial_between)
        result['support_tilt_deg']=stats(angle)
        least=min(margin,key=lambda k:margin[k].min())
        result['support_wrap_mm']=dict(span=np.round(wrap*1000.,3).tolist(),
                                       samples=sum(map(len,margin.values())),
                                       closest_edge=round(float(margin[least].min()),4),worst=least)
        assert result['support_mm']['peak']<.05,kind
        assert result['support_half_key_mm']['peak']<5.,kind
    return result

def main():
    results={}
    for k in SOURCES:
        spec=outfit(k)
        gear=equipment(k,spec)
        motion=animation(k,spec)
        results[k]=dict(**gear,**motion)
        print(k,gear['meshes'],'meshes',motion['clips'],'clips',motion['keys'],'poses',
              'flask lip',motion['flask_lip_mm'],'mm',flush=True)
        for key,stats1 in motion.items():
            if key.endswith('_mm') and isinstance(stats1,dict) and 'peak' in stats1:
                print(' ',key,stats1,flush=True)
    actions=[a for v in results.values() for a in v['contact_mm']]
    assert len(actions)==len(ACTIONS)==32 and set(actions)==set(ACTIONS)
    totals={k:sum(h[k] for h in results.values()) for k in ('meshes','wearables','clips','keys')}
    totals['actions']=len(actions)
    pads=[distance for data in results.values() for grip in data['pad_to_handle_mm'].values()
         for distance in grip]
    assert len(pads)==75
    totals.update(sampled_digits=len(pads),largest_pad_gap_mm=max(pads))
    print(totals)
    write(QA/'verification.json',dict(totals=totals,heroes=results))

if __name__=='__main__':main()
