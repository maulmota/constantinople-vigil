"""Porphyry Empress and Marble Mourner. Two lost statues, no sacred iconography.

The head topology begins with the two female heads from Vigil, reshaped into
carved portraits. Hands, hair, regalia, robes and veils are new here.
"""
import json, subprocess, sys
from scipy.interpolate import PchipInterpolator, LinearNDInterpolator
from scipy.spatial import ConvexHull
from studio import (Sculpture, ROOT, curve, grid, mix, linear, np, vec, rot, smooth, saturate, easy, pulse,
                    unit, blend, sin, cos, pi, tau, exp, sqrt)


def set_bones(r,imperial):
    r.bone('body','root',[0,1.37,0])
    r.bone('chest','body',[0,1.77,0])
    r.bone('head','chest',[0,2.385,.01])
    r.bone('drape','body',[0,1.39,0])
    for s,l in [(-1,'R'),(1,'L')]:
        r.bone('arm'+l,'chest',[s*.285,2.195,0])
        r.bone('elbow'+l,'arm'+l,[s*.421,1.911,.067])
        r.bone('hand'+l,'elbow'+l,[s*(.644 if imperial else .63),1.61,.29 if imperial else .157])
        r.socket('hand'+l,'hand'+l,[0,-.08,.018])
        if imperial:r.bone('sleeve'+l,'elbow'+l,[s*.433,1.615,.057])
    if imperial:
        for i in range(9):
            a=i*tau/9
            r.bone('drift'+str(i),'drape',[.39*sin(a),.39,.35*cos(a)])
    else:
        r.bone('veil','head',[0,2.55,0])
        r.bone('tears','head',[0,2.547,.153])
    r.socket('head','head',[0,.215,.084])
    r.socket('chest','chest',[0,.23,.154])


def materials(r,imperial):
    if imperial:
        r.material('stone','ffffff',.06,.427,'porphyry')
        r.material('shadow','ae95c1',.065,.51,'porphyry')
        r.material('gold','f6c272',.82,.37,'gold')
        r.material('line','e79832',.62,.26,'gold',('ff8f17',2.15))
        r.material('eyes','c6b99b',.14,.29,glow=('ffb55c',.45))
        r.material('split','eee5ea',.025,.94,'cleavage')
        r.material('portrait','ffffff',.06,.481,'cameo')
    else:
        r.material('stone','e5d9c7',.045,.67,'marble')
        r.material('shadow','aa9b8b',.025,.68,'marble')
        r.material('veil','f1eee6',.03,.59,'marble',double=True)
        r.material('eyes','91877d',.19,.46,'marble')
        r.material('tear','362f27',.82,.13,glow=('89d8ff',.046))


def head(r,imperial):
    base = 'toxotes' if imperial else 'kandelaptes'
    data=json.loads(subprocess.check_output(['node',str(ROOT/'anatomy.mjs'),base],cwd=ROOT))
    def fit(p):
        x,y,z=p.T
        y=y-(1.594 if imperial else 1.523)
        z=z-(.061 if imperial else .08)
        def gauss(u,v,sx,sy):
            return np.exp(-((abs(x)-u)/sx)**2-((y-v)/sy)**2)*saturate((z-.017)/.045)
        if imperial:
            # Narrow aquiline bridge, wide brow, proud chin and a level gaze.
            X=x*(1.54+.12*gauss(.045,.029,.031,.031)-.06*gauss(.033,-.061,.023,.016))
            Y=y*1.50+.004*gauss(.028,.035,.023,.011)
            Z=z*1.49+.009*gauss(.002,-.009,.011,.037)+.013*gauss(.017,-.101,.03,.019)
        else:
            # Longer face, tilted down. Carve the outer eyes and soften the jaw.
            X=x*(1.42-.12*gauss(.035,-.069,.035,.029))
            Y=y*1.58-.009*gauss(.045,.016,.015,.018)+.009*gauss(.014,.035,.018,.016)
            Z=z*1.38-.015*gauss(.034,.002,.021,.016)+.007*gauss(.01,.023,.015,.014)
        return vec(X,Y,Z)@rot(-4 if imperial else 14).T+[0,2.595 if imperial else 2.64,.028]
    for part,(raw,idx) in data.items():
        p=fit(np.asarray(raw).reshape(-1,3))
        faces=np.asarray(idx).reshape(-1,3)
        m=('portrait' if imperial else 'stone') if part=='Skin' else ('eyes' if part=='Sclera' else 'shadow')
        y=p[:,1]
        bound=blend('chest','head',smooth((y-2.32)/.12))
        u=np.stack((p[:,0]*2.4+p[:,2]*.7,1-p[:,1]*2.3),axis=-1)
        if imperial:
            u[:,0]=np.arctan2(p[:,0],p[:,2]-.014)*.295
        shade=.76+.22*smooth((p[:,2]+.08)/.18)
        if part=='Lash line':shade*=.49
        if not imperial:
            orbital=np.exp(-((np.abs(p[:,0])-.045)/.031)**2-((y-2.611)/.024)**2)
            shade*=1-.47*orbital
        r.mesh(m,p,faces,bound,shade,u)
        if part=='Skin':
            q=p[p[:,2]>.06]
            # Use only the forward visible shell for gold repair lines.
            order=np.argsort(q[:,2])[::-1]; q=q[order]
            key=np.round(q[:,:2]*160)
            q=q[np.unique(key,axis=0,return_index=True)[1]]
            sample=LinearNDInterpolator(q[:,:2],q[:,2],fill_value=.112)
    for s in [-1,1]:
        # A cut brow, not painted hair.
        pts=np.array([[s*.014,2.625,.142],[s*.035,2.638,.145],[s*.068,2.637,.131],[s*.086,2.623,.114]])
        if not imperial:
            pts[:,1]+=[.033,.017,.004,.006]
            pts[:,2]=sample(pts[:,:2])+.002
            # Drooping eyelid and a cheek hollow in the same stone as the face.
            lid=curve([[s*.023,2.616],[s*.039,2.609],[s*.056,2.606],[s*.074,2.612]],13)
            lid=np.column_stack((lid,sample(lid)+.003))
            r.sweep('shadow',lid,np.linspace(.0035,.0016,len(lid)),'head',shade=.29,n=6)
        r.sweep('shadow',curve(pts,10),np.linspace(.007,.002,10),'head',n=5)
    if imperial:
        for lines in [
            [[.019,2.703],[.013,2.664],[.024,2.65],[.016,2.641],[.005,2.63],[.006,2.621]],
            [[-.133,2.61],[-.108,2.6],[-.096,2.577],[-.067,2.562],[-.052,2.527],[-.028,2.516]],
            [[.085,2.567],[.076,2.54],[.054,2.532],[.039,2.503],[.047,2.471],[.027,2.438],[.051,2.375]]]:
            q=curve(lines,38); z=sample(q)+.0022
            # Slide over the higher of the two cheeks and keep the seam thin.
            r.sweep('line',np.column_stack((q,z)),np.linspace(.0019,.0008,38),'head',n=4)
        # Three rope braids cross the temple and meet at the low knot.
        r.oval('shadow',[0,2.563,-.114],[.173,.147,.123],'head',22,12)
        for k in range(3):
            for strand in range(2):
                a=np.linspace(0,tau,91)
                weave=a*17+strand*pi+k*2.3
                base=.153-.011*k+.006*np.cos(weave)
                p=vec(np.sin(a)*base,2.562+.127*np.cos(a)+.028*k+.009*np.sin(weave),
                      -.026+np.cos(a)*(.161+.005*np.cos(weave)))
                r.sweep('shadow' if k!=1 else 'stone',p,.0175,'head',n=6,shade=.85+.09*np.cos(weave[:,None]))
        for k in range(3):
            a=np.linspace(0,tau,49)
            p=vec((.121-.019*k)*np.sin(a),2.55+(.105-.015*k)*np.cos(a),-.19-.02*k+.011*np.sin(12*a))
            r.sweep('shadow',p,.021,'head',n=6)
    else:
        # Tears follow the stone before dropping clear of the chin.
        for s in [-1,1]:
            pts=curve([[s*.046,2.609,.123],[s*.041,2.58,.137],[s*.045,2.56,.139],
                       [s*.048,2.497,.14],[s*.047,2.424,.15],[s*.044,2.324,.174],[s*.048,2.19,.243]],29)
            cheek=pts[:,1]>2.536
            pts[cheek,2]=sample(pts[cheek,:2])+.004
            r.sweep('tear',pts,np.linspace(.0068,.0028,len(pts)),'tears',n=7)
            for k in [6,13,20,28]:
                r.oval('tear',pts[k],[.0063,.013,.0063],'tears',9,6)


def diadem(r):
    r.lathe('gold',[(2.666,.139),(2.67,.18),(2.682,.186),(2.704,.182),(2.748,.184),(2.756,.189),
            (2.764,.186),(2.768,.173),(2.765,.153)],'head',n=54)
    for y in (2.681,2.743,2.755):
        r.ring('gold',[0,y,0],.185,.185,.0055,'head',42,6)
    for i in range(26):
        a=i*tau/26
        r.oval('gold',[.184*sin(a),2.712,.184*cos(a)],[.011,.012,.011],'head',7,5,shade=.93)
    # Splintered columns step down at the temples. The ovolo mouldings and
    # fluted shafts are modelled relief, so the skyline survives a backlight.
    for i in range(9):
        a=i*tau/9
        h=.22 if i==0 else .133+.058*(.5+.5*cos(2.54*i+.83))
        base=np.array([.15*sin(a),2.744,.15*cos(a)])
        pivot=rot(0,a*180/pi,0)@rot(11+5*sin(i),0,3*sin(2*i))
        radius=.034 if i else .039
        p=np.array([[0,radius+.008],[.013,radius+.009],[.022,radius+.005],[.031,radius],[h-.009,radius],[h,.88*radius]])
        theta=np.linspace(0,tau,25)[None,:]
        broad=p[:,1,None] * (1+.088*np.cos(theta*8))
        y=np.tile(p[:,0,None],(1,theta.shape[1]))
        y[-1]+=(np.sin(theta*3+a)*.005+np.sin(theta+a)*.013)[0]
        q = vec(np.sin(theta)*broad,y,np.cos(theta)*broad)@pivot.T+base
        r.net('gold',q,'head',.88+.11*np.sin(8*theta+.6))
        # A broken stone core is visible from above.
        top = np.concatenate((q[-1,:-1],[q[-1].mean(0)]))
        r.mesh('split',top,[(k,(k+1)%24,24) for k in range(24)],'head')
        for offset in (.017,h-.035):
            r.ring('gold',base+pivot[:,1]*offset,radius+.005,radius+.005,.004,'head',18,5,rotation=pivot)


def veil(r):
    # One continuous ribbed sheet curves round the head and opens towards the face.
    u,v=grid(112,25)
    a0=.287+.278*v-.38*smooth((v-.56)/.4)
    a=a0+(tau-2*a0)*u
    depth=(1-v)
    fold=(.017*np.sin(22*a+v*1.42)+.007*np.cos(a*41+v*2))*(.42+.58*depth)
    width=.169+depth**1.4*.251+fold+.063*np.exp(-((v-.17)/.185)**2)
    z=.209+.107*depth+fold
    y=2.056+.761*v+.02*np.cos(a*5)*depth+.083*np.cos(a)*depth
    q=vec(width*np.sin(a),y,-.035+z*np.cos(a))
    # Pin the edge inside the sloping brim, including at the downward rear.
    q[...,1]+=(.211*q[...,2]-.075)*smooth((v-.69)/.31)
    fixed=smooth((v+.025)/.73)
    side=.77*smooth((abs(np.sin(a))-.416)/.419)*(1-smooth((v-.025)/.27))
    b={'veil':fixed,'chest':(1-fixed)*(1-side),
       'armL':side*(1-fixed)*(np.sin(a)>0),'armR':side*(1-fixed)*(np.sin(a)<=0)}
    r.net('veil',q,b,.79+7*fold,np.stack((u*2.5,1-v),-1),wrap=False)
    for j in [0,-1]:
        r.sweep('veil',q[:,j],.006,{k:x[:,j,None] for k,x in b.items()},n=6)
    for i in (0,1):
        r.sweep('veil',q[i],.005 if i==0 else .0024,{k:x[i,:,None] for k,x in b.items()},n=5)
    # Folds of hair under the edge.
    for s in [-1,1]:
        for i in range(5):
            p=curve([[s*.009,2.753,.142],[s*.063,2.704,.15],[s*.104,2.654,.129],
                    [s*.109,2.551,.104],[s*.135,2.41,.088],[s*.141,2.276,.092]],25)
            p[:,0]+=s*i*.009;p[:,2]-=i*.01
            r.sweep('shadow',p,.019,'head',n=7,shade=.84+.03*i)
    # The hat has a chipped rolled edge, flattened crown and shadowed underside.
    a=np.linspace(0,tau,85)[None,:]
    p=np.array([[2.73,.113],[2.729,.209],[2.724,.356],[2.716,.393],[2.733,.405],[2.755,.40],
                [2.784,.31],[2.801,.23],[2.825,.195],[2.85,.157],[2.859,.118],[2.874,.077],[2.878,.002]])
    chip=(.002*np.sin(18*a+1)+.003*np.sin(a*21)+.003*np.cos(a*57))*(p[:,1,None]>.27)
    z=(p[:,1,None]+chip)*.97*np.cos(a)
    q=vec((p[:,1,None]+chip)*1.11*np.sin(a),p[:,0,None]+.006*np.cos(2*a)+.211*z+chip,z)
    r.net('stone',q,'head',shade=.82+13*chip)
    r.ring('shadow',[0,2.726,0],.228,.207,.008,'head',45,5,rotation=rot(-12))


def hand(r,s,l,imperial):
    wrist=r.pivots['hand'+l]
    b='hand'+l
    mat='portrait' if imperial else 'stone'
    # A broad metacarpal taper and an opposing thumb. Fingers curl at the
    # proximal joint, then at the tips, with the little finger held further back.
    def at(x,y,z):
        q=np.array([x*s,y,z])
        return wrist+rot(-7 if imperial else -18,(-41 if imperial else 16)*s,13*s)@q
    r.sweep(mat,[at(0,.028,0),at(0,0,0),at(0,-.046,0),at(0,-.089,.002),at(-.004,-.119,0)],
            [.041,.041,.051,.056,.051],b,n=14,r2=[.039,.031,.035,.034,.024],axis=[1,0,0],cap=True)
    for i in range(4):
        x=(i-1.5)*.026
        length=[.112,.125,.117,.093][i]
        y=-.105+.011*abs(i-1.4)
        z=.005*i-.01
        curl=.033+.009*i if imperial else .041-.003*i
        path=np.array([at(x,y,z),at(x*1.09,y-length*.26,z-.006),at(x*1.23,y-length*.58,z),
                       at(x*1.29,y-length*.84,z+curl*.43),at(x*1.3,y-length*.95,z+curl*.79),
                       at(x*1.27,y-length*.98,z+curl)])
        thickness=1-.046*i
        radii=np.array([.017,.015,.0147,.012,.011,.0065])*thickness
        r.sweep(mat,path,radii,b,n=7,cap=True)
        r.oval(mat,path[2],[.014,.015,.014],b,7,5)
        r.oval(mat,path[4],[.0105,.011,.009],b,7,5)
    thumb=[at(-.026,-.023,.005),at(-.043,-.048,.02),at(-.061,-.083,.043),at(-.069,-.112,.057),at(-.064,-.132,.052)]
    r.sweep(mat,thumb,[.025,.023,.02,.017,.009],b,n=9,cap=True)
    if imperial:
        ringCentre=at(-.012,-.147,-.004)
        r.ring('gold',ringCentre,.017,.017,.0038,b,n=12,sides=5)


def sleeve(r,s,l,imperial):
    a,e,w=(r.pivots[k+l] for k in ('arm','elbow','hand'))
    bone='arm'+l
    elbow='elbow'+l
    m='stone'
    u,t=grid(34 if imperial else 30,18 if imperial else 25)
    A=u*tau
    cuff=w-([s*.057,-.068,.14] if imperial else np.zeros(3))
    center=mix(cuff[None,None,:],e[None,None,:],saturate(2*t)[...,None])
    center+=saturate(2*t-1)[...,None]*(a-e)
    if imperial:
        inward=(.5-.5*s*np.sin(A))**1.42
        trail=(1-t)**3*inward
        fold=.004*np.sin(8*A+4*t)+.004*np.cos(21*t+3*A)+.003*np.sin(31*t-5*A)*np.exp(-((t-.5)/.17)**2)
        radius=.116+.034*np.cos(pi*t)**2+fold
        base=center+vec(np.sin(A)*radius,-.605*trail+.053*np.sin(A)*s+.163*(1-t)**4*np.cos(A),np.cos(A)*radius*.88-.097*trail)
        base[...,0]+=s*.047*trail
        bind={'arm'+l:smooth((t-.36)/.27),'elbow'+l:1-smooth((t-.36)/.27)-trail,'sleeve'+l:trail}
        bind['elbow'+l]=np.maximum(0.,bind['elbow'+l])
        bind['sleeve'+l]=1-bind['elbow'+l]-bind['arm'+l]
        r.net(m,base,bind,.88+3.6*fold-.16*trail,np.stack((u,1-t),-1))
        for h,d in [(0,.009),(.043,.0055)]:
            seam=base[0]+vec(np.sin(A[0])*.008,h+np.zeros_like(A[0]),np.cos(A[0])*.008)
            bb=blend(elbow,'sleeve'+l,trail[0,:,None])
            r.sweep('gold',seam,d,bb,n=7)
        # A rolled metal facing bridges the inner and outer edges.
        band=np.stack((base[0],base[0]+[0,.044,0]))
        band+=vec(.004*np.sin(A[:2]),0,.004*np.cos(A[:2]))
        r.net('gold',band,blend(elbow,'sleeve'+l,trail[:1,:]),.78)
        for i in range(0,len(base[0])-1,3):
            bead=base[0,i]+np.array([sin(A[0,i])*.011,.022,cos(A[0,i])*.011])
            r.oval('gold',bead,.009,blend(elbow,'sleeve'+l,trail[0,i]),7,5)
        # The sleeve is hollow. Dark porphyry against the inner surface.
        lining=base[:5]-vec(np.sin(A[:5])*.006,0,np.cos(A[:5])*.006)
        r.net('shadow',lining,{k:v[:5] for k,v in bind.items()},.63,reverse=True)
        for i in (1,15,22,28):
            idx=(i+np.cumsum(r.rng.integers(-1,2,len(base))))%(base.shape[1]-1)
            seam=base[np.arange(len(base)),idx]+vec(np.sin(A[np.arange(len(base)),idx])*.006,0,np.cos(A[np.arange(len(base)),idx])*.006)
            r.sweep('line',seam,.00135,{k:v[np.arange(len(base)),idx,None] for k,v in bind.items()},n=4)
    else:
        fold=.008*np.sin(80*t+2*np.sin(3*A+t*7))+.004*np.sin(6*A+30*t)+.004*np.cos(39*t+5*A)
        radius=.067+.033*t+fold
        base=center+vec(np.sin(A)*radius,.026*np.sin(A)*s,np.cos(A)*radius)
        r.net(m,base,blend(elbow,bone,smooth((t-.36)/.27)),.9+4*fold)
        r.sweep('stone',base[0],.007,elbow,n=6)
    r.oval('stone',a,[.14,.117,.138],bone,18,8)
    r.sweep('portrait' if imperial else 'stone',[e,w,w+[0,-.02,0]],[.063,.044,.039],elbow,n=12)
    hand(r,s,l,imperial)


class Robe:
    def __init__(self,r,imperial):
        self.r,self.imperial = r,imperial
        profile=np.array([
          [.09,.476,.36,-.068],[.38,.454,.33,-.05],[.84,.366,.268,-.03],[1.3,.304,.236,-.016],
          [1.65,.257,.201,-.005],[1.79,.249,.202,0],[1.91,.258,.213,.011],[2.035,.304,.233,.018],
          [2.152,.323,.188,.015],[2.211,.285,.17,.008],[2.267,.216,.127,.006],[2.297,.126,.105,0],[2.328,.086,.072,0]])
        if not imperial:
            profile[:6,1:3]*=[.71,.79];profile[6:,1:3]*=[.88,.88]
            profile[:5,1]=[.309,.308,.288,.259,.225]
        self.fn=PchipInterpolator(profile[:,0],profile[:,1:])
    def point(self,a,y,pad=0.):
        x,z,d=np.moveaxis(self.fn(np.clip(y,.09,2.328)),-1,0)
        floor=saturate((1.95-y)/1.7)
        if self.imperial:
            # Weathered ten-sided plinth. The original silhouette and waist
            # remain, but each plane catches a separate specular highlight.
            wave=a-.01*y+.009*np.sin(3*a+y)
            plane=(wave+pi/10)%(tau/10)-pi/10
            flat=(x+z)*.5*(np.cos(pi/10)/np.cos(plane)-.97)
            chisel=.0027*np.sin(17*wave+1.32*y)+.0019*np.cos(13*wave-.24*y)
            fold=flat*(.38+.68*floor)+chisel
        else:
            wave=a+.013*np.cos(8*a+3*y)+.01*np.sin(y*5)
            fold=(.008+.005*floor)*(np.sin(34*wave)+.6*np.cos(45*wave)+.3*np.sin(68*wave+.2))
        return vec((x+fold+pad)*np.sin(a),y,(z+fold+pad)*np.cos(a)+d),fold
    def joints(self,y):
        upper=smooth((y-1.55)/.41)
        lower=1-smooth((y-.67)/.75)
        return {'body':1-upper-lower,'drape':lower,'chest':upper}
    def shell(self):
        breakY=1.775
        r=self.r
        for lo,hi in ([(.382,2.328)] if self.imperial else [(.139,breakY-.016),(breakY+.016,2.328)]):
            u,t=grid(130 if self.imperial else 164,32 if self.imperial else 15)
            a=t*t*0+u*tau
            y=lo+(hi-lo)*t
            if not self.imperial:
                y+=.119*np.sin(a)*saturate(1-abs(y-breakY)/.47)+.005*np.sin(a*13+t*9)
            else:
                # Deliberately stepped diagonal break. Avoid the smooth
                # scalloped edge of the cloth on the Marble Mourner.
                step=np.linspace(0,tau,36)
                cuts=np.random.default_rng(241).uniform(-.054,.079,len(step))
                cuts[-1]=cuts[0]
                y+=(.049*np.sin(a*3)+.023*np.sin(a*5)+np.interp(a,step,cuts))*(1-t)**13
            p,fold=self.point(a,y)
            shade=.86+4*fold-.12*(1-smooth((y-.23)/.5))-.06*np.cos(2*a)
            r.net('stone',p,self.joints(y),shade,np.stack((u*(2. if self.imperial else 2.1),2.7-y*1.13),axis=-1))
            # A real underside along the fracture, visible in a low camera.
            for row in [0,-1]:
                if self.imperial and row==0:
                    self.broken_edge(p[0])
                    continue
                capped=np.stack((p[row],p[row]*[.92,1,.92],p[row]*[.025,1,.025]))
                capped[1:, :, 1] += .008 if row==0 else -.008
                r.net('shadow',capped,self.joints(capped[:,:,1]),.74,reverse=(row==0))
        if self.imperial:self.fissures()
        else:
            # Unfilled fissures branch through the pleats below the waist.
            for line in [[[-.82,.63],[-.57,.65],[-.53,.68],[-.27,.737],[-.19,.721],[.04,.79],[.17,.836],[.441,.857],[.713,.938],[.91,.963]],
                         [[.119,.819],[.18,.769],[.214,.732],[.379,.697],[.414,.662]],
                         [[1.81,1.39],[2.02,1.42],[2.14,1.413],[2.34,1.472],[2.63,1.5],[2.79,1.557]]]:
                a,y=curve(line,72).T
                q,_=self.point(a,y,.001)
                r.sweep('shadow',q,np.linspace(.0028,.0006,len(q)),
                        self.joints(y[:,None]),n=4,shade=.52)
    def broken_edge(self,edge):
        """Build a chipped lip, a rough fractured bevel and a concave core."""
        rng=np.random.default_rng(234)
        n=len(edge)-1
        center=np.array([0,.466,-.051])
        # The surface edge reuses every vertex. Inside the break each row
        # has hard facets, exposing rough stone with radial fracture marks.
        rows=[edge]
        for fraction,sag,scatter in [(.971,-.048,.012),(.864,-.116,.038),(.71,-.142,.049),
                                       (.59,-.105,.047),(.35,-.064,.033),(.16,-.046,.018)]:
            turn=np.linspace(0,tau,27)
            offset=rng.uniform(-1,1,(3,len(turn)))
            offset[:,-1]=offset[:,0]
            delta=np.array([np.interp(np.linspace(0,tau,n+1),turn,j) for j in offset]).T
            row=center+fraction*(edge-center)+delta*[scatter*.52,scatter,scatter*.42]
            row[:,1]+=sag
            rows.append(row)
        rows.append(np.broadcast_to(center,edge.shape))
        p=np.stack(rows)
        v=p.reshape(-1,3)
        origin=np.arange(len(v)).reshape(len(rows),n+1)[:-1,:-1].ravel()
        # A bevel seen from the front faces radially out, then down.
        faces=np.stack((origin,origin+n+2,origin+1,origin,origin+n+1,origin+n+2),-1).reshape(-1,3)
        q=v[faces].reshape(-1,3)
        tex=broken_projection(q)
        shade=rng.uniform(.54,.98,len(faces)).repeat(3)
        self.r.mesh('split',q,np.arange(len(q)).reshape(-1,3),'drape',shade,tex)
    def seam(self,ang,h,w,mat='gold',d=.012,shade=1.):
        pts,_=self.point(np.asarray(ang),np.asarray(h),d)
        self.r.sweep(mat,pts,w,self.joints(np.asarray(h)[:,None]),shade,n=5 if mat!='gold' else 7)
    def fissures(self):
        r=self.r
        # Slender gold lines taper off in the stone as the fractures branch.
        for i in range(10):
            off=tau*i/10+.044
            y=np.linspace(.433,2.24,36)
            a=off+np.cumsum(r.rng.uniform(-.09,.09,len(y)))+.042*np.sin(y*8+i)
            self.seam(a,y,np.linspace(.0033,.0009,len(y)),mat='line',d=.0029)
            for j in (7,14,25):
                t=np.linspace(0,1,9)
                n=a[j]+t*r.rng.uniform(.32,.58)
                h=y[j]+np.cumsum(r.rng.uniform(-.044,.044,len(t)))
                self.seam(n,h,np.linspace(.0021,.00055,len(t)),mat='line',d=.0028)
    def trims(self):
        r=self.r
        def braid(a,y,da,dy,pad,stud=4):
            av=np.array([a-da,a,a+da]);yv=np.array([y-dy,y,y+dy])
            p,_=self.point(av,yv,pad)
            uv=np.stack((np.sin(av)*.485+av*.061,1-yv*1.6),axis=-1)
            r.net('stone',p,self.joints(yv),.94,uv,wrap=False,reverse=np.mean((a[-1]-a[0])*dy-(y[-1]-y[0])*da)<0)
            for side in (-1,1):
                aa=a+da*side;yy=y+dy*side
                self.seam(aa,yy,.0076,'gold',pad+.003)
                self.seam(a+da*.74*side,y+dy*.74*side,.0026,'gold',pad+.003)
            for i in range(0,len(a),stud):
                q,_=self.point(a[i],y[i],pad+.008)
                r.oval('gold',q,.0095,self.joints(y[i]),8,5)
        # The loros lies on the shoulders instead of intersecting bare arm caps.
        u,v=grid(88,12)
        a=tau*u
        x=(.469-.08*v-.26*v**4)*np.sin(a)
        y=2.083+.265*v+.056*np.sin(a)**2*np.sin(pi*v)-.077*np.cos(a)**3*(1-v)
        z=(.287-.062*v-.098*v**4)*np.cos(a)+.008
        mantle=vec(x,y,z)
        r.net('stone',mantle,'chest',.91,np.stack((u*2.6,1-v*.55),axis=-1))
        for k in [0,1,8,9,11,12]:
            seam=mantle[k]
            r.sweep('gold',seam,.007 if k in (0,9,12) else .0037,'chest',n=6)
        r.lathe('gold',[(2.326,.133),(2.343,.143),(2.359,.108),(2.364,.077)],'chest',n=34)
        for i in range(0,88,2):
            r.oval('gold',mantle[5,i],.0095,'chest',7,4)
        # Cross the embroidered border over the outside of the wrap. The two
        # edges independently follow the slope at her shoulder and the waist.
        edges=np.array([curve(q,52) for q in (
           [[-.286,1.634,.06],[-.261,1.743,.138],[-.151,1.84,.238],[-.014,1.952,.307],
            [.116,2.051,.305],[.25,2.155,.248],[.35,2.224,.19],[.407,2.275,.084],[.406,2.255,-.038]],
           [[-.273,1.793,.027],[-.253,1.864,.114],[-.187,1.957,.225],[-.071,2.054,.313],
            [.063,2.172,.289],[.146,2.241,.238],[.208,2.304,.181],[.238,2.345,.082],[.235,2.336,-.036]])])
        strap=mix(edges[0],edges[1],np.linspace(0,1,5)[:,None,None])
        strap[:,:,2]+=.007*np.sin(np.linspace(0,pi,5))[:,None]
        arclength=np.r_[0,np.cumsum(np.linalg.norm(np.diff(strap[2],axis=0),axis=1))]
        uv=np.stack(np.broadcast_arrays(arclength[None,:]*1.35,np.linspace(.3,0,5)[:,None]),axis=-1)
        r.net('stone',strap,self.joints(strap[:,:,1]),.94,uv,wrap=False)
        for at in (0,.15,.85,1):
            path=mix(edges[0],edges[1],at)+[0,0,.005]
            r.sweep('gold',path,.007 if at in (0,1) else .003,self.joints(path[:,1,None]),n=6)
        for q in strap[2,::2]:r.oval('gold',q,.0105,self.joints(q[1]),8,5)
        y=np.linspace(1.47,2.09,24);a=np.full_like(y,.193)
        braid(a,y,np.full_like(y,.162),np.zeros_like(y),.023,2)
        a=np.linspace(-.88,.35,21);y=1.416+.097*(a+.4)
        braid(a,y,np.zeros_like(a),np.full_like(a,.04),.023,2)
        y=np.linspace(.876,1.41,21);a=np.full_like(y,-.095)
        braid(a,y,np.full_like(y,.116),np.zeros_like(y),.021,2)
        a=np.linspace(-.86,.025,17);y=.823+.128*(a+.43)
        braid(a,y,np.zeros_like(a),np.full_like(a,.042),.021,2)


def broken_projection(q):
    # Per-face planar mapping avoids stretching the stone grain on narrow,
    # steep chips that face away from the main body.
    tri=q.reshape(-1,3,3)
    normal=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
    axis=np.argmax(abs(normal),axis=-1).repeat(3)
    i=np.arange(len(q))
    return np.stack((q[i,(axis+1)%3],q[i,(axis+2)%3]),axis=-1)*1.59


def fragments(r):
    # Chipped edges and independent orbits under the fractured skirt.
    for i in range(9):
        bone='drift'+str(i)
        a=tau*i/9
        for j in range(7):
            phi=a+r.rng.uniform(-.32,.32)
            d=(.36+.07*j if j<5 else .17+.08*j)+r.rng.uniform(-.041,.041)
            y=.254+.026*sin(i*2) if j==0 else r.rng.uniform(.07,.43)+max(d-.5,0)*.54
            at=np.array([d*sin(phi),y,.82*d*cos(phi)-.072])
            size=.077 if j==0 else r.rng.uniform(.01,.048)
            q=r.rng.uniform(-1,1,(12,3))
            q[:6]+=np.sign(q[:6])*.16
            q*=np.array([1.1,.86,.72])*size
            hull=ConvexHull(q)
            f=hull.simplices.copy()
            for k,triangle in enumerate(f):
                t=q[triangle]
                if np.dot(np.cross(t[1]-t[0],t[2]-t[0]),hull.equations[k,:3])<0:
                    f[k]=triangle[::-1]
            p=q[f].reshape(-1,3)+at
            # A few fragments retain polished faces. The others expose the
            # same granular core as the broken edge of the large plinth.
            r.mesh('split' if j%3!=1 else 'stone',p,np.arange(len(p)).reshape(-1,3),
                   bone,r.rng.uniform(.62,.95),broken_projection(p))
            if j<2:r.sweep('line',p[:3],.0025,bone,n=4)
        for j in range(5):
            p=r.pivots[bone]+r.rng.normal(0,.115,3)
            p[1]=max(.087,p[1])
            r.oval('gold',p,.006,bone,5,3)


def animate(r,imperial):
    scale=1 if imperial else .75
    if scale!=1:
        for k in r.pivots:r.pivots[k]*=scale
        for s in r.sockets.values():s['offset']=(np.array(s['offset'])*scale).tolist()
        for group in r.parts.values():
            for item in group:item[0][:]*=scale
    def pose(t,u,mode,wind=0.,active=0.):
        died=easy(u*1.3) if mode in ('death','executed') else 0
        stagger=(.87+.13*sin(tau*u)) if mode=='staggered' else 0
        hit=sin(u*pi)**1.6 if mode.startswith('hit') else 0
        still=.013 if mode=='petrified' else 1
        travel=1 if mode=='walk' else 0
        rise=1-easy(u*1.39) if mode=='spawn' else 0
        wave=tau*u
        breath=sin(wave)*still
        intro=easy((t-.03)/max(.1,wind-.21))*(1-easy((t-wind+.1)/.47)) if wind else 0
        end=pulse(t,wind+.082,.24,.66) if wind else 0
        pillar=1 if mode=='column' else 0
        split=1 if mode=='sunder' else 0
        sweep=1 if mode=='diadem' else 0
        cry=1 if mode=='lament' else 0
        chin=-8*intro+9*end+16*stagger+21*died
        twist=sweep*(42*intro-49*end)
        drop=-.56*stagger-.15*hit-1.55*died-.46*rise
        hover=(.038 if imperial else .019)*breath+.123*intro+.066*split*end+drop
        f={'body':(3*travel+7*intro-5*end+17*stagger+19*died,
                   1.75*breath-.42*twist+21*died,1.6*breath+4*hit+27*died,
                   .017*breath*scale,hover*scale,-.034*travel*scale),
           'chest':(-2.1*breath-12*intro+8*end-9*hit+18*stagger+25*died,
                    -.76*twist+.52*breath,1.7*breath+8*hit,0,.36*died*scale,-.15*died*scale),
           'drape':(-5*travel+1.7*breath,-3*breath,-1.15*breath-9*died),
           'head':(chin-.96*breath,2.1*breath+twist*.45,-.83*breath+4*died)}
        for s,l in [(-1,'R'),(1,'L')]:
            cast=1 if s==-1 or not pillar else .36
            reach=(47*intro+23*end)*cast
            fan=split*(51*intro+28*end)+cry*(20*intro+40*end)
            f['arm'+l]=(-reach-22*rise-4*breath+17*hit+18*stagger+25*died,
                -s*6*breath+twist*.49,s*(4.4*breath+fan+9*intro+20*died))
            f['elbow'+l]=(-2.2*breath+13*stagger-cast*(34*intro-18*end)-15*cry*intro,0,s*(2.3*breath-14*intro+6*hit))
            f['hand'+l]=(-4*breath+16*intro-31*end+9*hit,s*9*breath,5*breath*s+21*intro*s)
            if imperial:f['sleeve'+l]=(7*breath+16*intro+6*end,4*breath*s,5*end*s)
        if imperial:
            for i in range(9):
                a=i*tau/9
                q=sin(wave+i*.7)
                spread=.032*q+.26*intro+.64*split*end+.23*died
                f['drift'+str(i)]=(11*q,13*cos(wave+a)+90*split*end,13*breath+44*died,
                    sin(a)*spread,.049*q+.33*intro+.47*split*end+.58*died,cos(a)*spread-.046*travel)
        else:
            f['veil']=(1.75*breath+4*intro-4*end,0,1.34*breath)
            f['tears']=(1.1*breath,0,.3*breath,0,-.009*breath*scale,0)
        return f
    for mode,duration,loop in [('idle',3.68,True),('walk',2.48,True),('spawn',1.5,False),
                        ('hit_light',.28,False),('hit_heavy',.56,False),('staggered',2.7,True),
                        ('death',1.38,False),('executed',1.25,False)]:
        r.clip(mode,duration,lambda t,u:pose(t,u,mode),loop,speed=(2.65 if imperial else 3.1) if mode=='walk' else None)
    if not imperial:r.clip('petrified',3.,lambda t,u:pose(t,u,'petrified'),True)
    moves=[('column',1.28,.18,1.15),('vein',1.16,.19,.93),('diadem',.79,.28,.92),('sunder',1.55,.34,.92)] if imperial else [('lament',1.05,.19,.96)]
    for mode,wind,active,rec in moves:
        r.clip(mode,wind+active+rec,lambda t,u:pose(t,u,mode,wind,active),contact=wind,active=active)


def build(imperial):
    r=Sculpture('porphyry_empress' if imperial else 'marble_mourner',3. if imperial else 2.25)
    set_bones(r,imperial)
    materials(r,imperial)
    head(r,imperial)
    robe=Robe(r,imperial)
    robe.shell()
    if imperial:
        diadem(r)
        robe.trims()
        fragments(r)
    else:
        veil(r)
    sleeve(r,1,'L',imperial)
    sleeve(r,-1,'R',imperial)
    animate(r,imperial)
    r.save()

if __name__=='__main__':
    if len(sys.argv)==1 or 'empress' in sys.argv:build(True)
    if len(sys.argv)==1 or 'mourner' in sys.argv:build(False)
