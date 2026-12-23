"""Read all hand and effect anchors from the published nested GLB tracks."""
from inspect_alt import *
from actions import *
import fit_crossbow as bow
import fit_codex as book
import fit_mattock as hoe

def pulse(F,t):
    q=Rotation.from_matrix(tr(F[:-1])@F[1:]).magnitude()
    return np.degrees(q)/np.diff(t)/60.

def radial(p):return norm(p[:,[0,2]])
def yaw(p):return np.degrees(np.arctan2(p[:,0],p[:,2]))
def resolved(weapon,source,spec,clip,t):
    d=Doll(HELD[weapon],t).read(source,clip)
    for key,q in spec['gripPose'].items():d.loc[key]=d.m(qmat(q))
    d.fk()
    props(d,spec,source.tracks(clip),t)
    points={k:d.socket(a['bone'],a['offset']) for k,a in spec['sockets'].items()}
    return d,points

def report(weapon,step=1/240,quiet=False):
    file=folder(weapon)
    spec=read(file/'grips.json')
    src=Reader(file/'clips.glb')
    doc=read(file/'clips.json')['clips']
    out={}
    for key,mark in doc.items():
        length=mark['duration']
        t=np.linspace(0,length,int(np.ceil(length/step))+1)
        w=mark.get('contact',0.)
        a=mark.get('activeEnd',length)
        wia=np.arange(int(round((a-w)*60.)))/60+w if w else np.array([0.])
        if not len(wia):wia=np.array([w])
        t=np.unique(np.round(np.r_[t,wia],7))
        idx=np.searchsorted(t,np.round(wia,7))
        d,p=resolved(weapon,src,spec,key,t)
        base=prop_bone('primary')
        axis=d.world[base][:,:,1]
        err=norm(d.pos[base]-p['handL' if weapon=='codex' else 'handR'])
        hit=p['weaponTip' if weapon=='mattock' else 'muzzle']
        m=out[key]=dict(primary_mm=round(float(np.max(err))*1000,5),
             contact={j:v[idx[0]].round(6).tolist() for j,v in p.items()},
             active=[v.round(6).tolist() for v in hit[idx]],
             extents_m=[round(float(f(radial(hit[idx]))),6) for f in (np.min,np.max)])
        rates={k:pulse(d.loc[k],t) for k in d.loc if k.startswith(('hand_','upperarm_','lowerarm_'))}
        angular=max((float(np.max(r)),k,float(t[np.argmax(r)]*60)) for k,r in rates.items())
        m['max_step_dps60']=round(angular[0],3)
        m['max_step_bone']=angular[1]
        m['max_step_tick']=round(angular[2],3)
        if weapon=='mattock':
            offset=p['handL']-p['handR']
            span=dots(axis,offset)
            miss=norm(offset-axis*span[:,None])
            m['support_mm']=round(float(np.max(miss))*1000,5)
            m['span']=[round(float(f(span)),7) for f in (np.min,np.max)]
            m['yaw']=[round(float(a),3) for a in yaw(hit[idx])]
            m['lowest']=round(float(np.min(np.stack([p[q] for q in ('weaponBase','weaponTip','beak')])[:,:,1])),4)
        if weapon=='crossbow':
            m['support_mm']=round(float(np.max(norm(p['leverGrip']-p['handL'])))*1000,5)
            corners=[p['muzzle'],p['weaponBase']]
            for side,s in (('L',1),('R',-1)):
                tip=d.socket(prop_bone('prod'+side),bow.LIMB*s*X)
                end=d.socket(prop_bone('cord'+side),bow.CORD*Y)
                m['string'+side+'_mm']=round(float(np.max(norm(tip-end)))*1000,5)
                corners.append(tip)
            low=np.min(np.stack(corners)[:,:,1],axis=0)
            m['lowest']=round(float(np.min(low)),4)
            m['low_tick']=round(float(t[np.argmin(low)]*60),3)
            m['butt_extents']=[round(float(f(radial(p['weaponBase'][idx]))),4) for f in (np.min,np.max)]
        if weapon=='codex':
            m['lowest']=round(float(np.min(np.stack([d.socket(prop_bone('cover'+label),[s*.2,0,z]) for label,s in (('L',1),('R',-1)) for z in (-.137,.137)])[:,:,1])),4)
            trace=norm(p['weaponTip']-p['muzzle'])
            m['nearest_ink_mm']=round(float(np.min(trace))*1000.,4)
        if not quiet and key in [k for k,_ in details(weapon)]:
            print(key,hit[idx[0]].round(3),'floor',m['lowest'],m.get('low_tick',''),'hand',m.get('support_mm',''),'max',m['max_step_bone'],m['max_step_dps60'],'at',m['max_step_tick'])
    write(CHECK/(weapon+'-markers.json'),out)
    return out

if __name__=='__main__':
    for weapon in sys.argv[1:] or HELD:
        report(weapon)
