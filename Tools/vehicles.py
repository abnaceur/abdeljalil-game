"""Original TIDELINE vehicle art. Common local origin is at the middle of the wheelbase, on the road."""
from assets import *
from PIL import ImageDraw,ImageFont
from math import cos,sin,sqrt,pi,tau,atan2
import math
from scipy.interpolate import PchipInterpolator

# base colour, roughness, metallic, paint mask, tail lamp, headlamp, constant light
finish={
 'paint':('ffffff',.24,.46,1,0,0,0),'deep':('b9bcc0',.33,.42,1,0,0,0),
 'piano':('111920',.18,.44,0,0,0,0),'rubber':('20232a',.85,.03,0,0,0,0),
 'black':('090b10',.54,.25,0,0,0,0),'tyre':('22252d',.73,.025,0,0,0,0),
 'glass':('1b2a36',.1,.64,0,0,0,0),'rim':('d5e0e6',.2,.84,0,0,0,0),
 'slate':('454e5b',.34,.7,0,0,0,0),'brake':('b80610',.26,.31,0,1,0,.13),
 'drl':('cde9ff',.22,.15,0,0,1,1),'beam':('edfaff',.18,.35,0,0,1,.28),
 'amber':('ff9a13',.34,.29,0,0,0,.53),'reflector':('ed162a',.23,.3,0,.3,0,.13),
 'chrome':('8f9dab',.18,.93,0,0,0,0),'white':('eff3f5',.42,.05,0,0,0,.07),
 'red':('e92619',.34,.33,0,0,0,0),'gold':('daa347',.23,.65,0,0,0,0),
 'seat':('5d352b',.68,0,0,0,0,0),'disc':('83828a',.44,.78,0,0,0,0),
 'brushed':('a9b1b8',.41,.69,0,0,0,0),'yellow':('ffba16',.3,.14,0,0,0,.23),
 'sky':('4a6071',.16,.66,0,0,0,0),'shadow':('111417',.9,0,0,0,0,0)
}
W,H=1024,512
def maps(save=True):
    base=Image.new('RGB',(W,H),'#f3f4ed')
    mask=Image.new('RGB',(W,H),(0,107,25))
    lamp=Image.new('RGB',(W,H),(0,0,0))
    brush=ImageDraw.Draw(base)
    for i,(k,(color,rough,metal,paint,brake,head,glow)) in enumerate(finish.items()):
        x,y=i%8*128,i//8*128
        rect=(x,y,x+127,y+127)
        brush.rectangle(rect,fill='#'+color)
        ImageDraw.Draw(mask).rectangle(rect,fill=tuple(round(v*255) for v in (paint,rough,metal)))
        ImageDraw.Draw(lamp).rectangle(rect,fill=tuple(round(v*255) for v in (brake,head,glow)))
    def label(x,y,word,size,color='#18212a',weight='Black'):
        font=ImageFont.truetype('/usr/share/fonts/truetype/noto/NotoSansDisplay-'+weight+'.ttf',size)
        brush.text((x,y),word,anchor='mm',font=font,fill=color)
    brush.rectangle((1,386,509,509),outline='#263847',width=5)
    brush.rectangle((8,393,91,503),fill='#ce2f32')
    label(49,446,'7',70,'#fff8ef')
    label(164,423,'ABU',29)
    label(164,459,'DHABI',29)
    label(361,439,'29481',86)
    brush.rectangle((512,384,1023,511),fill='#ffbf08')
    label(768,437,'TAXI',108)
    for im,name in zip((base,mask,lamp),('BC','ORM','E')):
        if save:im.save(RAW/'Vehicles'/('T_Fleet_'+name+'.png'))
    return base,mask,lamp

def unit(a):
    return a/max(1e-10,float(np.linalg.norm(a)))
class Mesh:
    def __init__(self):
        self.pos=[];self.nrm=[];self.uv=[];self.faces=[];self.smooth={};self.glass=[]
    def face(self,points,mat,n=None,band=None):
        pts=np.array(points,float)
        if len(pts)<3:return
        normal=np.cross(pts[1]-pts[0],pts[-1]-pts[0])
        if np.linalg.norm(normal)<1.e-9:
            if len(pts)==4:self.face(pts[1:],mat,n)
            return
        if len(pts)==4:
            ne=np.cross(pts[2]-pts[0],pts[3]-pts[1])
            if np.linalg.norm(ne)>1e-8:normal=ne
        if n is not None and normal@n<0:normal=-normal
        if mat in ('plate','taxi'):
            u=0 if mat=='plate' else .5
            uv=[(u+.003,.997),(u+.497,.997),(u+.497,.753),(u+.003,.753)]
        else:
            i=list(finish).index(mat)
            uv=[((i%8+.5+.22*cos(tau*j/len(pts)))/8,(i//8+.5+.22*sin(tau*j/len(pts)))/4) for j in range(len(pts))]
        # UE positive X forward and positive Y to the right.
        # The reflected winding is shared with the UE FBX coordinate conversion.
        base=len(self.pos)
        self.pos.extend(pts);self.uv.extend(uv)
        self.nrm.extend([unit(normal)]*len(pts))
        if band is not None:
            for j,pt in enumerate(pts):
                key=(band,*np.rint(pt*100000).astype(int))
                self.smooth.setdefault(key,[]).append(base+j)
        for j in range(1,len(pts)-1):
            tri=[base,base+j,base+j+1]
            nn=np.cross(pts[j]-pts[0],pts[j+1]-pts[0])
            if np.linalg.norm(nn)<1.e-9:continue
            if nn@normal>0:tri.reverse()
            self.faces.append(tri);self.glass.append(int(band in ('side','roofglass')))
    def box(self,center,size,mat,basis=None):
        a,b,c=np.eye(3) if basis is None else basis
        dx,dy,dz=size
        p=np.array(center)
        i,j,k=a*dx/2,b*dy/2,c*dz/2
        for u,v,w in [(i,j,k),(j,k,i),(k,i,j)]:
            for sign in (1,-1):
                self.face([p+w*sign+v*y+u*x for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))],mat,w*sign)
    def beam(self,a,b,w,h,mat):
        a,b=np.array(a),np.array(b)
        f=unit(b-a)
        r=np.cross([0,0,1],f)
        if np.linalg.norm(r)<1.e-6:r=np.array([0,1,0])
        else:r=unit(r)
        self.box((b+a)*.5,(np.linalg.norm(b-a),w,h),mat,(f,r,np.cross(f,r)))
    def tube(self,center,axis,r0,r1,depth,mat,n=16,cap=False):
        normal=np.array(axis,float)
        u=unit(np.cross([0,0,1],normal))
        if np.linalg.norm(u)<.01:u=np.array([0,1,0])
        v=np.cross(normal,u)
        points=np.array([cos(i*tau/n)*u+sin(i*tau/n)*v for i in range(n)])
        a=points*r0+center-normal*depth*.5
        b=points*r1+center+normal*depth*.5
        for i in range(n):
            self.face([a[i-1],a[i],b[i],b[i-1]],mat,points[i])
        if cap:
            self.face(list(a),mat,-normal);self.face(list(b),mat,normal)
    def merge(self,other,p=(0,0,0),flip=False):
        i=len(self.pos)
        sign=[-1,-1,1] if flip else [1,1,1]
        self.pos.extend(np.array(other.pos)*sign+p)
        self.nrm.extend(np.array(other.nrm)*sign)
        self.uv.extend(other.uv)
        self.faces.extend(np.array(other.faces)+i);self.glass.extend(other.glass)
    def data(self):
        ns=np.array(self.nrm,dtype=float)
        for group in self.smooth.values():
            ns[group]=unit(ns[group].sum(axis=0))
        return [np.array(a) for a in (self.pos,ns,self.uv,self.faces)]

def wheel(low=False):
    m=Mesh()
    N=12 if low else 36
    def ring(y0,y1,r0,r1,mat,cap=False):
        m.tube((0,(y0+y1)/2,0),(0,1,0),r0,r1,y1-y0,mat,N,cap)
    if low:
        ring(-.32,.32,1,1,'tyre',True);ring(.33,.34,.69,.69,'chrome',True)
        ring(.342,.35,.49,.49,'slate',True)
        return m
    ring(-.334,-.25,.89,1,'tyre',True)
    for r in range(6):
        q=-.25+r/12
        ring(q,q+.072,1,1,'rubber')
        ring(q+.072,q+1/12,.986,.986,'shadow')
    ring(.25,.335,1,.91,'tyre')
    ring(.335,.358,.91,.78,'tyre')
    ring(.358,.336,.78,.717,'rubber')
    ring(.335,.355,.727,.679,'rim')
    ring(.353,.25,.68,.65,'slate')
    ring(.177,.205,.64,.64,'black',True)
    ring(.23,.246,.557,.55,'disc',True)
    ring(.238,.26,.29,.279,'slate',True)
    m.box((-.42,.262,0),(.184,.07,.48),'red')
    for j in range(5):
        def rim(t,r,y):return (cos(t)*r,y,sin(t)*r)
        angle=tau*j/5
        m.beam(rim(angle,.11,.32),rim(angle,.33,.315),.108,.106,'brushed')
        for s in [-1,1]:
            m.beam(rim(angle,.25,.316),rim(angle+.214*s,.683,.325),.065,.058,'rim')
        m.tube(rim(angle+.5,.115,.394),(0,1,0),.023,.023,.022,'chrome',8,True)
        for k in range(6):m.tube(rim(angle+k*tau/30,.478,.249),(0,1,0),.017,.017,.009,'piano',5,True)
    ring(.306,.396,.184,.158,'piano',True)
    ring(.398,.414,.071,.071,'gold',True)
    return m

def build(shape,low=False,design=None):
    # The Collection uses its own profiles with a common cockpit and hinge line.
    suv=shape in (1,7,9); coupe=shape in (2,5,8); taxi=shape==3
    base=[2.8,2.92,2.7,2.8,3.14,2.76,2.91,3.01,2.82,3.03][shape]*.5
    tyre=[.35,.393,.352,.35,.379,.367,.365,.411,.37,.407][shape]
    w=[.91,.96,.97,.91,.989,1.02,.975,1.01,1.01,1.03][shape]
    length=[2.36,2.44,2.307,2.36,2.59,2.42,2.37,2.50,2.40,2.51][shape]
    end=-length;front=length
    zadd=.167 if suv else -.105 if coupe else 0
    floor=.236 if suv else .171 if coupe else .188
    height=1.85 if suv else 1.32 if coupe else 1.48
    if design:
        height,zadd,floor=design["height"],design["offset"],design["floor"]
    belt=.93+zadd
    scale=.864 if suv else .673 if coupe else .75
    seated=.55 if suv else .339 if coupe else .41
    X0=-2.142 if suv else -1.913 if coupe else -1.716
    X1=-1.864 if suv else -.65 if coupe else -.89
    X2=.268 if suv else .168 if coupe else .359
    X3=1.129 if not coupe else 1.041
    m=Mesh();doors={-1:Mesh(),1:Mesh()}
    # Stations run bumper to bumper. A second set samples the cut-outs around each tyre.
    stations=[(end,-.126,.789),(end+.047,-.067,.85),(end+.134,-.022,.884),(end+.30,-.006,.905),
        (-base,.021,.945),(-.9,-.012,.931),(-.455,-.024,.921),(.17,-.028,.907),(.782,-.015,.9),
        (1.05,.001,.898),(base,.021,.909),(1.601,.012,.877),
        (1.818,.003,.843),(front-.318,-.018,.798),(front-.149,-.039,.753),
        (front-.065,-.078,.726),(front-.013,-.131,.704),(front,-.176,.671 if not suv else .775)]
    if design:
        X0,X1,X2,X3=design["cabin"]
        stations=design["stations"]
    ax,ay,az=zip(*stations)
    boundary=[-.455,.782]
    xs=list(ax)+[X0+.12,X3-.18]
    if not low:
        for a,b in zip(ax,ax[1:]):
            xs.extend(np.linspace(a,b,1+math.ceil((b-a)/.13))[1:-1])
    rad=tyre+.056
    for center in (-base,base):
        xs+=[center+rad*cos(pi*j/(6 if low else 14)) for j in range(7 if low else 15)]
    xs=sorted(set(round(k,5) for k in xs))
    width_spline=PchipInterpolator(ax,ay)
    height_spline=PchipInterpolator(ax,az)
    def width(x):return w+float(width_spline(x))
    def top(x):return float(height_spline(x))+zadd
    def arch(x):
        d=abs(abs(x)-base)
        if d>rad+.0001:return floor
        return tyre+sqrt(max(0,rad*rad-d*d))
    def section(x,s):
        y=width(x);z=top(x);lo=arch(x)
        # Keep the shoulder over the tyre even on the coupe.
        z=max(z,lo+.053)
        shoulder=max(z,lo+.087)
        rise=shoulder-lo
        ridge=.032*math.exp(-((abs(x)-base)/.375)**2)
        return np.array([(x,s*(y-.069),lo),(x,s*(y-.01),lo+min(.028,rise*.14)),
            (x,s*(y-.019),lo+rise*.38),(x,s*(y+.001),lo+rise*.73),
            (x,s*(y+.006),shoulder-min(.041,rise*.18)),(x,s*(y-.021),shoulder+.005),
            (x,s*(y-.094),shoulder+.035+ridge),(x,s*(y-.176),z+.05+ridge*.72),
            (x,s*.57,z+.051),(x,s*.294,z+.067),(x,0,z+.071)])
    for s in (-1,1):
        door=m if low else doors[s]
        for a,b in zip(xs,xs[1:]):
            block=door if boundary[0]<=a and b<=boundary[1] else m
            va=section(a,s);vb=section(b,s)
            for i,j in ([(1,4),(4,6),(6,10)] if low else zip(range(10),range(1,11))):
                if not low and a>=X0+.119 and b<=X3-.179 and i>=6:continue
                n=[0,s,0] if i<5 else [0,0,1]
                band='belt' if i<3 else 'flank' if i<7 else 'hood'
                (block if i<6 else m).face([va[i],vb[i],vb[j],va[j]],'deep' if i<1 else 'paint',n,band)
            if not low:
                block.face([(a,s*(width(a)-.07),arch(a)),(b,s*(width(b)-.07),arch(b)),
                        (b,s*(width(b)-.07),top(b)),(a,s*(width(a)-.07),top(a))],'black',[0,s,0])
        if not low:
            for wheelX in (-base,base):
                old=None
                for j in range(19):
                    theta=j*pi/18
                    x=wheelX+rad*cos(theta)
                    v=(x,s*(width(x)+.006),tyre+rad*sin(theta))
                    if old:m.beam(old,v,.043 if suv else .028,.031,'rubber' if suv else 'deep')
                    old=v
                m.box((wheelX,s*(w-.285),tyre),(.789,.075,.495),'shadow')
                # Liner follows the wheel arch, including the side returns at the sills.
                for j in range(22):
                    def u(k,y):
                        a=k*pi/22
                        return (wheelX+(rad-.006)*cos(a),s*y,tyre+(rad-.006)*sin(a))
                    m.face([u(j,w+.008),u(j,w-.27),u(j+1,w-.27),u(j+1,w+.008)],
                           'rubber',[0,0,-1],'liner')
                for k in (-1,1):
                    m.box((wheelX+k*rad,s*(w-.176),(tyre+floor)*.5),(.031,.252,tyre-floor),'rubber')
            m.box((0,s*(w-.028),floor+.021),(1.96,.081,.115),'piano')
            m.box((0,s*(w+.011),floor+.022),(1.89,.032,.027),'chrome')
            for x in boundary:
                m.beam((x,s*(width(x)+.007),floor+.11),(x,s*(width(x)+.006),top(x)-.047),.009,.01,'piano')
            for x,obj in [(-.308,door),(-1.14,m)]:
                if x<-.45 and coupe:continue
                obj.box((x,s*(width(x)+.009),top(x)-.124),(.162,.022,.032),'chrome' if not coupe else 'piano')
            if coupe:
                m.beam((-.68,s*(w-.004),.534),(-.93,s*(w-.004),.35),.025,.098,'black')
        # Panoramic screen, continuous roof rail and glazing split on the front door seams.
        roof=[(X0,.845,belt-.004),(X1,.713,height-.072),(-.34,.685,height-.032),
              (X2,.703,height-.058),(X3,.84,belt-.03)]
        if suv:roof[0]=(X0,.86,belt)
        if design:
            roof=[(x,v,height+off if off<0 else belt+off) for x,v,off in
                  zip([X0,X1,-.34,X2,X3],design["roof_width"],[.0,-.07,-.028,-.064,0.])]
        for j,((x0,y0,h0),(x1,y1,h1)) in enumerate(zip(roof,roof[1:])):
            mat='glass' if j in (0,3) else ('piano' if design and design['roof_black'] else 'paint')
            flip=[-1 if j==0 else 1,0,.5] if mat=='glass' else [0,0,1]
            r0=y0*w;r1=y1*w
            segments=1 if low else 6
            def screen(t,q):
                bow=(.047 if j==0 else -.087 if j==3 else 0)*(1-q*q)
                xx=(1-t)*x0+t*x1+bow*(t if j==0 else 1-t)
                yy=s*((1-t)*r0+t*r1)*q
                zz=(1-t)*h0+t*h1+.043*(1-q*q)+.013*sin(pi*t)*(1-q*q)
                return (xx,yy,zz)
            for step in range(1 if low else 3):
                t0,t1=(0,1) if low else (step/3,(step+1)/3)
                for k in range(segments):
                    a,b=k/segments,(k+1)/segments
                    m.face([screen(t0,a),screen(t1,a),screen(t1,b),screen(t0,b)],mat,flip,'roof'+mat)
            if not low:
                m.beam((x0,s*r0,h0),(x1,s*r1,h1),.066,.054,'piano' if design and design['roof_black'] else 'paint')
                if design:m.beam((x0,s*(r0+.029),h0-.01),(x1,s*(r1+.029),h1-.01),.013,.014,design['trim'])
        def roofside(x):
            return (x,s*float(np.interp(x,[k[0] for k in roof],[k[1] for k in roof]))*w,
                    float(np.interp(x,[k[0] for k in roof],[k[2] for k in roof]))-.018)
        def sidebase(x):return (x,s*(width(x)-.056),top(x)+.018)
        breaks=sorted([*boundary,*[k[0] for k in roof]])
        for a,b in zip(breaks,breaks[1:]):
            panel=door if a>=boundary[0] and b<=boundary[1] else m
            panel.face([sidebase(a),sidebase(b),roofside(b),roofside(a)],'glass',[0,s,0],'side')
            if not low:panel.beam(sidebase(a),sidebase(b),.038,.026,'piano' if coupe else 'rim')
        if low:continue
        for x in ([X1,-.48] if not suv else [X1,-1.32,-.48]):
            m.beam(sidebase(x),roofside(x),.095,.079,'piano')
        if suv and not design:
            m.beam((-1.74,s*.59,height-.008),(.135,s*.59,height+.006),.083,.071,'slate')
        door.beam((.593,s*(w-.071),belt+.024),(.628,s*(w+.073),belt+.101),.062,.038,'black')
        door.box((.625,s*(w+.097),belt+.122),(.179,.223,.09),'piano')
        door.box((.607,s*(w+.097),belt+.162),(.168,.218,.048),'paint')
        door.box((.529,s*(w+.097),belt+.125),(.007,.186,.076),'sky')
    m.box((0,0,floor+.04),(2*length-.34,w*1.28,.095),'shadow')
    # Front and rear aero, lighting and number plates.
    for s in (-1,1):
        x=front if s>0 else end
        y=width(x);z=top(x)
        for j in (-1,1):
            edges=section(x,j)
            m.face([(x,0,floor),*edges], 'paint',[s,0,0])
        m.box((x+.007*s,0,floor+.043),(.085,y*2+.036,.151),'piano')
        if low:continue
        m.box((x+.054*s,0,floor+.073),(.012,y*1.43,.026),'slate')
        m.box((x+.062*s,0,floor-.019),(.105,y*2+.031,.03),'black')
        zPlate=.562+zadd if s<0 else max(floor+.197,.399+.5*zadd)
        if design:zPlate=design['plates'][int(s>0)]
        m.box((x+(.016 if s<0 else .064)*s,0,zPlate),(.038,.546,.151),'black')
        xx=x+(.04 if s<0 else .087)*s if not design else x+.101*s
        m.face([(xx,s*y1,zPlate+z1) for y1,z1 in ((.254,-.065),(-.254,-.065),(-.254,.065),(.254,.065))],'plate',[s,0,0])
    if design:
        design['detail'](m,doors,shape,low,length,w,floor,belt,base,tyre,width,top,design)
    backZ=.764+zadd
    if not design:m.box((end-.018,0,backZ),(.05,1.56,.155),'piano')
    if not design:m.box((end-.046,0,backZ+.021),(.018,1.55,.026),'brake')
    for s in (() if design else (-1,1)):
        m.box((end-.047,.592*s,backZ-.017),(.019,.373,.019),'brake')
        if not low:
            last=(end-.034,s*.756,backZ+.021)
            for dx in (0,.046,.083,.14,.235,.313):
                point=(end+dx,s*(width(end+dx)+.012),backZ+.026+dx*.25)
                m.beam(last,point,.037,.041,'brake');last=point
        m.box((front+.01,s*.554,.627+zadd),(.035,.348,.098),'glass')
        m.box((front+.032,s*.559,.657+zadd),(.021,.317,.02),'drl')
        if low:continue
        m.box((end-.044,s*.7,floor+.17),(.021,.176,.033),'reflector')
        m.box((end-.049,.62*s,backZ-.054),(.011,.23,.016),'reflector')
        m.box((end-.05,.399*s,backZ-.054),(.01,.128,.015),'white')
        m.beam((front+.013,s*.695,.657+zadd),(front-.087,s*(w-.05),.682+zadd),.042,.033,'drl')
        m.beam((front-.087,s*(w-.05),.682+zadd),(front-.299,s*w,.720+zadd),.029,.027,'drl')
        m.box((front+.031,s*.508,.597+zadd),(.019,.217,.014),'drl')
        m.box((front+.041,s*.704,.635+zadd),(.017,.014,.049),'drl')
        m.box((front+.041,s*.388,.625+zadd),(.022,.016,.071),'amber')
        m.beam((front-.34,s*width(front-.34),.72+zadd),(front-.397,s*(width(front-.397)+.005),.736+zadd),.025,.029,'amber')
        for i in range(3):
            m.box((front+.029,s*(.453+i*.078),.632+zadd),(.023,.052,.03),'beam')
        m.tube((end-.042,s*.585,floor+.075),(-1,0,0),.081,.078,.135,'rim',20,True)
        m.tube((end-.113,s*.585,floor+.075),(-1,0,0),.061,.061,.009,'black',20,True)
        m.box((front+.023,s*.565,.364+zadd*.61),(.048,.246,.151),'black')
        for xx,direction in ((front,-1),(end,1)):
            pt=(xx-direction*.019,s*(width(xx)-.01),floor+.045)
            for dx in (.0,.025,.068,.149,.247,.31):
                x0=xx+dx*direction
                other=(x0,s*(width(x0)+.003),floor+.045)
                m.beam(pt,other,.058,.081,'piano');pt=other
        if coupe:
            # Vents and raised hood creases follow the actual bonnet surface.
            for k in range(5):
                a=1.157+.065*k
                m.beam((a,s*.475,top(a)+.062),(a+.05,s*.297,top(a+.05)+.071),.034,.008,'piano')
            for a,b in zip(xs,xs[1:]):
                if a>=1.04 and b<=front-.061:
                    m.beam((a,s*.57,top(a)+.051),(b,s*.57,top(b)+.051),.012,.005,'deep')
            # Tapered side intake with a narrow satin surround.
            neck=[(-.929,.644),(-.562,.601),(-.768,.308),(-.937,.257)]
            def sidepoint(x,z):return (x,s*(width(x)+.01),z)
            pts=[sidepoint(x,z) for x,z in neck]
            m.face(pts,'piano',[0,s,0])
            for a,b in zip(pts,pts[1:]+pts[:1]):m.beam(a,b,.013,.014,'deep')
            for k in range(4):
                m.beam(sidepoint(-.9,.368+k*.062),sidepoint(-.797+k*.038,.39+k*.064),.02,.015,'slate')
        for k in range(3):m.box((front+.05,s*.565,.318+zadd*.61+k*.047),(.02,.216,.014),'slate')
        if coupe:
            m.box((end+.056,s*.513,backZ+.203),(.144,.048,.185),'piano')
    if coupe and not design:
        m.box((end+.025,0,backZ+.296),(.193,1.883,.048),'piano')
        m.box((end-.051,0,backZ+.311),(.066,1.877,.027),'paint')
    if not low and not design:
        m.box((front+.009,0,.526+zadd),(.032,.723,.246),'black')
        m.box((front+.03,0,.657+zadd),(.023,.763,.014),'chrome')
        for side in (-1,1):
            m.beam((front+.033,side*.38,.663+zadd),(front+.033,side*.353,.387+zadd),.022,.026,'chrome')
        for i in range(14):m.box((front+.029,(i-6.5)*.047,.528+zadd),(.012,.016,.197),'slate')
        for x,z,s in [(front+.045,.567+zadd,1),(end-.064,backZ,-1)]:
            for side in (-1,1):
                m.beam((x,side*.065,z+.027),(x,0,z-.024),.017,.018,'rim')
        for j in range(-2,3):m.box((end-.064,j*.177,floor+.018),(.127,.027,.094),'rubber')
    if not low:
        # Cabin visible when either of the front doors is open.
        for s in (-1,1):
            m.box((.023,s*.392,seated-.119),(.403,.415,.122),'seat')
            m.box((-.159,s*.392,seated+.19),(.099,.441,.529),'seat')
            m.box((-.196,s*.392,seated+.531),(.122,.261,.159),'seat')
            m.box((-.206,s*.392,seated+.595),(.119,.246,.052),'piano')
        if design:
            m.box((.517,0,belt-.108),(.043,.51,.27),'piano')
            m.box((.491,0,belt-.11),(.012,.463,.191),'display')
            m.box((.502,0,belt-.266),(.029,1.516,.014),design['trim'])
        m.box((.744,0,belt-.117),(.376,1.64,.293),'piano')
        m.box((.557,0,belt-.139),(.019,1.52,.088),'slate')
        m.box((.558,-.395,belt-.031),(.11,.404,.128),'black')
        m.box((-.921,0,belt-.35),(.741,1.61,.52),'rubber')
        m.box((-.21,0,floor+.044),(1.58,1.72,.077),'black')
        m.box((.122,0,seated-.036),(.859,.214,.148),'piano')
        m.box((.212,0,seated+.052),(.385,.142,.039),'slate')
        for carDoor,s in zip((doors[-1],doors[1]),(-1,1)):
            carDoor.box((.12,s*(w-.107),floor+.32),(1.21,.064,.52),'slate')
            carDoor.box((.0,s*(w-.184),floor+.301),(.66,.098,.064),'piano')
            carDoor.box((.173,s*(w-.168),floor+.44),(.23,.066,.032),'chrome')
        # Steering wheel rim, hub and spokes.
        cx=scale*.438;cz=seated+scale*.535
        def rim(a):return (cx-sin(a)*scale*.064,-.403+cos(a)*scale*.195,cz+sin(a)*scale*.183)
        for i in range(24):m.beam(rim(i*tau/24),rim((i+1)*tau/24),.026,.032,'rubber')
        hub=(cx,-.403,cz)
        m.beam(hub,(.59,-.403,cz-.08),.064,.064,'piano')
        for i in [0,pi,1.5*pi]:m.beam(rim(i),hub,.024,.034,'chrome')
        m.box(hub,(.067,.128,.101),'piano')
    if taxi:
        m.box((-.11,0,height+.093),(.223,.664,.185),'yellow')
        for s in (-1,1):
            m.face([(-.11+s*.114,s*y,height+z) for y,z in ((.29,.028),(-.29,.028),(-.29,.166),(.29,.166))],'taxi',[s,0,0])
    if low:
        wh=wheel(True)
        wh.pos=np.array(wh.pos)*tyre
        for x in (-base,base):
            for s in (-1,1):
                m.merge(wh,(x,s*(w-.082),tyre),s<0)
    return m,doors[-1],doors[1]

def main():
    out=File(WORK/'new_fleet.td')
    out.write(b'TDF2')
    for im in maps():pack_image(out,im)
    meshes={}
    for i in range(4):
        body,left,right=build(i)
        for key,obj in zip(('Body','Left','Right'),(body,left,right)):
            meshes[f'SM_Road_{i}_{key}']=obj
        meshes[f'SM_Road_{i}_Far']=build(i,True)[0]
    meshes['SM_Road_Tyre']=wheel()
    out.put('I',len(meshes))
    temp={}
    for name,m in meshes.items():
        p,n,uv,idx=m.data()
        out.name(name)
        glass=np.asarray(m.glass,dtype=np.int32)
        assert len(glass)==len(idx)
        if name.endswith('_Far'):glass[:]=0
        order=np.argsort(glass,kind='stable')
        temp[name+'_glass']=glass
        indexed_mesh(out,p,n,uv,idx[order])
        out.put('I',3*int(glass.sum()))
        print(name,len(p),'vertices,',len(idx),'triangles')
        for k,a in zip(('p','n','u','i'),(p,n,uv,idx)):temp[name+'_'+k]=a
    np.savez(WORK/'vehicles.npz',**temp)
    out.close()
    (WORK/'new_fleet.td').replace(DESKTOP/'Fleet.td')
if __name__=='__main__':main()
