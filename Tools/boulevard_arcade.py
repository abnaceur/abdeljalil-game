"""Shop windows and skybridge on the west face of The Galleria."""
import math
import random

import numpy as np

from boulevard_mesh import Block, X, Y, Z, FLOOR, TAU, finish, tint, rgb
from boulevard_signs import SHOPS, uv

BRASS = finish('ca9550',.33,.78,.022)
BRONZE = finish('825336',.4,.69)
DARK = finish('2c2927',.39,.65)
TRIM = finish('5d5141',.34,.71)
GOLD = finish('f6c779',.26,.81,.07)
IVORY = finish('fff1da',.4,.02,.08)
STRIP = finish('ffcf85',.27,.14,2.25)
SILL = finish('53493e',.55,.23)
TEAK = finish('efe5d7',.48,.02,.15)
OAK = finish('ad8d70',.55,.02,.06)
GLASS = finish('64818b',.12,.48)
PITCH = 10.32558
LINE = 32.814
FRONT = 161.06

def sign(b,idx,p,horizontal,vertical,light=.22):
    # UVs run top to bottom. The front is the side that reads left to right.
    b.panel(p,horizontal,-vertical,finish('ffffff',.47,.08,light),'Signs',uv=uv(idx))

def arch(b,y,width,top,shade,rim):
    """An arched niche with a brass reveal and a narrow illuminated bevel."""
    r = width*.5
    z0 = top-r
    path = [(y-r,10.63,-1.,0.)]
    for j in range(19):
        a = math.pi*(1-j/18)
        u,v = math.cos(a),math.sin(a)
        path.append((y+r*u,z0+r*v,u,v))
    path.append((y+r,10.63,1.,0.))
    def edge(i,s,depth):
        cy,height,n,h = path[i]
        return np.array([depth,cy+n*s,height+h*s])
    for i in range(len(path)-1):
        for d0,d1,x0,x1,style in ((0,.055,162.42,162.48,rim),(.055,.086,162.48,162.61,TRIM),
                                    (.086,.106,162.61,162.62,STRIP)):
            b.quad(edge(i,d0,x0),edge(i,d1,x1),edge(i+1,d1,x1),edge(i+1,d0,x0),style)
        a,bottom = edge(i,0,162.43),edge(i+1,0,162.43)
        b.quad(a,bottom,bottom+X*.226,a+X*.226,BRONZE)
    b.panel((162.66,y,12.85),width*Y,-Z*4.45,shade)
    # Flush facing outside the arch, retaining a deeper centre.
    for j in range(1,len(path)-2):
        a,c = edge(j,.107,162.58),edge(j+1,.107,162.58)
        b.quad(a,c,np.array([a[0],c[1],15.20]),np.array([a[0],a[1],15.20]),OAK,'Walnut')

def lantern(b,y,z,r):
    x = 161.82
    b.tube((x,y,z),(x,y,15.23),.014,BRONZE,5)
    b.turn((x,y,z),[(r*.87,-.19),(r,-.15),(r*.82,.063),(r*.13,.26)],BRASS,14)
    b.turn((x,y,z),[(r*.51,-.234),(r*.89,-.192)],finish('ffe0a3',.43,.05,2.8),12)

def still_life(b,x,y,z,style,rng):
    # All pieces are actual volumes. The camera can see the shelves and the
    # sides of the objects through neighbouring panes at a grazing angle.
    if style=='ceramics':
        for dy,h,r,col in [(-.45,.51,.20,'a34329'),(-.10,1.17,.24,'f3ebdb'),(.39,.77,.235,'28504e')]:
            base = np.array([x+rng.uniform(-.11,.11),y+dy,z])
            scale = rng.uniform(.75,1.17)
            h *= scale
            mat = finish(col,.34,.07,.32)
            b.turn(base,[(.57*r,0),(r,h*.23),(.93*r,h*.61),(.36*r,h*.81),(.29*r,h),(.40*r,h*1.02)],mat,16)
            b.turn(base,[(.405*r,h*1.02),(.421*r,h*1.044)],GOLD,16)
            b.turn(base,[(r*.31,h*1.044),(r*.31,h*1.05)],DARK,12)
    elif style=='scent':
        for j in range(5):
            h = rng.uniform(.18,.38)
            r = rng.uniform(.074,.109)
            p = (x,y+(j-2)*.282,z)
            col = rng.choice(['9f511a','444336','6d3024','352623','d99548'])
            b.turn(p,[(r*.85,0),(r,.03),(r,h*.86),(.56*r,h)],finish(col,.19,.31,.35),8)
            b.turn(p,[(r*.56,h),(.74*r,h+.017),(.74*r,h+.088)],GOLD,8)
            b.panel((x-r-.003,p[1],z+.5*h),Y*.109,-Z*.116,IVORY)
    elif style=='leather':
        for dy,base in [(-.36,z),(.35,z)]:
            y0 = y+dy
            mat = finish(rng.choice(['aa5631','723524','552a23','263736','e7c292']),.56,.05,.26)
            h = rng.uniform(.23,.33)
            b.turn((x,y0,base),[(.096,0),(.122,.031),(.099,h*.86),(.084,h)],mat,12,squash=2.13)
            for side in (-1,1):
                b.tube((x,y0+side*.104,base+h-.01),(x,y0+side*.079,base+h+.132),.014,mat,6)
            b.tube((x,y0-.079,base+h+.132),(x,y0+.079,base+h+.132),.014,mat,6)
            b.box((x-.11,y0,base+.7*h),(.029,.094,.036),GOLD)
    else:
        # A cast bronze orbital piece with a ceramic core.
        for j in range(2):
            r = .54-.151*j
            mat = BRASS if j==0 else IVORY
            for i in range(24):
                def pt(k):
                    a = TAU*k/24
                    return [x+(.11 if j else -.18)*math.cos(a),y+r*math.cos(a),z+.61+r*math.sin(a)]
                b.tube(pt(i),pt(i+1),.035,mat,5,caps=False)
        b.tube((x,y,z),(x,y,z+.7),.035,GOLD,8)
        b.turn((x,y,z+.64),[(.035,-.18),(.13,-.124),(.18,0),(.13,.124),(.035,.18)],IVORY,12)

def shop(b: Block,idx):
    name,arabic,style,base,ink = SHOPS[idx]
    y = LINE+(idx+.5)*PITCH
    b.start('Arcade',y)
    rng = random.Random(802+17*idx)
    warm = style in ('scent','ceramics')
    backing = finish(base,.65,.06,.135)
    ac = BRASS if warm else TRIM
    # Recessed presentation wall with a continuous threshold and soffit.
    b.box((161.94,y,10.363),(1.76,PITCH,.435),SILL,'Stone',2.6)
    b.box((161.97,y,10.579),(1.76,PITCH,.075),IVORY,'Stone',2.2)
    b.box((161.8,y,15.25),(1.79,PITCH,.18),OAK,'Walnut',2.2)
    b.box((161.58,y,15.925),(1.37,PITCH,1.184),backing)
    b.box((160.85,y,15.90),(.14,7.79,1.03),ac)
    sign(b,idx,(160.769,y,15.901),Y*7.66,Z*.95,.55 if warm else .39)
    b.box((161.18,y,16.53),(1.48,PITCH,.11),DARK)
    b.box((160.43,y,16.538),(.045,PITCH-.064,.04),STRIP)
    b.box((160.945,y,15.29),(.11,PITCH,.108),ac)
    b.box((161.17,y,15.153),(.066,9.49,.044),STRIP)
    if not warm:
        b.box((160.61,y,15.18),(1.02,9.43,.17),backing)
        b.box((160.09,y,15.156),(.036,9.47,.058),BRASS)
    # Window fronts, handles and the narrower paired centre panes.
    b.panel((162.796,y,12.90),Y*10.22,-Z*4.61,backing)
    for side in (-1,1):
        b.box((161.89,y+side*4.893,13.35),(1.79,.531,6.40),tint(IVORY,.85) if warm else OAK,
              'Stone' if warm else 'Walnut',2.7)
        b.box((160.967,y+side*4.717,13.36),(.084,.102,6.38),ac)
        b.box((160.98,y+side*4.624,13.14),(.046,.041,5.91),STRIP)
        for u in (1.04,2.96,4.592):
            b.box((161.084,y+side*u,12.85),(.118,.061,4.59),ac)
        b.box((161.056,y+side*.086,12.85),(.105,.053,4.59),TRIM)
        b.box((161.001,y+side*.192,11.8),(.071,.038,1.11),GOLD)
        b.box((161.62,y+side*2.78,10.714),(.84,3.439,.185),OAK,'Walnut')
        b.box((161.17,y+side*2.78,10.735),(.06,3.43,.021),STRIP)
    for lo,hi in [(-4.56,-2.98),(-2.94,-1.06),(-1.04,-.08),(.08,1.04),(1.06,2.94),(2.98,4.56)]:
        b.panel((161.109,y+(lo+hi)*.5,12.883),Y*(hi-lo),-Z*4.593,GLASS,'Glazing')
    b.box((161.036,y,14.46),(.12,9.20,.069),ac)
    b.box((161.036,y,10.626),(.12,9.20,.08),ac)
    b.box((161.063,y,10.245),(.103,9.3,.064),DARK)
    # View through the centre door to a wood screen with a gold inlay.
    b.panel((162.61,y,12.846),Y*2.60,-Z*4.62,TEAK,'Walnut',2.)
    for k in range(-6,7):
        b.box((162.54,y+k*.159,12.88),(.10,.059,4.51),tint(OAK,.79))
    b.box((162.46,y,12.32),(.08,1.64,.026),BRASS)
    for j,side in enumerate((-1,1)):
        yc = y+2.82*side
        if warm:
            arch(b,yc,2.76,14.718,finish('f2c697' if style=='ceramics' else 'bd8661',.86,0,.38),ac)
            for h in (-1,1):
                b.box((162.61,yc+h*1.63,12.884),(.062,.32,4.62),OAK,'Walnut',2.15)
        else:
            b.panel((162.677,yc,12.848),Y*3.57,-Z*4.64,IVORY if j else TEAK,'Stone' if j else 'Walnut',2.3)
            for n in range(7):
                b.box((162.56,yc+side*(1.56-n*.129),12.87),(.137,.062,4.599),ac)
            for k in range(3):
                b.box((162.513,yc-side*(1.24-.108*k),12.806),(.082,.018,4.37),STRIP)
        z = 11.43+.26*((idx+j)%3)
        if style in ('leather','scent'):
            b.box((161.926,yc,11.109),(.96,2.46,.614),TEAK,'Walnut',1.65)
            b.box((161.926,yc,11.434),(.98,2.49,.058),BRASS)
            for level in range(3):
                hz = 11.463+level*.805
                if level:
                    b.box((161.978,yc,hz-.033),(.886,2.347,.066),OAK,'Walnut',1.47)
                    b.box((161.532,yc,hz-.061),(.046,2.338,.029),STRIP)
            for sy in (-1.,1.):
                b.box((162.209,yc+sy*1.072,12.095),(.074,.035,2.71),ac)
        else:
            b.turn((161.95,yc,10.796),[(.474,0),(.416,.078),(.393,z-10.89),(.478,z-10.81)],IVORY,18,squash=1.63)
            b.turn((161.95,yc,z-.017),[(.479,0),(.479,.041)],BRASS,18,squash=1.63)
        b.start('Detail',y)
        if style in ('leather','scent'):
            for level in range(3):
                still_life(b,161.88,yc,11.468+level*.805,style,rng)
        else:
            still_life(b,161.95,yc,z+.027,style,rng)
        lantern(b,yc,14.37+(.13 if j else 0),.252 if warm else .18)
        if idx%3==0:
            for sy in (-.753,.753):
                lantern(b,yc+sy,14.08,.163)
        b.start('Arcade',y)

def skybridge(b):
    """A screened soffit, sign, brass ribs and pools of light at the crossing."""
    b.start('Arcade',148)
    b.box((139,148,17.887),(46.64,12.97,.135),DARK)
    for k in range(36):
        y = 141.736 + k*.358
        b.box((139,y,17.81),(46.1,.224,.112),TEAK if k%3 else OAK,'Walnut',2.5)
    for x in (118.4,124.1,127.98,135.99,144.02,150.7,158.8):
        b.box((x,148,17.74),(.354,12.76,.193),TRIM)
        b.box((x,148,17.639),(.068,12.36,.029),STRIP)
    for x in (121,130,133.5,138.5,142.,147.89,154):
        for y in (143.,146.54,149.46,153.):
            b.turn((x,y,17.73),[(.163,-.066),(.219,.022)],TRIM,14)
            b.turn((x,y,17.73),[(.098,-.085),(.132,-.067)],finish('ffdb94',.37,.03,3.63),14)
    for s in (-1,1):
        y = 148+s*6.53
        b.box((139,y,18.041),(46.46,.406,.79),DARK)
        b.box((139,y+s*.221,17.98),(46.46,.055,.357),BRONZE)
        b.box((139,y+s*.223,18.27),(46.46,.062,.05),STRIP)
        b.box((139,y+s*.231,17.687),(46.46,.063,.077),GOLD)
        for k in range(97):
            x = 116.4+.467*k
            z = 18.39+.41*(1+math.sin((x-131.5)*.411))
            b.box((x,y,z),(.088,.27,2*(z-18.37)),BRASS)
        b.box((136,y+s*.366,18.766),(16.63,.368,1.795),BRASS)
        b.box((136,y+s*.569,18.766),(16.47,.085,1.645),DARK)
        sign(b,26,(136,y+s*.62,18.766),X*(14.85*s),Z*1.554,.485)
        for dx in (-7.77,7.77):
            for k in range(3):
                b.box((136+dx+(k-1)*.136,y+s*.651,18.755),(.068,.098,.96-.265*abs(k-1)),GOLD)

def garage(b):
    """Screen the blank parking structure, keeping every element off the traffic lanes."""
    for k in range(30):
        y = 130.61+(k+.5)*3.02
        b.start('Arcade',y)
        lower = 16.65 if 187<y<207.5 else 10.18
        z = (23.48+lower)/2
        height = 23.48-lower
        b.box((117.19,y,z),(.135,3.024,height),DARK)
        for hh in (10.34,13.38,16.79,20.2,23.37):
            if hh<lower:continue
            b.box((117.33,y,hh),(.257,3.02,.276),SILL,'Stone',2.2)
            b.box((117.323,y,hh+.191),(.162,2.914,.037),finish('fac085',.31,.35,.29))
        for n in range(7):
            t = n / 7. + k
            # Alternating blade angle, as if a wave ran down the facade.
            a = .28+.49*math.sin(t*.653)+.11*math.sin(t*2.15)
            d = np.array([math.cos(a),math.sin(a),0])
            p = np.array([117.491, y+.427*(n-3),z])
            b.box(p,(.54,.095,height),tint(BRONZE if k%4 else BRASS,.79+.18*math.sin(t)),axes=(d,np.cross(Z,d),Z))
            b.box(p+d*.282,(.033,.108,height),tint(BRASS,.92+.08*math.cos(t*1.51)),axes=(d,np.cross(Z,d),Z))
        if not (187<y<207.5):
            b.box((117.776,y,10.49),(.168,3.021,.68),TRIM,'Stone',2.26)
            b.box((117.893,y,10.812),(.126,3.021,.036),BRASS)
    b.start('Arcade',197)
    # Rolling grilles with housings below the existing bilingual parking sign.
    for y in (193.55,200.45):
        b.panel((118.86,y,12.535),-Y*6.77,-Z*4.79,finish('1c2224',.62,.44))
        for k in range(40):
            z = 10.265+.117*k
            b.box((118.895,y,z),(.058,6.71,.065),finish('52564e',.42,.52))
        b.box((119.069,y,15.045),(.50,6.85,.405),DARK)
        b.box((119.34,y,14.924),(.047,6.55,.05),STRIP)
        b.box((118.958,y,13.061),(.056,5.954,.792),BRASS)
        sign(b,25,(118.997,y,13.061),-Y*5.90,Z*.738,.32)
        for dx in (-1.65,1.65):
            b.box((118.953,y+dx,10.356),(.048,2.91,.117),BRONZE)
    for y in (190.1,197.,203.9):
        b.box((118.985,y,12.712),(.375,.404,5.104),TRIM,'Stone',2.64)
        b.box((119.198,y,12.696),(.054,.083,5.052),BRASS)
    b.box((118.913,197,15.289),(1.608,16.192,.261),DARK)

def gantry(b):
    # The backs of the road signs face the approach to the parking garage.
    b.start('Arcade',189)
    for x in (126.91,145.09):
        b.turn((x,189,10.141),[(.342,.018),(.342,.149),(.318,.185),(.294,.709),(.25,.815)],TRIM,16)
        b.turn((x,189,10.141),[(.32,.315),(.317,.385)],BRASS,16)
        b.turn((x,189,10.141),[(.306,.61),(.302,.657)],STRIP,16)
    for x in (132.1,139.9):
        b.box((x,189.287,17.181),(6.342,.085,1.715),TRIM)
        for k in range(7):
            b.box((x+(k-3)*.94,189.364,17.174),(.046,.105,1.594),BRONZE)
        for z in (16.537,17.816):
            b.box((x,189.456,z),(6.30,.143,.082),BRASS)
