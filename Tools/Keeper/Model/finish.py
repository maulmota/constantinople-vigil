"""The Keeper's anatomy and the cloth around the light."""
from bones import *
from wick import shell

def channel(r):
    # A single shallow cavity follows the inside of the coat. The visible
    # light remains continuous up to the hem however far the doors are open.
    t=np.linspace(0,1,42)[:,None]
    center=.069+.052*np.sin(t*pi)**2
    middle=.335+.24*(1-t)**4
    side=middle+.158
    for a,b,m,div in [(-side,-middle,'amber',3),(-middle,-center,'ember',7),(-center,center,'light',4),
                       (center,middle,'ember',7),(middle,side,'amber',3)]:
        u=np.linspace(0,1,div+1)[None,:]
        angle=a+(b-a)*u
        q=shell(r,t,angle,-.066)
        q[:,:,1]+=.045*(1.-t)**5
        r.net(m,q,'channel',wrap=False)
    root=shell(r,np.array(1.),np.array(0.),-.066)
    r.tube('light',curve([root-.091*Y,root,root+.063*Y-.016*Z,r.face-.133*Y-.087*Z],14),
         .025,'channel',n=9,cap=True)
    for k,s in SIDES:
        # Oil-dark loose ends, weighted by an aged cap.
        for j in range(4):
            p=r.pivots['tassel'+k]+v(s*.034*sin(j),.21,.039*j)
            q=curve([p,p+v(.029*s,-.26,-.016),p+v(.099*s,-.473+.021*j,-.074),
                     p+v(s*.108,-.554+.018*j,-.089)],9)
            r.tube('rope' if j==2 else 'pitch',q,np.linspace(.023,.010,len(q)),'tassel'+k,n=7,cap=True)
            if j==2:r.bell('selvedge',q[-2],Y,[(-.03,.012),(-.023,.019),(-.009,.02),(.008,.02)],'tassel'+k,n=11)

def cowl(r):
    # A folded, sewn-back end under the peak. At the nape the deep
    # fan of fabric laps over the weighted shoulder cowl.
    u,t=grid(78,7)
    a=u*tau
    x=(.262+.124*np.sin(pi*.899)+.031*np.cos(15*a+4.2))*np.sin(a)
    y=(.353+.019)*np.cos(a)-.169
    z=.106-.18-.512+.062*np.cos(a)
    q=vec((1-t)*x,(1-t)*(y+.235)-.235,(1-t)*z+t*(-.695)-.052*np.sin(pi*t))
    rear=r.face+q@BROW.T
    r.net('wick',rear,'hood')
    r.tube('rope',rear[0],.023,'hood',n=7)
    for i in [3,10,19,27,34,43,51,60,69,75]:
        r.tube('burn' if i%3==0 else 'rope',rear[:-1,i],np.linspace(.017,.007,7),'hood',n=6)
    for s in (-1,1):
        p=np.linspace(0,1,17)
        riff=vec((.068+.065*p)*s,.041+.009*np.sin(pi*p)-.004*p,
            .255-.035*p-.029*p*p)
        # A tiny oil ridge breaks the white glint.
        r.tube('oil',r.face+riff@BROW.T,.004,'face',n=6)
        bead=r.face+BROW@v(s*.078+.008,.031,.239)
        r.ball('glint',bead,[.024,.009,.016],'glint',n=11,h=6,R=BROW)
        r.tube('glint',[bead-.008*Y,bead-.019*Y-.002*Z],.005,'glint',n=6,cap=True)

def legs(r):
    for k,s in SIDES:
        a,b,c=leg(s)
        F='foot'+k
        T='thigh'+k
        L='calf'+k
        R=ry(9*s)
        d=c-STAND*Y
        r.lathe('pitch',[(0,0,0,.065),(0,.118,.212,.077),(.019,.153,.259,.11),(.049,.169,.29,.122)],
                F,21,loc=d,rotation=R)
        r.lathe('leather',[(.04,.167,.289,.126),(.073,.176,.294,.119),(.104,.169,.282,.111),
                (.14,.164,.27,.083),(.172,.151,.221,.052),(.204,.141,.183,.023),(.246,.124,.159,.003),
                (.261,.105,.144,.001),(.265,0.,0.,0.)],F,21,loc=d,rotation=R)
        r.lathe('iron',[(.031,.159,.288,.121),(.05,.173,.295,.121),(.068,.175,.297,.121),(.078,.174,.289,.12)],
                F,22,loc=d,rotation=R)
        for i in range(3):
            t=np.linspace(-1.17,1.17,15)
            q=d+vec(.156*np.sin(t),.104+.073*np.cos(t)-.017*i,.092+.064*i+.018*np.cos(t))@R.T
            r.tube('burn' if i!=2 else 'selvedge',q,.016,F,n=6,cap=True)
        # These are tall soft boots under a full, floor-length garment.
        # The visible cuff turns inward and disappears inside the robe.
        # The leg chains still solve through both knees. Omit internal
        # trousers which would poke through a continuous woven exterior.
        r.ball('leather',c,.125,L,n=13,h=7)
        r.bell('pitch',c,b-c,[(-.016,.085),(.074,.117),(.168,.127),(.223,.123),(.27,.109),(.293,.08),(.31,0.)],L,17)
        r.bell('leather',c,b-c,[(.061,.109),(.096,.121),(.14,.125),(.17,.128),(.203,.124),(.218,.115)],L,18)
        for t in (.124,.193):
            r.ringed('selvedge' if t>.16 else 'burn',c+unit(b-c)*t,b-c,.126,.010,L,16)
        # Woven trousers show only the compressed fold below the hem as
        # the Keeper lands on his knees. The rest stays under the coat.
        fold='gather'+k
        g=r.pivots[fold]
        r.ball('wick',g,[.18,KNEE,.195],fold,18,10)
        for i in range(3):
            a=np.linspace(-1.42,1.42,15)
            q=g+vec((.159-.008*i)*np.sin(a),.019+.032*i+.028*np.sin(a+.5),(.192-.012*i)*np.cos(a))
            r.tube('rope' if i!=1 else 'burn',q,.013,fold,n=6,cap=True)

def support(r):
    # A single articulated hand is used throughout. Along the spindle
    # the four rows of small iron fingers occupy {-95,95} mm.
    p=LEFT
    r.ball('leather',p+.087*X-.014*Z,[.059,.117,.089],'handL',15,11)
    w=p+wrist(1)
    r.tube('leather',[p+.088*X-.014*Z,w],.074,'handL',n=10,cap=True)
    r.ball('leather',w,.092,'handL',n=12,h=7)
    for j in range(4):
        y=(j-1.5)*.048
        o=p+y*Y
        r.stem('leather',o+.113*X-.018*Z,p+knuckle(j,0),.026,'handL',8)
        for h,(a,b) in enumerate(zip((.255,1.45,2.685),(1.45,2.685,3.91))):
            key=f'digit{j}_{h}'
            t=np.linspace(a,b,6)[:,None]
            out=np.cos(t)*X+np.sin(t)*Z
            q=o+out*.052
            r.ball('brass' if not h else 'iron',q[0],.024 if not h else .021,key,n=9,h=6)
            r.tube('iron' if h<2 else 'bone',q,.021 if h<2 else .019,key,n=8,axis=Y,cap=True)
            r.tube('brass',q+out*.018,.005,key,n=6,cap=True)
    q=curve([p+.127*X-.062*Y-.019*Z,p+.102*X+.023*Y-.083*Z,
             p+.013*X+.043*Y-.076*Z,p-.034*X+.052*Y-.046*Z],17)
    r.tube('iron',q,.034,'thumbL',n=9,cap=True)
    r.tube('bone',q[-7:]-.021*Z,.015,'thumbL',n=7,cap=True)
