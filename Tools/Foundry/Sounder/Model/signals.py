"""Signal yards, rope stays, articulated waxed swallowtails and the stern streamers."""
from marine import *

def spars(r,k,s):
    c=mast(s)
    b='keel'
    socket=V(.417*s,.936,-1.134)
    span=c-socket
    axis=unit(span)
    # Square braces tie the two canted masts to the stepped transom. The
    # blade can complete its 150-degree pull without fouling either stay.
    p=[socket-axis*.093,socket+.31*span,socket+.68*span,c-axis*.108,c+axis*.136]
    r.sweep('elm',p,[.087,.078,.056,.049,.042],b,.97,n=11,cap=True)
    r.sweep('ash',[q+Z*f for q,f in zip(p,[.084,.075,.055,.050,.04])],.010,b,.82,n=6)
    for t,size,wide,m in [(0.,.095,.11,'iron'),(.12,.088,.086,'brass'),(.355,.079,.067,'iron'),
                         (.682,.068,.084,'iron'),(.805,.065,.041,'brass'),(.95,.059,.048,'brass')]:
        r.band(m,b,socket+t*span,axis,size,wide,n=11,tint=.84)
    for t,rad in [(.15,.083),(.388,.077),(.728,.060)]:
        r.strand('hemp',b,socket+t*span,socket+t*span+axis*.111,rad,4.,.012)
    # Little sea-ivory finial inside a bronze stop.
    r.stud('brass',b,c+axis*.12,axis,.071,.063,11)
    r.oval('ash',c+axis*.185,[.036,.044,.036],b,10,6,.82)
    r.sweep('elm',[[s*.568,.862,-.896],[s*.589,1.326,-1.05],
                   [s*.675,1.804,-1.114],[s*.68,2.081,-1.09]],
                   [.060,.051,.04,.032],b,.85,n=9,cap=True)
    stern=V(.453*s,1.695,-1.291)
    brace=[V(.075*s,1.45,-1.37),stern,mix(c,socket,.49)]
    r.sweep('elm',brace,.044,b,.94,n=8,cap=True)
    r.strand('hemp',b,stern-X*(.034*s),stern+X*(.034*s),.048,3.,.011)
    # Vang tension and a pair of tucked rope loops behind the pilot.
    start=socket+span*.914-Z*.021
    for j,end in enumerate((stern,V(.083*s,1.44,-1.426))):
        u=np.linspace(0,1,18)[:,None]
        q=mix(start,end,u)-np.sin(pi*u)*(Y*.048+Z*(.095+j*.044))
        r.sweep('hemp',q,.013 if j==0 else .009,b,.82,n=6)
    q=stern+.024*Z
    r.stud('brass',b,q,Z,.065,.036,n=10)
    # Two hanging rope ends with wood-bound toggles. These joints lag the
    # rolling branch of the galley without carrying a gameplay attachment.
    for i in range(2):
        t=np.linspace(0,1,13)
        q=stern+vec(s*(i*.048-.016+.022*np.sin(t*7.)), -t*(.62+.105*i),
                    -.082-.059*t-.067*np.sin(pi*t)+.026*i)
        r.sweep('madder' if i==0 else 'hemp',q,.023,'tail'+k,.86,n=7)
        r.oval('brass',q[-1],[.031,.059,.031],'tail'+k,9,6)
        r.oval('madder',q[-1]-.065*Y,[.025,.046,.025],'tail'+k,8,5,.87)
    # Bronze ratchet. The head of the axle and the spar are on opposite
    # tracks, leaving a visible working clearance above the mast.
    r.sweep('iron',[c-Z*.076,c+Z*.131],.077,b,n=12,cap=True)
    r.stud('brass',b,c+Z*.124,Z,.106,.041,13)
    r.stud('pitch',b,c+Z*.164,Z,.060,.019,13)
    r.stud('brass',b,c+Z*.177,Z,.037,.025,7)
    # Spar sinuous in the first third. Its eye and upper notch mark the
    # last rigid point followed by the salt effects.
    a=np.linspace(0,1,15)
    line=c+vec(s*PENNANT*a,.02*np.sin(pi*a),.057*(1-a))
    r.sweep('ash',line,.036-.02*a,'vane'+k,.82,n=9,cap=True)
    for pct in (.142,.203,.47,.71,.94):
        h=np.interp(pct,a,line[:,1])
        q=V(s*(.831+PENNANT*pct),h,c[2]+.057*(1-pct))
        r.band('hemp' if pct<.8 else 'brass','vane'+k,q,X,.045-.024*pct,.027,n=9)

def flags(r,k,s):
    c=mast(s)
    def points(u,v,h=0.):
        # The fork has a generous negative space visible from the ground.
        tip=1.-.362*(1.-abs(2.*v-1.))
        t=.096+(tip-.096)*u
        billow=(.07*np.sin(2.5*pi*t+.44*v)+.016*np.sin(7.*pi*t-2.*v)+
                .006*np.cos(4*pi*v+15*t))*(.22+.87*v)
        return c+vec(s*t*PENNANT,-v*V_DEPTH+(1-v)*.020*np.sin(pi*t)
                       +v*(.036*np.sin(t*2.2*pi)-.034*t),
                     .054*(1.-t)+billow+h)
    def ties(v):
        # Three strips pull together around the pivot as a yard is dropped.
        u=np.clip(3.*v-.40,0.,2.)
        return {'sail'+k+str(j):np.maximum(0.,1.-np.abs(u-j)) for j in range(3)}
    # The safe signal is plain ivory on both faces. Its only markings are a
    # dark stitched welt and the knotting on the hoist, so it cannot be
    # mistaken for the crossed red danger glyphs on the arena floor.
    uu=np.r_[0.,.030,np.linspace(.042,.946,25),.971,1.]
    vv=np.r_[0.,.047,np.linspace(.073,.927,15),.959,1.]
    for a,b,lo,hi,m in [(0,-1,0,1,'indigo'),(0,-1,-2,-1,'indigo'),
                        (0,1,1,-2,'indigo'),(-2,-1,1,-2,'indigo'),(1,-2,1,-2,'linen')]:
        u,v=np.meshgrid(uu[a:None if b==-1 else b+1],vv[lo:None if hi==-1 else hi+1])
        shade=.968+.031*np.cos(2*pi*u-.28*v)-.084*np.sin(3*pi*v)**6
        r.net(m,points(u,v),ties(v),shade,uv=np.stack((u*.91,v*.567),-1),reverse=s>0,wrap=False)
    for i in range(16):
        u,v=grid(1,1)
        u=.062+.053*i+u*.032
        v=.968+.013*v
        r.net('linen',points(u,v,.0022),ties(v),.76,reverse=s>0,wrap=False)
        u,v=grid(1,1)
        v=.072+.053*i+v*.031
        u=.982+u*.008
        r.net('linen',points(u,v,.0022),ties(v),.78,reverse=s>0,wrap=False)
    for i in range(7):
        # Sewn loops rather than a floating length of canvas.
        t=.146+.126*i
        a=np.linspace(.0,tau,10)
        q=c+vec(s*PENNANT*t,.016*np.sin(pi*t)+.045*np.sin(a),
                  .055*(1-t)+.044*np.cos(a))
        r.sweep('hemp',q,.008,'vane'+k,.88,n=5)
    for j in range(4):
        # Securing knots at the foot of the hoist.
        v=j/4.+.124
        q=points(.024,v,.009)
        r.oval('hemp',q,[.017,.013,.018],ties(v),6,4,.87)
