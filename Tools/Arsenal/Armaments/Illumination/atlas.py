"""One original set of seven material regions for the three returning kits.

The book is designed in its physical page proportions (196 mm x 270 mm)
before packing into square UV quadrants. All contours and surface channels
come from the same tools so relief, metallic leaf and glowing glass register.
"""
from __future__ import annotations
from math import pi, tau, sin, cos
from pathlib import Path
import argparse
import hashlib
from io import BytesIO
import json
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter, map_coordinates


HERE = Path(__file__).resolve().parent
FONT_ROOT = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
SIZE, GUARD, SAMPLE = 1024, 5, 4
PAGE = 512.*196./270.
REGIONS = {
    "folio_left": (0,0,512,512),
    "folio_right": (512,0,1024,512),
    "cover": (0,512,512,1024),
    "stock_inlay": (512,512,1024,640),
    "mattock_inlay": (512,640,1024,768),
    "hammered_steel": (512,768,1024,896),
    "olive_wood": (512,896,1024,1024),
}
# sRGB, linear roughness, metallic, tool depth in texels, emitted sRGB
SWATCH = {
    "vellum": ("E4CC95",.79,0.,.00,"000000"),
    "rule":   ("B99567",.72,0.,-.04,"000000"),
    "ink":    ("34231F",.77,0.,.049,"000000"),
    "carbon": ("251914",.65,0.,-.27,"000000"),
    "ochre":  ("A85422",.73,0.,.09,"000000"),
    "red":    ("A83121",.69,0.,.13,"000000"),
    "wine":   ("681F29",.72,0.,.04,"000000"),
    "saffron":("D98123",.61,.08,.19,"311306"),
    "blue":   ("294E85",.57,.02,.086,"000000"),
    "lapis":  ("142C55",.39,.08,.02,"000000"),
    "slate":  ("1A3141",.51,.08,-.07,"000000"),
    "sea":    ("187584",.48,.06,.08,"00171C"),
    "mint":   ("5EC2AD",.39,.08,.21,"113B3E"),
    "glass":  ("63CCDF",.15,.24,.47,"28A0D7"),
    "white":  ("FFF3CF",.47,.015,.23,"000000"),
    "light":  ("FFEFAB",.22,.51,.6,"FFC359"),
    "flame":  ("FE9629",.25,.23,.34,"EF4A08"),
    "bronze": ("B57335",.42,.83,.19,"000000"),
    "recess": ("532F19",.5,.66,-.28,"000000"),
    "oxide":  ("265650",.62,.12,-.12,"000000"),
    "gilt":   ("E0A147",.31,.84,.52,"000000"),
    "gold":   ("FFD478",.26,.88,.72,"000000"),
    "leaf":   ("EDBB4A",.33,.79,.19,"000000"),
    "ivory":  ("E9DBB5",.45,.07,.84,"000000"),
    "bone":   ("AE9564",.54,.09,.44,"000000"),
    "ruby":   ("9D203A",.18,.16,1.1,"38030B"),
    "jewel":  ("086080",.18,.21,1.1,"074967"),
    "hide":   ("322333",.69,.0,.05,"000000"),
    "steel":  ("A2A8A9",.42,.89,.0,"000000"),
    "olive":  ("A8713A",.55,.0,.0,"000000"),
}
NAMES=list(SWATCH)


def ink(key):
    return NAMES.index(key)


def direction(angle):
    return np.array([cos(angle),sin(angle)])


def circle(c,r,n=96,offset=0.):
    a = np.linspace(0.,tau,n+1)+offset
    return c+np.stack((np.cos(a)*r,np.sin(a)*r),-1)


def smooth(x):
    t=np.clip(x,0.,1.)
    return t*t*(3.-2.*t)


def bezier(*q,n=30):
    q=np.asarray(q)
    t=np.linspace(0.,1.,n)[:,None]
    p=np.broadcast_to(q,(n,*q.shape))
    for _ in q[1:]:
        p = p[:,:-1]*(1.-t[:,:,None])+p[:,1:]*t[:,:,None]
    return p[:,0]


class Paint:
    """A fine-grained stencil of material indices, sampled at four times scale."""
    def __init__(self,fill,width=PAGE,height=512):
        self.w,self.h=width,height
        self.stroke=Image.new("L",(round(width*SAMPLE),round(height*SAMPLE)),ink(fill))
        self.draw=ImageDraw.Draw(self.stroke)
        self.draw.fontmode='1'

    def path(self,points,k,t=1.):
        p=np.asarray(points,dtype=float)*SAMPLE
        self.draw.line([tuple(q) for q in p],fill=ink(k),width=max(1,round(t*SAMPLE)),joint="curve")

    def poly(self,points,k,edge=None,t=1.):
        p=np.asarray(points,dtype=float)*SAMPLE
        self.draw.polygon([tuple(q) for q in p],fill=ink(k))
        if edge:
            self.path(np.vstack([points,points[0]]),edge,t)

    def box(self,x,y,w,h,k,edge=None,t=1.):
        self.poly([(x,y),(x+w,y),(x+w,y+h),(x,y+h)],k,edge,t)

    def rim(self,x,y,w,h,k,t=1.):
        self.path([(x,y),(x+w,y),(x+w,y+h),(x,y+h),(x,y)],k,t)

    def dot(self,c,r,k,edge=None,t=1.):
        x,y=c
        p=tuple(round(q*SAMPLE) for q in (x-r,y-r,x+r,y+r))
        self.draw.ellipse(p,fill=ink(k))
        if edge:
            self.path(circle(c,r,40),edge,t)

    def line(self,a,b,k,t=1.):
        self.path([a,b],k,t)

    def words(self,text,center,size,k,font="pala",anchor="mm",limit=None):
        style=ImageFont.truetype(str(FONT_ROOT/(font+".ttf")),round(size*SAMPLE))
        if limit is not None:
            while style.getlength(text)>limit*SAMPLE:
                style=style.font_variant(size=style.size-1)
        self.draw.text(tuple(v*SAMPLE for v in center),text,font=style,fill=ink(k),anchor=anchor)

    def star(self,c,r,k,points=8,inner=.45,phase=0.,edge=None):
        p=[c+direction(phase+i*pi/points)*r*(inner if i%2 else 1.) for i in range(2*points)]
        self.poly(p,k,edge)

    def petal(self,c,angle,length,width,k,vein=None,border=None):
        axis=direction(angle)
        normal=direction(angle+pi/2)
        start=np.asarray(c)
        end=start+length*axis
        def side(s):
            return bezier(start,start+axis*length*.39+s*normal*width,
                          start+axis*length*.71+s*normal*width*.64,end,n=12)
        self.poly(np.r_[side(1.),side(-1.)[::-1]],k,border,.68)
        if vein:
            self.line(start+axis*length*.12,start+axis*length*.82,vein,.85)

    def flower(self,c,r,base="gold",inset="ruby",leaves=8,back="lapis"):
        c=np.asarray(c)
        self.dot(c,r,back,"gilt",max(.85,r*.083))
        for i in range(leaves):
            a=(i+.5)*tau/leaves
            self.petal(c+direction(a)*r*.12,a,r*.75,r*.317,base,"bone" if r>12 else None)
        self.dot(c,r*.213,inset,"gold",max(.53,r*.047))

    def pebble(self,c,r):
        self.dot(c,r,"recess")
        self.dot(c,r*.72,"gold")
        self.dot(c,r*.41,"gilt")


def scroll(a,start,end,w,count,k="leaf",leaves=("mint","gold")):
    """Interleaved vine with outward-reaching paired leaves and chased dots."""
    delta=np.subtract(end,start)
    length=np.linalg.norm(delta)
    angle=np.arctan2(delta[1],delta[0])
    normal=direction(angle+pi/2)
    def vine(t):
        return start+delta*t+normal*w*.42*sin(t*pi*count)
    a.path([vine(t) for t in np.linspace(0.,1.,count*16)],k,w*.155)
    for i in range(count):
        s=(-1)**i
        a.petal(vine((i+.41)/count),angle-s*1.09,w*1.57,w*.36,
                leaves[i%len(leaves)],k if w>7 else None)
        a.dot(vine((i+.81)/count)+normal*s*w*.55,w*.169,leaves[(i+1)%len(leaves)])


def page(side):
    a=Paint("vellum")
    w=a.w
    # Spacing at the gutter gives the seam a real shadow when the leaves lift.
    gutter=-side*4.
    lo,hi=23.-gutter, w-23.-gutter
    x=(lo+hi)*.5
    for i,c,s in ((0.,"red",1.2),(3.,"leaf",2.),(8.,"ink",.74),(21.,"red",.92),(24.,"leaf",1.7)):
        a.rim(lo+i,24.+i,hi-lo-2.*i,464.-2.*i,c,s)
    for y in (38.,474.):
        a.box(lo+10,y-6,hi-lo-20,12,"lapis")
        scroll(a,(lo+17,y),(hi-17,y),4.45,24,"leaf",("white","mint"))
    for b in (lo+14.,hi-14.):
        scroll(a,(b,50.),(b,462.),4.57,32,"red",("blue","ochre"))
        for y in (38,474):
            a.flower((b,y),12.3,"white","red",6)
        for y in (107.,257.,404.):
            a.star((b,y),9.2,"leaf",8,.54)
            a.dot((b,y),3.3,"red")
    for y in (60.,454.):
        a.line((lo+35,y),(x-53,y),"rule",.75)
        a.line((x+53,y),(hi-35,y),"rule",.75)
        for s in (-1.,1.):
            a.star((x+s*50.,y),5.4,"red",4,.53)
    a.words("ΦΥΛΑΚΗ" if side<0 else "ΥΑΛΟΣ",(x,60.),15.1,"wine","palab")
    a.words("Αʹ" if side<0 else "Βʹ",(x,454.),13.3,"wine","palab")
    return a,x


def copybook(a,x,verses,y,step=20.):
    for i,text in enumerate(verses):
        baseline=y+i*step
        a.line((x-125,baseline+6.5),(x+125,baseline+6.5),"rule",.44)
        if i==0:
            a.box(x-125,baseline-9.,19.,18.,"lapis","leaf",1.)
            a.words(text[0],(x-115.5,baseline),16.7,"gold","palab")
            a.words(text[1:],(x-104.,baseline),16.8,"red","palabi","lm",227.)
        else:
            a.words(text,(x-124.,baseline),16.3,"ink","palai","lm",247.)
        if i==len(verses)-1:
            a.star((x+116.,baseline),6.4,"leaf",6,.51)


def left_leaf():
    """The lost crossing. A sail passes between the two shores at night."""
    a,x=page(-1)
    l,r=x-126,x+126
    a.box(l,79,252,181,"lapis","ink",.8)
    for n,c,k in ((1,"leaf",3.2),(4,"red",1.3),(6,"gold",1.),(9,"blue",2.)):
        a.rim(l+n,79+n,252-2*n,181-2*n,c,k)
    a.box(l+9,193,234,58,"sea")
    rng=np.random.default_rng(246)
    for i in range(46):
        p=(rng.uniform(l+14,r-14),rng.uniform(94,171))
        a.star(p,rng.uniform(1.3,3.),"gold" if i%2 else "mint",4,.28)
    a.star((x+70,122),24.,"leaf",8,.32)
    a.dot((x+70,122),8.2,"light","gilt",1.)
    # A half round moon is cut into the blue above the distant fort.
    a.dot((x-76,123),19.,"leaf")
    a.dot((x-69,117),17.4,"lapis")
    for side in (-1,1):
        for j in range(3):
            dx=x+side*(106.-16*j)
            top=154.+12*j+(6 if side==-1 else 0)
            a.box(dx-9,top,18.,193-top,"ochre","ink",1.)
            a.box(dx-7,top+2,9.,190-top,"leaf")
            a.poly([(dx-10,top),(dx,top-14),(dx+10,top)],"red","gold",.86)
            a.box(dx-3,top+7,5,8,"lapis")
            for yy in (top+18,top+27):
                if yy<191:a.line((dx-7,yy),(dx+7,yy),"wine",.94)
    for j,y in enumerate(np.arange(195.,251.,6.)):
        h=np.linspace(l+10.,r-10.,172)
        a.path(np.c_[h,y+1.7*np.sin(.27*h+2.6*j)],["mint","blue","white","lapis"][j%4],1.18)
    # The mast, steering oar and line of oarports pick up the Sounder motif.
    a.line((x+6.,109.),(x+6.,207.),"gilt",4.5)
    a.line((x+5.,111.),(x+5.,204.),"gold",1.3)
    a.line((x-53.,137.),(x+51.,101.),"gilt",3.)
    a.line((x-50.,137.),(x-87.,199.),"white",1.1)
    a.line((x+49.,104.),(x+76.,195.),"leaf",1.1)
    a.poly([(x-44.,137.),(x+45.,107.),(x+25.,177.),(x-38.,190.)],"white","gold",2.)
    for pos in (0.,.39,.79):
        A=np.array([x-44.+89.*pos,137.-30.*pos])
        B=np.array([x-38.+63.*pos,190.-13.*pos])
        a.poly([A,A+(8.,-2.5),B+(6.,-1.),B],"red")
    a.flower((x+3.,150.),13.8,"gold","light",8,"blue")
    hull=np.array([(-94.,183.),(-72.,198.),(-20.,202.),(67.,195.),(90.,176.),
                   (81.,210.),(58.,221.),(-56.,225.),(-79.,212.)])+[x,0.]
    a.poly(hull,"wine","gold",2.6)
    a.path(hull[:5]+[0.,6.],"leaf",2.)
    for k in range(-3,4):
        a.line((x+17*k,210.),(x+17*k-17.,236.),"white",1.6)
        a.dot((x+17*k,210.),2.6,"ink","gold",1.1)
    a.dot((x-73.,205.),5.5,"ivory","gilt",1.)
    a.dot((x-74.,205.),2.9,"lapis")
    a.words("Η ΝΥΞ ΚΑΙ ΤΟ ΦΩΣ",(x,282),15.6,"blue","palab")
    for sign in (-1.,1.):
        a.flower((x+sign*108.,282.),11.,"gold","mint",6,"red")
    copybook(a,x,["Φυλάσσομεν τὸ φῶς τῆς πόλεως.",
                  "Δύο ἀκταί, μία θάλασσα.",
                  "Ἐν τῷ ὕδατι λάμπει ἡ πόλις.",
                  "Ἕκαστος λύχνος ὄνομα φέρει.",
                  "Οὐδεὶς μένει μόνος ἐν νυκτί.",
                  "Ἡ αὐγὴ πάλιν ἐλεύσεται."],314.,21.)
    return a


def right_leaf():
    """Five glass shards, each with a luminous core, surround the lamp."""
    a,x=page(1)
    c=np.array([x,196.])
    for radius,col in [(118.,"wine"),(116.,"leaf"),(112.,"lapis"),(96.,"gold"),
                       (93.,"red"),(90.,"leaf"),(88.,"blue"),(83.,"lapis")]:
        a.dot(c,radius,col)
    for i in range(40):
        b=tau*i/40.
        u=direction(b)
        if i%2:
            a.petal(c+u*98.,b,11.4,4.8,"mint")
        else:
            a.star(c+u*104.,6.3,"gold",5,.38,b)
    for j in range(5):
        b=-pi/2+j*tau/5.
        u,v=direction(b),direction(b+pi/2)
        a.poly([c+u*36.,c+u*54.+v*14.,c+u*86.,c+u*54.-v*14.],"sea","gold",1.9)
        a.poly([c+u*39.,c+u*55.+v*10.,c+u*80.],"glass")
        a.line(c+u*40.,c+u*82.,"white",.89)
        a.dot(c+u*56.,3.1,"light")
        b+=pi/5.
        w=direction(b)
        a.star(c+w*68.,11.,"leaf",6,.39,b)
        a.dot(c+w*68.,3.84,"ruby")
        for s in (-1.,1.):
            a.petal(c+w*42.,b+s*.79,20.7,5.4,"mint","white")
    a.dot(c,34.8,"wine","leaf",2.)
    a.dot(c,30.7,"lapis","gold",1.27)
    a.poly([c+v for v in [(-21.,4.),(-13.,12.),(-5.,15.),(-4.,20.),(-9.,22.),
                            (9.,22.),(4.,20.),(5.,15.),(13.,12.),(21.,4.)]],"leaf","gold",1.7)
    a.poly([c+v for v in [(-10.,2.),(-11.,-6.),(-5.,-16.),(-5.,-23.),(2.,-15.),
                          (8.,-11.),(11.,-5.),(8.,2.)]],"flame","gold",.92)
    a.petal(c+[0.,3.],-pi/2.,17.,7.4,"light")
    for dx in (-110.,110.):
        for dy in (-98.,98.):
            a.flower(c+[dx,dy],14.6,"ivory","leaf",6,"wine")
    copybook(a,x,["Πέντε ἀκτῖνες, μία φλόξ.",
                  "Ἡ ὕαλος τὸ φῶς φυλάσσει.",
                  "Ἡ χεὶρ γράφει ἐν τῷ ἀέρι.",
                  "Ἐκ τοῦ πυρὸς ἀνατέλλει φῶς.",
                  "Ἡ νὺξ παρέρχεται."],338.,21.)
    return a


def cover():
    """A chased sun rides the river, with a pale rosette fastening each corner."""
    a=Paint("hide")
    x=a.w/2.
    c=np.array([x,256.])
    a.box(10,10,a.w-20,a.h-20,"wine","carbon",4.)
    for inset,k,size in ((14,"bronze",5.),(17.,"gold",1.7),(28.,"recess",2.),
                         (32.,"gilt",5.),(36.,"gold",2.),(40.,"leaf",1.)):
        a.rim(inset,inset,a.w-2.*inset,512-2.*inset,k,size)
    a.box(43.,43.,a.w-86.,426.,"lapis","recess",4.)
    a.rim(44.,44.,a.w-88.,424.,"gilt",1.5)
    for side in (1.,-1.):
        b=x+side*(x-23.)
        for y in np.linspace(48.,464.,29):
            a.pebble((b,y),3.57)
        for xx in np.linspace(49.,a.w-49.,19):
            a.pebble((xx,256.+side*233.),3.42)
        for y in (57.,455.):
            scroll(a,(102.,y),(a.w-102.,y),8.,9,"gilt",("gold","ivory"))
        scroll(a,(x+side*(x-55.),100.),(x+side*(x-55.),412.),9.,19,"gilt",("gold","ivory"))
    # The river's two mouths are fastened with light blue cloisonné rosettes.
    u=np.linspace(0.,1.,130)
    path=np.c_[x+67.*np.sin(tau*u+.64),72.+368.*u]
    n=np.gradient(path,axis=0)
    normals=np.c_[n[:,1],-n[:,0]]
    normals/=np.linalg.norm(normals,axis=1,keepdims=True)
    for line,k in ((48.,"recess"),(43.,"bronze"),(38.,"gold"),(32.,"sea")):
        a.path(path,k,line)
    for offset in (-9.,0.,9.):
        q=path+normals*(offset+3.1*np.sin(u*tau*13.+offset))[:,None]
        a.path(q,"mint" if offset else "ivory",2.7 if offset else 1.6)
    for p in (path[0],path[-1]):
        a.dot(p,26.,"bronze","recess",1.8)
        a.flower(p,22.7,"mint","jewel",7,"lapis")
        a.dot(p,2.6,"glass")
    for s in (1.,-1.):
        for i in range(3):
            p=c+[s*(-68.+i*15.),s*(-148.+25.*i)]
            a.star(p,12.-i*2.6,"gold",8,.32)
            a.dot(p,2.1,"mint")
        p=c+[s*105.,-s*112.]
        a.flower(p,17.8,"gilt","ruby",6,"wine")
    # Twenty-four alternating metal rays can be identified in reflection.
    for j in range(24):
        b=j*tau/24.-pi/2
        u,v=direction(b),direction(b+pi/2)
        tip=c+u*(119. if j%2==0 else 97.)
        a.poly([c+u*58.-v*8.,c+u*87.-v*6.,tip,c+u*80.+v*8.,c+u*58.+v*8.],
               "gilt","recess",1.8)
        a.poly([c+u*69.,tip,c+u*85.-v*5.],"gold")
        a.line(c+u*69.+v*3.,c+u*88.+v*3.,"bronze",1.48)
    for r,k in ((75.,"carbon"),(72.,"bronze"),(68.,"gold"),(65.,"wine"),
                (55.,"gilt"),(52.,"gold"),(49.,"bronze")):
        a.dot(c,r,k)
    for j in range(24):
        a.dot(c+direction(j*tau/24.)*60.,3.1,"ivory" if j%3 else "mint","recess",.77)
    a.star(c,48.,"gold",12,.66,-pi/2,"recess")
    for j in range(8):
        u=direction(j*tau/8.)
        a.petal(c+u*6,j*tau/8.,27.,10.,"ivory","bone","gilt")
    a.dot(c,14.,"gold","recess",1.2)
    a.dot(c,10.,"jewel","lapis",1.)
    a.dot(c+[-3.,-4.],2.3,"glass")
    for s in (-1.,1.):
        for t in (-1.,1.):
            base=np.array([x+s*(x-53.),256.+t*203.])
            cap=np.array([(33,33),(-72,33),(-72,12),(-47,8),(-15,-22),
                          (8,-47),(12,-72),(33,-72)])*[s,t]+base
            a.poly(cap,"bronze","recess",2.6)
            a.path(np.array([(-64.,22.),(21.,22.),(21.,-63.)])*[s,t]+base,"gold",3.4)
            for j in range(4):
                a.pebble(base+[-s*(24.+j*12.),t*15.],3.)
                a.pebble(base+[s*15.,-t*(24.+j*12.)],3.)
            a.flower(base,29.5,"ivory","ruby",8,"recess")
    return a


def mount(k):
    a=Paint(k,512.,128.)
    for d,c,w in ((3.,"carbon",5.),(6.,"bronze",4.5),(10.,"gold",1.7),
                  (14.,"recess",3.),(17.,"gilt",1.7)):
        a.rim(d,d,512.-2*d,128.-2*d,c,w)
    for x in np.linspace(25,487,27):
        for y in (7.,121.):
            a.pebble((x,y),2.48)
    return a


def stock():
    """A pair of coursing swallows between gold arrow feathers and blue enamel."""
    a=mount("lapis")
    c=np.array([256.,64.])
    for s in (-1,1):
        def xy(points): return np.array(points)*[s,1]+c
        # A pointed wing silhouette leaves the lapis legible between the feathers.
        wing=xy([(45.,59.-64.),(94.,-15.),(157.,-36.),(137.,-19.),(105.,-6.),
                 (145.,-8.),(123.,3.),(107.,6.),(156.,23.),(197.,18.),
                 (179.,30.),(152.,29.),(115.,19.),(84.,14.),(70.,2.)])
        a.poly(wing,"gilt","recess",2.)
        a.path(xy([(79.,1.),(96.,-8.),(139.,-28.)]),"ivory",3.)
        a.path(xy([(89.,2.),(116.,5.),(148.,24.)]),"gold",2.8)
        a.petal(xy([55.,-1.]),0 if s>0 else pi,37.,10.,"gold","bronze")
        a.dot(xy([69.,-3.]),2.7,"lapis")
        for b in (-1.,1.):
            branch=xy([(57.,b*14.),(111.,b*47.),(163.,b*27.),(212.,b*15.)])
            a.path(bezier(*branch),"gold",2.1)
            for j in range(4):
                pos=xy([160.+j*13.,b*(23.-j*3.1)])
                a.petal(pos,(pi if s<0 else 0)+s*b*.58,15.,4.4,"mint","gilt")
        a.flower(xy([209.,0.]),17.3,"gold","jewel",7,"blue")
    a.poly([c+q for q in [(-53,0),(0,-39),(53,0),(0,39)]],"gilt","recess",1.)
    a.poly([c+q for q in [(-44,0),(0,-32),(44,0),(0,32)]],"sea","gold",2.3)
    a.flower(c,27.,"ivory","jewel",8)
    a.star(c,10.6,"glass",4,.37)
    return a


def mattock():
    """A cut vine and the name of a virtue, strength, in the metal of the cheek."""
    a=mount("bronze")
    a.box(18.,19.,476.,90.,"oxide","recess",3.2)
    for s in (-1.,1.):
        cx=256.+s*202.
        a.flower((cx,64.),29.4,"gilt","ruby",7,"recess")
        for q in (-1.,1.):
            u=np.linspace(0.,1.,72)
            x=256.+s*(67.+106.*u)
            y=64.+q*(14.+9.5*np.sin(tau*u*1.26))
            a.path(np.c_[x,y],"recess",6.6)
            a.path(np.c_[x,y],"gold",2.6)
            for t in np.arange(.11,.98,.24):
                anchor=np.array([256.+s*(67.+106.*t),64.+q*(14.+9.5*sin(tau*t*1.26))])
                angle=pi/2*q+.51*s*q*sin(t*9.)
                for turn in (-.64,0.,.64):
                    a.petal(anchor,angle+turn,15. if turn else 21.,5.9,"gilt","gold","recess")
            for t in range(3):
                a.pebble((256.+s*(169.+t*7.),64.+q*(25.+t*4.)),3.2)
    c=np.array([256.,64.])
    cartouche=np.array([(-76,0),(-62,-26),(-27,-29),(0,-40),(27,-29),(62,-26),
                       (76,0),(62,26),(27,29),(0,40),(-27,29),(-62,26)])
    for scale,k in ((1.,"recess"),(.96,"gold"),(.89,"bronze"),(.8,"recess")):
        a.poly(c+scale*cartouche,k)
    a.words("ΙΣΧΥΣ",c,24.5,"gold","palab")
    a.star(c+[0.,23.],6.,"ivory",4,.38)
    a.star(c+[0.,-23.],6.,"ivory",4,.38)
    return a


def swatches(img,w,h):
    """Accumulate all seven material panels independently to protect their seams."""
    masks=np.asarray(img.stroke)
    assert masks.max()<len(NAMES)
    lut=np.array([(*bytes.fromhex(c),r,m,z,*bytes.fromhex(e))
                  for c,r,m,z,e in SWATCH.values()],dtype=np.float32)
    result=[]
    for k,channel in enumerate(lut.T):
        field=Image.fromarray(channel[masks])
        resample=Image.Resampling.LANCZOS if k<3 else Image.Resampling.BOX
        result.append(np.asarray(field.resize((w,h),resample),float))
    return np.stack(result[:3],-1),*result[3:6],np.stack(result[6:],-1)


class Surface:
    def __init__(self,name,drawing):
        x0,y0,x1,y1=REGIONS[name]
        self.w,self.h=x1-x0-2*GUARD,y1-y0-2*GUARD
        self.rng=np.random.default_rng(9045+list(REGIONS).index(name))
        self.y,self.x=np.mgrid[:self.h,:self.w].astype(float)
        self.U,self.V=self.x/self.w,self.y/self.h
        self.base,self.rough,self.metal,self.z,self.emission=swatches(drawing,self.w,self.h)
        self.dust=self.n(2.2)
        self.grain=self.rng.normal(size=self.z.shape)
        self.clouds=self.n(51.)*.6+self.n(16.)*.34+self.n(5.)*.16
        self.style=name

    def n(self,spacing,vertical=None,v=None):
        """A continuous field grain. Rectangular cells follow the direction of the tool."""
        nx=max(3,round(self.w/spacing))
        ny=max(3,round(self.h/(vertical or spacing)))
        field=self.rng.standard_normal((ny,nx))
        out=map_coordinates(field,[(self.V if v is None else v)*ny,self.U*nx],
                            order=3,mode='grid-wrap')
        return (out-out.mean())/(out.std()+1.e-8)

    def tint(self,value):
        self.base*=value[:,:,None]

    def mix(self,color,amount):
        self.base+=(np.array(color)-self.base)*np.clip(amount[:,:,None],0.,1.)

    def vellum(self):
        # Through-light grain, dry pounce marks and the darker skin at the fold.
        u=self.U if self.style=='folio_right' else 1.-self.U
        edge=np.minimum.reduce([self.V,1.-self.V,self.U,1.-self.U])
        bleed=np.exp(-27.*edge)*(1.+.32*self.n(23.))
        gutter=np.exp(-34.*u)
        spots=smooth((self.dust*.66+self.grain*.32+self.clouds*.48-1.62)*2.)
        fibres=self.n(11.,1.5)
        wrinkles=self.n(3.,24.)
        fold=np.exp(-25.*edge)*self.n(7.)
        warm=smooth((self.n(58.)+self.clouds*.4-.46)*1.6)
        self.tint(1.+.031*self.clouds+.017*self.dust+.012*self.grain
                  +.009*fibres+.009*wrinkles-.087*bleed-.22*gutter)
        self.mix((149.,88.,29.),.08*warm+.114*bleed+.35*spots)
        self.z+=.038*fibres+.031*wrinkles+.074*fold+.023*self.grain+.13*self.clouds
        self.rough+=.023*wrinkles+.015*fibres+.027*self.clouds+.013*self.grain

    def engraved(self):
        # Stamped leather and frosted metal retain different microstructure.
        boss=self.style=='cover'
        grain=self.grain*.19+self.dust*.24+self.n(3.6)*.51
        cells=smooth((grain-.43)*2.)
        leather=1.-smooth(self.metal*2.+np.maximum(self.z-.25,0.)*4.)
        whorls=self.n(14.,3.)
        self.tint(1.+.053*self.clouds+.017*self.grain+.022*self.dust
                  +leather*(.03*grain-.09*cells)+self.metal*.026*whorls)
        self.z+=.043*grain+.049*self.clouds+leather*(.042*whorls-.128*cells)
        self.z*=2.14 if boss else 1.77
        self.rough+=self.dust*.023+self.clouds*.045+self.grain*.021+leather*.042*cells
        copper=smooth(self.metal*2.)*smooth((self.clouds*.72+grain*.45-.75)*2.3)
        self.mix((25.,86.,79.),copper*.57)
        self.metal*=1.-.59*copper
        self.rough+=.16*copper

    def stock_wood(self):
        # In the wood panels, U runs along the stock. The grain actually bends
        # around each knot in all three surface channels.
        path=self.V+.037*self.n(125.,53.)+.006*self.n(34.,13.)
        knot=np.zeros_like(self.z)
        for u,v,r in ((.16,.39,.13),(.66,.7,.18),(.92,.24,.087)):
            dx=((self.U-u+.5)%1.-.5)*self.w/(2.8*self.h*r)
            dy=((self.V-v+.5)%1.-.5)/r
            rho=np.hypot(dx,dy)
            mask=np.exp(-rho*rho)
            path+=r*dy*mask*1.61
            knot+=mask*.18+smooth(1.-rho*1.83)*.68+.087*mask*np.cos(41.*rho)
        lines=self.n(85.,1.35,path)
        ripple=np.sin(tau*(path*11.+.088*self.n(77.,9.)))
        ray=smooth((ripple-.31)*1.51)
        pores=smooth((self.n(7.,.75,path)+.23*lines-1.09)*1.47)
        shade=(.83+.034*self.clouds+.074*lines+.013*self.grain+.04*self.dust
               +.14*ray+.084*ripple-.29*pores-.72*knot)
        self.tint(shade)
        self.mix((114,105,44),smooth(.13+self.n(89.,7.,path)*.18)*.48)
        self.z+=.019*self.grain+.061*lines+.037*self.dust+.12*ripple-.21*pores-.43*knot
        self.rough+=.021*self.grain-.035*lines+.12*pores+.078*knot

    def steel(self):
        # Individual hammer bowls have softened rims. A final lengthwise filing
        # catches grazing light on the heads of the mattock and crossbow.
        hammers=np.zeros_like(self.z)
        for _ in range(170):
            u,v=self.rng.uniform(size=2)
            r=self.rng.uniform(4.,16.)
            dx=((self.U-u+.5)%1.-.5)*self.w/(r*self.rng.uniform(1.,1.65))
            dy=((self.V-v+.5)%1.-.5)*self.h/r
            d=dx*dx+dy*dy
            hammers+=(-np.exp(-2.03*d)+.095*np.exp(-12.*(d-1.12)**2))*self.rng.uniform(.32,.86)
        abrasion=self.n(33.,.86)
        lines=smooth(1.7*(self.n(18.,.91)+.25*abrasion-1.33))
        pits=smooth((self.grain*.58+self.dust*.69+self.clouds*.59-2.)*2.)
        oxide=smooth((self.clouds*.68+self.n(3.)*.32-.65)*1.64)
        self.tint(.97+.012*self.grain+.046*abrasion+.028*hammers+.06*self.clouds
                  +.079*lines-.28*pits)
        self.mix((99,65,39),.44*oxide+.52*pits)
        self.z+=hammers+.028*abrasion+.047*self.dust+.068*lines-.29*pits
        self.rough+=.022*self.grain-.029*abrasion+.04*self.clouds+.15*oxide+.13*pits
        self.metal*=1.-.36*oxide-.43*pits

    def maps(self):
        if self.style.startswith('folio_'):
            self.vellum()
        elif self.style=='olive_wood':
            self.stock_wood()
        elif self.style=='hammered_steel':
            self.steel()
        else:
            self.engraved()
        self.z+=self.metal*(.045*self.dust+.031*self.grain)
        self.rough+=self.metal*(.032*self.grain+.021*self.clouds)
        smoothed=gaussian_filter(self.z,.56)
        concavity=np.maximum(gaussian_filter(smoothed,2.03)-smoothed,0.)
        cavity=1.-np.minimum(.48,.43*concavity)
        dy,dx=np.gradient(smoothed)
        normal=np.stack([-dx,dy,np.ones_like(self.z)],axis=-1)
        normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
        orm=np.stack([cavity,np.clip(self.rough,.14,.95),self.metal],axis=-1)
        maps=dict(albedo=self.base,orm=orm*255.,normal=(normal+1.)*127.5,
                  emissive=self.emission)
        def pad(a):
            b=np.clip(np.round(a),0.,255.).astype(np.uint8)
            return np.pad(b,[(GUARD,GUARD),(GUARD,GUARD),(0,0)],mode='edge')
        return {k:pad(a) for k,a in maps.items()}


def bake():
    panels=[left_leaf,right_leaf,cover,stock,mattock,
            lambda:Paint('steel',512,128),lambda:Paint('olive',512,128)]
    output={}
    for (name,rect),draw in zip(REGIONS.items(),panels,strict=True):
        x0,y0,x1,y1=rect
        panel=Surface(name,draw())
        for channel,data in panel.maps().items():
            if channel not in output:
                output[channel]=np.zeros((SIZE,SIZE,3),np.uint8)
            output[channel][y0:y1,x0:x1]=data
    return output


def audit(root):
    maps={}
    hashes={}
    occupied=np.zeros((SIZE,SIZE),np.uint8)
    for channel in ('albedo','orm','normal','emissive'):
        p=root/(channel+'.png')
        hashes[p.name]=hashlib.sha256(p.read_bytes()).hexdigest()
        with Image.open(p) as img:
            assert img.size==(SIZE,SIZE) and img.mode=='RGB'
            maps[channel]=np.array(img)
    values=maps['normal']/127.5-1.
    deviation=np.abs(np.linalg.norm(values,axis=2)-1.)
    assert deviation.max()<.007 and values[:,:,2].min()>.25
    material={}
    for name,(x0,y0,x1,y1) in REGIONS.items():
        occupied[y0:y1,x0:x1]+=1
        for channel,data in maps.items():
            a=data[y0:y1,x0:x1]
            b=a[GUARD:-GUARD,GUARD:-GUARD]
            assert np.array_equal(a,np.pad(b,[(GUARD,GUARD),(GUARD,GUARD),(0,0)],mode='edge'))
            if channel=='emissive' and name in ('olive_wood','hammered_steel'):
                assert not b.any()
        metal=maps['orm'][y0:y1,x0:x1,2]/255.
        g=GUARD+.5
        material[name]=dict(extent=[x0,y0,x1,y1],uv=[(x0+g)/SIZE,(y0+g)/SIZE,(x1-g)/SIZE,(y1-g)/SIZE],
                            average_metallic=round(float(metal.mean()),4))
    assert occupied.min()==occupied.max()==1
    assert material['olive_wood']['average_metallic']==0
    assert material['hammered_steel']['average_metallic']>.76
    assert int(maps['emissive'][:512,:,0].max())==255
    return dict(origin='top left',size_px=SIZE,edge_px=GUARD,
                colorspace=dict(albedo='sRGB',normal='OpenGL linear',orm='linear AO roughness metallic',
                                emissive='sRGB'),
                factors=dict(baseColorFactor=[1.,1.,1.,1.],normalScale=.7,metallicFactor=1.,
                             roughnessFactor=1.,emissiveFactor=[.65,.65,.65]),
                regions=material,normals_max_abs_error=round(float(deviation.max()),6),sha256=hashes)


if __name__=='__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--out',type=Path,default=HERE)
    checks=ap.add_mutually_exclusive_group()
    checks.add_argument('--check',action='store_true')
    checks.add_argument('--rebake-check',action='store_true',
                        help='Generate again in memory and compare every encoded PNG byte')
    opts=ap.parse_args()
    root=opts.out
    if not (opts.check or opts.rebake_check):
        root.mkdir(parents=True,exist_ok=True)
        for channel,array in bake().items():
            p=root/(channel+'.pending')
            Image.fromarray(array).save(p,format='PNG',compress_level=8)
            p.replace(root/(channel+'.png'))
    result=audit(root)
    receipt=root/'atlas.json'
    if opts.check or opts.rebake_check:
        assert result==json.loads(receipt.read_text(encoding='utf8'))
        if opts.rebake_check:
            for channel,array in bake().items():
                buf=BytesIO()
                Image.fromarray(array).save(buf,format='PNG',compress_level=8)
                assert hashlib.sha256(buf.getvalue()).hexdigest()==result['sha256'][channel+'.png']
            print('Rebuilt all four maps in memory with identical PNG bytes')
    else:
        receipt.write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
    print('Validated',len(result['regions']),'material regions and',len(result['sha256']),'maps')
    print('Normal maximum unit error',result['normals_max_abs_error'])
    for name,digest in result['sha256'].items():
        print(name,digest[:12],(root/name).stat().st_size)
