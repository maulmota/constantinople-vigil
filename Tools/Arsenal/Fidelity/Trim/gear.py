"""Joint-local greave overlays. Regenerate through check_trim.py."""
if __name__=='__main__':
    raise SystemExit('Run check_trim.py from the parent folder.')

from gear import Rack, RIM, GILT, wing
from tailor import COPPER, X, Z, basis, np, ry, vec
from lamellar import peen

def greave_leaf(g,plate,extent):
    """Chase a fluted leaf into the centre panel of either greave length."""
    # Both ends and both outer seams return just below the actual faceted
    # plate. Follow its changing radius, including the pitch above the ankle.
    t=np.array([0.,.066,.19,.339,.51,.66,.81,.92,.98,1.])[:,None]
    # A fold at the widest circumference would otherwise bury the middle
    # of the leaf below the greave between two rows.
    ridge=(plate[2,2,1]-.096)/(extent-.135)
    t[np.argmin(abs(t-ridge)),0]=ridge
    width=.0145*np.interp(t,[0.,.066,.19,.339,.51,.66,.81,.92,.98,1.],
                       [.14,.32,.69,.94,1.,.84,.52,.28,.10,.017])
    u=np.array([-1.,-.87,-.43,-.13,0.,.13,.43,.87,1.])[None,:]
    x,y=np.broadcast_arrays(width*u,.096+t*(extent-.135))
    z=np.full(x.shape,-np.inf)
    a,b,c,d=plate[:-1,:-1],plate[:-1,1:],plate[1:,:-1],plate[1:,1:]
    for tri in ((a,b,c),(b,d,c)):
        for p,q,r in np.stack(tri,axis=2).reshape((-1,3,3)):
            e,h=q-p,r-p
            dx,dy=x-p[0],y-p[1]
            det=e[0]*h[1]-h[0]*e[1]
            f=(dx*h[1]-dy*h[0])/det
            v=(dy*e[0]-dx*e[1])/det
            covered=(f>=-1.e-8)&(v>=-1.e-8)&(f+v<=1.+1.e-8)
            z[covered]=(p[2]+e[2]*f+h[2]*v)[covered]
    assert np.all(np.isfinite(z))
    relief=np.array([0.,1.04,1.83,1.26,3.61,1.26,1.83,1.04,0.])[None,:]
    z+=.001*(relief*np.sin(t*np.pi)**.50-.32)
    g.grid(vec(x,y,z),RIM,lum=[.64,.87,1.10,.78,1.24,.91,1.04,.81,.57])

def boots(rack,side):
    k=rack.kind
    ankle=rack.b['foot_'+side]
    shin=rack.b['calf_'+side]
    sg=1 if side=='l' else -1
    bone='calf_'+side
    r=.064 if k in ('toxotes','melodos','varangian','alchemist','spatharios') else .055
    frame=basis(shin-ankle,Z)
    extent=.215 if k in ('alchemist','melodos','spatharios') else .264
    def piece(name,grade):
        return rack.piece(name+'_'+side,4,grade,bone,ankle-shin,frame)
    with piece('march',1) as g:
        g.turn([(.015,r-.009),(.033,r),(.067,r+.002),(.11,r+.005),(.15,.079),
                (extent-.008,.089),(extent,.089),(extent+.004,.078)],'hide:493123',14)
        for y,rad in [(.049,r+.003),(.14,.08),(extent-.011,.092)]:
            g.band(y,rad,.012,'hide:805636',12)
            peen(g,np.array([sg*rad,y,0]),.006,X*sg,COPPER)
    with piece('greaves',2) as g:
        for j in range(3):
            with g.frame(rot=ry((j-1)*37)):
                a=np.linspace(-.34,.34,6)
                y=np.asarray([.057,.069,.14,extent-.033,extent-.019])[:,None]
                rad=np.asarray([r+.007,r+.009,.083,.092,.094])[:,None]+.005*(1.-abs(a)/.34)
                p=vec(rad*np.sin(a),y+.012*np.cos(a*3)*(1 if j==1 else 0),rad*np.cos(a))
                if j==1:centre_plate=p.copy()
                g.grid(p,'bronze:bc8e53',lum=[.75,1.,1.05,1.13,.98,.70])
                peen(g,p[1,3],.005,Z,GILT)
                peen(g,p[-2,3],.005,Z,GILT)
        g.band(extent-.019,.096,.014,GILT,14)
    with piece('mercury',3) as g:
        g.band(.062,r+.012,.017,GILT,12)
        wing(g,[sg*(r+.01),.066,.001],ry(sg*90)@np.diag([sg,1.,1.]),1.12)
        greave_leaf(g,centre_plate,extent)
