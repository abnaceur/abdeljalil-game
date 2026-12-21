"""The three pitches sit between the original courts and running paths.
UV0 on the pitches and on the grass carries pitch-space coordinates, in m."""
import math
import random
import numpy as np

from maryah_mesh import Piece, X, Y, Z, TAU, compass, finish, tint, unit, retained
from maryah_furniture import O, BRASS, TRIM, NICKEL, IRON, BLACK, DARK, radius_bar
from maryah_letters import paint

PITCHES=((-73.,-354.), (45.,-354.), (51.,-479.))
WHITE=finish('eff0e6',.31,.29)
NET=finish('e0e3dc',.73)
POLE=finish('59686c',.4,.69)
PLASTIC=finish('e8eade',.26,.12)
FOCUS=finish('e3f2ff',.27,.01,3.36)
RED=finish('e6422c',.71)
NAVY=finish('0f303b',.72)


def goal(near):
    b=Piece()
    sides=16 if near else 7
    for s in (-1,1):
        p=Y*s*3.66
        b.tube(p-Z*.04,p+Z*2.49,.063,WHITE,sides)
        b.tube(p+Z*.032,p+2.066*X+Z*.032,.031,WHITE,8)
        b.tube(p+X*2.014,p+X*2.014+Z*.195,.043,TRIM,8)
        b.tube(p+Z*.027,p+X*1.7+Z*.46,.015,WHITE,6)
        # Curved side supports. Netting is fixed to these at both ends.
        pts=[p+X*dx+Z*h for dx,h in [(0,2.37),(.54,2.34),(.785,2.291),(.921,2.144),
                                    (1.051,1.881),(1.62,.591),(2.037,.054)]]
        radius_bar(b,pts,[.021]*len(pts),WHITE,6)
        if near:
            b.turn(p,[(.105,-.012),(.104,.021),(.076,.075)],NICKEL,16)
            for h in np.arange(.17,2.4,.2):
                b.tube(p+X*.063+Z*h,p+X*.084+Z*h,.012,TRIM,5)
    b.tube(-Y*3.681+Z*2.44,Y*3.681+Z*2.44,.066,WHITE,sides)
    b.tube(-Y*3.686+Z*.035+X*2.043,Y*3.686+Z*.035+X*2.043,.03,WHITE,8)

    # Tension falls off in the centre. Curves share knots at each crossing.
    def path(y,t):
        slack=max(0.,1.-(y/3.66)**2)
        d=math.sin(math.pi*t)
        dx=np.interp(t,[0,.19,.268,.355,.8,1],[.043,.745,.92,1.047,1.67,2.044])
        z=np.interp(t,[0,.19,.268,.355,.8,1],[2.443,2.29,2.13,1.88,.555,.038])
        sag=slack*d
        z-=sag*(.146+.018*math.cos(y*2.7))
        dx+=sag*(.144+.03*math.sin(4.216*y))
        return np.array([dx,y,z])
    steps,width=(26,54) if near else (14,32)
    radius=.0043 if near else .0074
    def thread(points):
        b.branch(np.asarray(points),[radius]*len(points),NET,3)
    for y in np.linspace(-3.65,3.65,width+1):
        thread([path(y,t) for t in np.linspace(0,1,steps+1)])
    for t in np.linspace(.0,1.,steps+1):
        thread([path(y,t) for y in np.linspace(-3.65,3.65,width//2+1)])
    for s in (-1,1):
        y=s*3.65
        for t in np.linspace(.265,.964,18 if near else 8):
            a=path(y,t)
            thread([a,np.array([a[0]*.42,y+s*.052,a[2]-.031]),np.array([.053,y,a[2]])])
        for d in np.linspace(.13,2.,14 if near else 7):
            t=np.interp(d,[.043,.745,.92,1.047,1.67,2.044],[0,.19,.268,.355,.8,1])
            a=path(y,t)
            thread([a,np.array([d,y+s*.052,a[2]*.45]),np.array([d,y,.036])])
    return b


def corner():
    b=Piece()
    b.turn(O,[(.038,-.01),(.044,.085),(.029,.165)],TRIM,10)
    b.tube(Z*.085,Z*1.585,.019,PLASTIC,8)
    b.turn(O,[(.028,1.57),(.034,1.595),(.019,1.618)],RED,9)
    for j in range(8):
        for k in range(3):
            def edge(n,u):
                t=n/8
                return np.array([.02+t*.553,.054*math.sin(t*7+u*.9)*t,
                                 1.566-u*.36-.085*t*t])
            u,v=k/3,(k+1)/3
            b.quad(edge(j,u),edge(j+1,u),edge(j+1,v),edge(j,v),RED if j<7 else WHITE,
                   'Pennant',uv=((j/8,u),((j+1)/8,u),((j+1)/8,v),(j/8,v)))
    return b


def flood(near):
    b=Piece()
    n=14 if near else 7
    b.turn(O,[(.23,-.167),(.25,.156),(.156,.303),(.09,14.138)],POLE,n)
    b.tube(-X*1.599+Z*13.675,X*1.599+Z*13.675,.088,IRON,n)
    # Each bank tilts down toward the pitch, with a reflector and screen.
    for k in (-1,0,1):
        b.tube(-X*1.652+Z*(13.75+.571*k),X*1.652+Z*(13.75+.571*k),.057,IRON,6)
        for j in range(5):
            tilt=.594-.133*k
            f=Y*math.cos(tilt)-Z*math.sin(tilt)
            h=unit(np.cross(X,f))
            p=X*(j-2)*.664+Y*.23+Z*(13.75+.571*k)
            b.box(p,(.608,.189,.493),BLACK,axes=(X,f,h))
            b.panel(p+f*.099,.536*X,-.421*h,FOCUS)
            if near:
                b.box(p+f*.079,(.586,.036,.454),NICKEL,axes=(X,f,h))
                for dx in (-.132,0,.132):
                    b.panel(p+f*.106+X*dx,X*.013,h*.429,POLE)
    if near:
        b.turn(O,[(.219,.225),(.216,.255)],TRIM,16)
        for s in (-1,1):
            b.tube(X*.237*s-Y*.21+Z*2.75,X*.237*s-Y*.21+Z*14.42,.019,POLE,6)
            b.tube(X*.237*s-Y*.21+Z*12.77,X*.237*s+Y*.08+Z*12.77,.043,POLE,7)
        for j in range(31):
            p=Z*(2.91+j*.348)-Y*.209
            b.tube(p-X*.236,p+X*.236,.016,POLE,5,caps=False)
        b.box(-Y*.117+Z*1.46,(.34,.339,.635),POLE)
        b.box(-Y*.297+Z*1.46,(.308,.03,.59),TRIM)
        b.box(X*.114-Y*.321+Z*1.46,(.022,.043,.112),NICKEL)
    return b


def fence():
    b=Piece()
    for j in range(17):
        p=Y*(j-8)*4.5
        b.tube(p-Z*.145,p+Z*4.74,.047,POLE,8)
        b.turn(p,[(.081,0),(.073,.106)],IRON,8)
        b.turn(p,[(.052,4.699),(.031,4.774)],NICKEL,8)
    for h in (.054,1.134,2.731,4.699):
        b.tube(-Y*36+Z*h,Y*36+Z*h,.03,POLE,6)
    b.panel(X*.015+Z*2.379,Y*72,Z*4.612,BLACK,'StadiumFence',repeat=.116)
    for j in range(16):
        p=Y*(j-7.5)*4.5-X*.086+Z*.517
        if abs(p[1])<4.51:continue
        b.box(p,(.071,4.37,.862),IRON)
        paint(b,(j+j//4)%4,p-X*.037,Y*4.33,Z*.814,.178)
        for side in (-1,1):
            b.box(p+Y*(side*2.182),(.09,.032,.878),NICKEL)
    return b


def surface():
    b=Piece()
    b.box(-Z*.081,(112,74,.147),finish('30482d',.87))
    b.panel(O,X*112,Y*74,finish('ffffff',.865),'Pitch',
            uv=((-56,-37),(56,-37),(56,37),(-56,37)))
    return b


def grass(seed):
    """One reusable tile of grass. A broad base shades the gaps at eye level."""
    rng=random.Random(seed)
    b=Piece()
    pts,normals,coords,styles,tri=[],[],[],[],[]
    for j in range(124):
        for i in range(124):
            x,y=[(k+rng.random())*(4/124)-2. for k in (i,j)]
            direction=rng.random()*TAU
            p=X*x+Y*y-Z*.002
            f=compass(direction)
            s=np.cross(Z,f)
            width=rng.uniform(.0017,.0045)
            h=rng.uniform(.016,.036)
            tip=p+f*rng.uniform(.002,.013)+s*rng.uniform(-.006,.006)+Z*h
            n=unit(Z*2.73+f)
            shade=finish(rng.choice(['4a6735','5c7438','58693c','577a41','567734','70884a']),.92)
            k=len(pts)
            pts.extend((p-s*width,p+s*width,tip))
            normals.extend((n,n,unit(n+.52*Z)))
            coords.extend(((0,0),(0,0),(1,1)))
            styles.extend((tint(shade,.72),tint(shade,.77),tint(shade,1.13)))
            tri.append((k,k+1,k+2))
    b.geom(pts,normals,coords,styles,tri,'Grass')
    return b


def active_park(site):
    def outside(name,tri,uv):
        center=tri.mean(1)
        keep=np.ones(len(tri),bool)
        for x,y in PITCHES:
            keep &= (abs(center[:,0]-x)>56.1)|(abs(center[:,1]-y)>37.88)
        return keep
    # The rest of this shared source mesh includes the dome, tennis and
    # basketball courts, fixtures and park signs. Keep their source shading.
    site.register('Courts',retained(site,'ActivePitches',outside),1480)
    site.replace('ActivePitches',['Courts'])
    site.register('Goal',goal(True),206,goal(False),44)
    site.register('Floodlight',flood(True),573,flood(False),74)
    site.register('Backstop',fence(),312,shadow=False)
    site.register('Football',surface(),1675,shadow=False)
    site.register('Flag',corner(),179,shadow=False)
    site.register('Grass',grass(93458),8.5,shadow=False)
    rng=random.Random(629721)
    for x,y in PITCHES:
        site.place('Football',(x,y,2.545))
        for sign in (-1,1):
            phi=0 if sign>0 else math.pi
            site.place('Goal',(x+52.5*sign,y,2.545),phi)
            site.place('Backstop',(x+55.84*sign,y,2.545),phi)
            for side in (-1,1):
                site.place('Flag',(x+sign*52.47,y+side*33.95,2.545),phi)
                for dx in (19,54):
                    site.place('Floodlight',(x+sign*dx,y+side*37.5,2.545),
                               0 if side<0 else math.pi)
        for i in range(28):
            for j in range(19):
                site.place('Grass',(x+(i-13.5)*4,y+(j-9)*(74/19),2.545),
                           rng.randrange(2)*math.pi,[1,74/76,1])
