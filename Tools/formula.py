"""Original Tideline open-wheel cars. Metres, positive X towards the nose.

The driver, helmet, halo and wishbones are part of each body. Both axles'
slicks are instanced separately so they steer and turn with the drivetrain.
"""
from vehicles import Mesh, unit, maps, File, RAW, WORK, DESKTOP, pack_image, indexed_mesh
from PIL import ImageDraw, ImageFont
import math
from math import pi, tau, sin, cos
import numpy as np

OUT=RAW/'Formula'
OUT.mkdir(exist_ok=True)
NUMBERS=('07','22','41')

def atlas():
    color,mask,emit=maps(False)
    for layer,fill in ((color,'#0d121b'),(mask,(0,92,35)),(emit,(0,0,0))):
        ImageDraw.Draw(layer).rectangle((0,384,1023,511),fill)
    pen=ImageDraw.Draw(color)
    def word(x,y,s,px,shade='#f7fbff'):
        font=ImageFont.truetype('/usr/share/fonts/truetype/noto/NotoSansDisplay-Black.ttf',px)
        pen.text((x,y),s,fill=shade,anchor='mm',font=font,stroke_width=1,stroke_fill=shade)
    word(245,438,'T I D E L I N E',80)
    for i,no in enumerate(NUMBERS):word(560+i*128,436,no,98)
    word(945,441,'GP',78,'#fff046')
    for im,name in zip((color,mask,emit),('BC','ORM','E')):
        im.save(OUT/('T_Formula_'+name+'.png'))
    return color,mask,emit

class Shape(Mesh):
    def mark(self,c,x,z,w,h,symbol=-1):
        vec=np.array(x)*w*.5
        up=np.array(z)*h*.5
        self.face([c-vec-up,c+vec-up,c+vec+up,c-vec+up],'black',np.cross(up,vec))
        l,r=((4,488) if symbol<0 else (499+symbol*128,620+symbol*128))
        self.uv[-4:]=[(l/1024,.986),(r/1024,.986),(r/1024,.756),(l/1024,.756)]
    def rod(self,a,b,r,mat,steps=9):
        a,b=np.array(a,float),np.array(b,float)
        self.tube((a+b)/2,unit(b-a),r,r,float(np.linalg.norm(b-a))+.01,mat,steps,True)
    def profile(self,rows,mat,n=18,exponent=.68):
        # Smooth rings with separate seams for each material and shape.
        rings=[]
        for x,y,z,w,h in rows:
            def s(v):return math.copysign(abs(v)**exponent,v)
            rings.append(np.array([(x,y+w*s(cos(tau*i/n)),z+h*s(sin(tau*i/n))) for i in range(n)]))
        band=('section',len(self.pos))
        for a,b in zip(rings,rings[1:]):
            mid=(a.mean(axis=0)+b.mean(axis=0))*.5
            for i in range(n):
                pts=[a[i-1],b[i-1],b[i],a[i]]
                self.face(pts,mat,np.mean(pts,axis=0)-mid,band)
        self.face(list(rings[0]),mat,(-1,0,0))
        self.face(list(rings[-1]),mat,(1,0,0))
    def blade(self,pts,width,mat):
        # Side elevation of an aerofoil, extruded across its span.
        a=[np.array([x,-width/2,z]) for x,z in pts]
        b=[p+[0,width,0] for p in a]
        self.face(a,mat,(0,-1,0));self.face(b,mat,(0,1,0))
        mean=np.mean(a+b,axis=0)
        for i in range(len(a)):
            edge=[a[i-1],a[i],b[i],b[i-1]]
            self.face(edge,mat,np.mean(edge,axis=0)-mean)
    def ellipsoid(self,c,r,mat):
        x,y,z=c;rx,ry,rz=r
        self.profile([(x+rx*sin(t),y,z,ry*cos(t),rz*cos(t)) for t in np.linspace(-1.544,1.544,15)],mat,24,1)

def slick(rear):
    m=Shape()
    w=.197 if rear else .154
    def ring(a,b,r,s,mat,cap=False):
        m.tube((0,(a+b)/2,0),(0,1,0),r,s,b-a,mat,48,cap)
    # Rounded shoulders, tyre bead, compound ring, ventilated disc and centre nut.
    ring(-w,-w+.021,.33,.358,'tyre',True)
    ring(-w+.021,w-.021,.358,.358,'rubber')
    ring(w-.021,w,.358,.334,'tyre')
    ring(w,w+.003,.334,.32,'black')
    ring(w+.003,w+.004,.32,.307,'yellow')
    ring(w+.004,w+.006,.307,.247,'tyre')
    ring(w+.006,w+.004,.247,.235,'rim')
    ring(w+.004,w+.002,.235,.209,'slate')
    ring(w-.04,w+.002,.197,.209,'piano')
    ring(w-.052,w-.044,.196,.196,'disc',True)
    ring(w-.044,w+.01,.088,.093,'piano',True)
    for i in range(16):
        a=i*tau/16
        m.beam((.074*cos(a),w,.074*sin(a)),(.213*cos(a+.133),w-.003,.213*sin(a+.133)),.023,.025,'black')
        if i%4==0:
            m.box((.286*cos(a),w+.007,.286*sin(a)),(.012,.005,.056),'white',
                  (np.array([cos(a),0,sin(a)]),np.array([0,1,0]),np.array([-sin(a),0,cos(a)])))
    ring(w+.01,w+.02,.063,.06,'gold',True)
    ring(w+.02,w+.024,.043,.036,'black',True)
    return m

def body(k,far=False):
    m=Shape()
    n=8 if far else 24
    wingZ=(.862,1.01,.96)[k]
    intake=(.69,.777,.73)[k]
    # Ground-effect floor, monocoque, slender nose and cockpit rim.
    m.profile([(-2.19,0,.122,.38,.065),(-1.31,0,.094,.583,.063),(-1.24,0,.094,.87,.042),
               (.66,0,.099,.887,.047),(.84,0,.112,.4,.053),(1.66,0,.123,.169,.032)],'black',8,.35)
    m.profile([(-2.08,0,.287,.16,.14),(-1.26,0,.379,.237,.204),(-.73,0,.42,.342,.318),
               (.04,0,.411,.36,.32),(.66,0,.395,.32,.286),(1.47,0,.366,.235,.199),
               (2.14,0,.293,.137,.136),(2.656,0,.211,.095,.083),(2.72,0,.2,.057,.043)],'paint',n)
    m.profile([(-.95,0,.664,.219,.133),(-.46,0,.724,.306,.137),(.04,0,.708,.282,.069),
               (.41,0,.65,.15,.052)],'black',n)
    # High engine cover with a narrow dorsal fin and roll intake.
    m.profile([(-1.977,0,.478,.096,.062),(-1.42,0,.63,.146,.201),(-.94,0,.739,.19,.286),
               (-.69,0,.824,.171,.293),(-.539,0,.901,.168,.219),(-.486,0,1,.144,.124)],'paint',n)
    m.tube((-.477,0,1.01),(1,0,0),.119,.119,.018,'black',16,True)
    m.blade([(-1.805,.574),(-1.76,.812),(-.701,1.119),(-.78,.702)],.014,'piano')
    m.blade([(-1.734,.812),(-.704,1.125),(-.714,1.09),(-1.701,.78)],.02,'white')
    m.profile([(-2.152,0,.229,.25,.163),(-1.552,0,.322,.274,.169),(-1.15,0,.312,.405,.164)],'piano',12)
    for side in (-1,1):
        def pt(x,y,z):return (x,side*y,z)
        # Tapered sidepods with black intake, stripe and sponsorship panel.
        m.profile([pt(-1.53,.323,.303)+(.085,.105),pt(-1.175,.439,.306)+(.263,.172),
                   pt(-.654,.491,.382)+(.312,.226),pt(.065,.524,.444)+(intake-.409,.208),
                   pt(.45,.523,.434)+(.296,.169),pt(.551,.501,.469)+(.276,.121)],'paint',n)
        m.profile([pt(.525,.511,.463)+(.253,.102),pt(.573,.511,.471)+(.248,.095)],'black',12,.45)
        m.beam(pt(-1.277,.717,.316),pt(-.573,.842,.431),.026,.107,'piano')
        m.beam(pt(-.59,.848,.44),pt(.295,.873,.509),.022,.161,'piano')
        m.beam(pt(-.59,.854,.354),pt(.294,.881,.426),.018,.024,'white')
        m.beam(pt(-1.24,.863,.153),pt(.68,.876,.154),.037,.068,'paint')
        if not far:
            m.mark(np.array(pt(-.141,.884,.473)),[side,0,.079*side],[0,0,1],.795,.144)
            for i in range((3,5,4)[k]):
                m.beam(pt(-.725+.09*i,.405,.613+.01*i),pt(-.788+.088*i,.685,.577+.012*i),.032,.016,'black')
            m.beam(pt(.268,.267,.664),pt(.268,.539,.773),.022,.019,'slate')
            m.box(pt(.268,.553,.779),(.094,.132,.065),'paint')
            m.box(pt(.22,.553,.78),(.008,.107,.038),'glass')
            # Twin wishbones and diagonally mounted pushrods.
            for x in (1.695,-1.704):
                for z in (.208,.429):
                    for d in (-1,1):
                        m.rod(pt(x+d*.32,.137,z+.02),pt(x,.813,z),.022,'piano')
                m.rod(pt(x-.117,.199,.532),pt(x,.741,.15),.026,'slate')
            for j in range(6):
                m.beam(pt(-2.244,.047+j*.093,.089),pt(-1.904,.045+j*.089,.223),.023,.123,'black')
        for x in (1.695,-1.704):
            m.tube(pt(x,.409,.358),(0,1,0),.038,.038,.853,'slate',10)
        # Front wing with swept, stacked flaps and wheel deflectors.
        m.box(pt(2.433,.94,.181),(.588,.037,.236),'paint')
        m.beam(pt(2.113,.924,.229),pt(2.558,.937,.307),.043,.041,'black')
        for flap in range(1 if far else (2,4,3)[k]):
            m.beam(pt(2.504-.113*flap,.086,.129+flap*.041),
                   pt(2.421-.126*flap,.92,.112+flap*.067),.141,.031,'paint' if flap==1 else 'piano')
        m.beam(pt(2.718,.07,.073),pt(2.632,.942,.076),.161,.045,'white' if k==1 else 'piano')
        # Tall rear wing endplates and swan-neck supports.
        m.beam(pt(-1.84,.091,.425),pt(-2.107,.106,wingZ-.05),.054,.064,'piano')
        m.box(pt(-2.184,.612,wingZ-.118),(.505,.043,.412),'paint')
        m.box(pt(-2.227,.617,wingZ+.106),(.43,.04,.052),'black')
        m.beam(pt(-2.432,.638,wingZ-.3),pt(-1.998,.638,wingZ-.114),.009,.062,'white')
        if not far:
            m.mark(np.array(pt(-2.279,.64,wingZ-.018)),[side,0,0],[0,0,1],.202,.153,k)
    m.blade([(-2.429,wingZ-.014),(-2.538,wingZ+.147),(-2.485,wingZ+.166),(-2.398,wingZ+.034)],
            1.241,'black')
    m.blade([(-2.415,wingZ-.035),(-2.062,wingZ-.162),(-1.977,wingZ-.147),(-2.328,wingZ+.003)],1.212,'paint')
    m.box((-2.517,0,wingZ+.155),(.05,1.21,.017),'paint')
    if not far:
        m.mark(np.array([-2.499,0,wingZ+.065]),[0,1,0],[-.67,0,1],1.098,.143)
        m.mark(np.array([1.025,0,.645]),[0,-1,0],[-1,0,.15],.218,.234,k)
        m.mark(np.array([1.808,0,.507]),[0,-1,0],[-1,0,.323],.164,.17,3)
    # Cockpit with a helmeted pilot, HANS collar, visor and a split safety halo.
    m.ellipsoid((-.205,0,.817),(.18,.208,.126),'piano')
    m.ellipsoid((-.191,0,.934),(.162,.151,.177),'white')
    m.ellipsoid((-.125,0,.951),(.137,.156,.083),'glass')
    m.ellipsoid((-.211,0,1.023),(.144,.133,.094),'paint')
    if not far:
        for s in (-1,1):
            m.rod((-.22,.155*s,.827),(.077,.129*s,.815),.05,'black')
            m.rod((.077,.129*s,.815),(.173,.143*s,.856),.041,'paint')
            m.rod((-.487,.298*s,.766),(-.393,.328*s,.972),.033,'piano')
            m.rod((-.393,.328*s,.972),(.151,.266*s,.947),.031,'piano')
            m.rod((.151,.266*s,.947),(.35,0,.899),.029,'piano')
        m.rod((.35,0,.894),(.44,0,.631),.03,'piano')
        m.rod((.152,-.139,.832),(.152,.139,.832),.027,'black')
        # Contrasting nose centre stripe and markers for the marshal.
        for a,b in zip([(2.66,.303),(2.124,.443),(1.464,.573)],[(2.124,.443),(1.464,.573),(.39,.711)]):
            m.beam((a[0],0,a[1]),(b[0],0,b[1]),.035,.011,'white')
    m.box((-2.169,0,.299),(.044,.148,.174),'black')
    for z in (.246,.297,.348):m.box((-2.196,0,z),(.011,.126,.025),'brake')
    m.tube((-2.096,0,.5),(1,0,0),.077,.093,.211,'brushed',16,True)
    m.tube((-2.208,0,.5),(1,0,0),.068,.068,.015,'black',16,True)
    return m

def main():
    pack=File(WORK/'formula.td')
    pack.write(b'TDF2')
    for layer in atlas():pack_image(pack,layer)
    bank={}
    for k in range(3):
        for low in (False,True):
            bank['SM_Formula_'+str(k)+('_Far' if low else '_Body')]=body(k,low)
    bank['SM_Formula_Front']=slick(False)
    bank['SM_Formula_Rear']=slick(True)
    pack.put('I',len(bank))
    buffers={}
    for name,mesh in bank.items():
        p,n,uv,idx=mesh.data()
        assert np.isfinite(p).all() and np.isfinite(n).all() and len(idx)>0
        assert np.all(np.linalg.norm(n,axis=1)>.98)
        for key,item in zip(('p','n','u','i'),(p,n,uv,idx)):buffers[name+'_'+key]=item
        buffers[name+'_glass']=np.zeros(len(idx),dtype=np.int32)
        pack.name(name)
        indexed_mesh(pack,p,n,uv,idx)
        pack.put('I',0)
        print(name,len(p),'vertices',len(idx),'triangles',flush=True)
    np.savez(WORK/'formula.npz',**buffers)
    pack.close()
    (WORK/'formula.td').replace(DESKTOP/'Formula.td')
if __name__=='__main__':main()
