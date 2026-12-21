"""The Water Garden. The original pavilion, accessible ramps and collision
stay in place. The weirs follow the lip and width of each of its ten basins."""
import math
import random
import numpy as np
from maryah_mesh import Piece, TAU, X, Y, Z, unit, finish

BRASS = finish('b88b53', .25, .86)
DRAIN = finish('233232', .42, .77)
SILVER = finish('a5afb0', .22, .92)
LAMP = finish('ffe0ae', .27, .23, glow=.92)
JET = finish('9bd1e0', .12)


def weir():
    """Continuous sheet. Use the narrow lower trough on the first step only."""
    m = Piece()
    lip = finish('87bfcb', .17)
    # The top has to clear the stone lip by 10mm, then peel away from it.
    curve = [(.081,.005),(.032,.026),(-.034,.018),(-.09,-.038),(-.124,-.106),
             (-.151,-.19),(-.166,-.25),(-.18,-.307),(-.24,-.294),(-.36,-.305)]
    for j in range(10):
        x = j * 1.84
        z = j * .307
        w = 18.91-j*.695
        # x and z in this mesh are relative to the first lip, in metres.
        if j == 0:
            m.box((-.28,0,-.414),(.59,2*w+.26,.185),DRAIN)
            m.box((-.557,0,-.335),(.078,2*w+.26,.066),SILVER)
            m.box((-.506,0,-.348),(.016,2*w,.045),LAMP)
            m.panel((-.31,0,-.311),.44*X,2*w*Y,lip,'Curtain',uv=((0,1),(0,.86),(2*w,.86),(2*w,1)))
            for s in (-1,1):
                m.box((-.26,s*(w+.062),-.337),(.48,.098,.08),SILVER)
        vertex, normals, st, faces = [], [], [], []
        for i,(dist,h) in enumerate(curve):
            a, b = curve[max(0,i-1)], curve[min(len(curve)-1,i+1)]
            delta = np.subtract(b,a)
            n = unit(np.array([delta[1],0,-delta[0]]))
            for y in (-w,w):
                vertex.append([x+dist,y,z+h])
                normals.append(n)
                st.append([y,i/(len(curve)-1)])
            if i:
                k = i*2
                faces.extend([(k-2,k-1,k+1),(k-2,k+1,k)])
        m.geom(vertex,normals,st,[lip]*len(st),faces,'Curtain')
    return m


def nozzle(m, near):
    """Chrome, recessed light and small diffuser on the bed of each pool."""
    p = np.zeros(3)
    sides = 16 if near else 8
    m.turn(p,[(.128,-.042),(.121,.007),(.097,.018)],DRAIN,sides)
    m.turn(p,[(.093,.013),(.089,.022)],LAMP,sides)
    m.turn(p,[(.066,.016),(.059,.032),(.045,.054)],BRASS,sides)


def spout(height, reach, near, seed):
    """A round jet accelerates under gravity after leaving its nozzle.
    UV0 measures flight time as a fraction of the arc and polar angle."""
    m = Piece()
    nozzle(m,near)
    rng = random.Random(seed)
    count, sides = (20, 7) if near else (11, 4)
    duration = 2*math.sqrt(2*height/9.81)
    vertex, normals, st, faces, colors = [], [], [], [], []
    for k,t in enumerate(np.linspace(0,1,count+1)):
        p = np.array([reach*t,0.,.048*(1-t)-.024*t+height*4*t*(1.-t)])
        v = np.array([reach,0.,height*(4.-8.*t)-.072])/duration
        w = unit(np.cross(unit(v),Y))
        r = .028*math.sqrt(4.4/np.linalg.norm(v))*(1.+.8*max(0,t-.56))
        for j in range(sides+1):
            bearing = j*TAU/sides
            n = math.cos(bearing)*Y+math.sin(bearing)*w
            vertex.append(p+n*r*rng.uniform(.9,1.12))
            normals.append(n)
            st.append((t,j/sides))
            colors.append(JET)
            if j and k:
                a = len(vertex)-1
                b = a-sides-1
                faces.extend([(b-1,a-1,a),(b-1,b,a)])
    m.geom(vertex,normals,st,colors,faces,'Jet')
    # The landing ring is broken up by the same flow noise as the jets.
    for i in range(14 if near else 7):
        d = i*TAU/(14 if near else 7)
        v = np.array([math.cos(d),math.sin(d),0])
        side = np.cross(v,Z)
        a = np.array([reach,0,-.008])+v*rng.uniform(.03,.107)
        m.quad(a-side*.053,a+side*.053,a+v*.033+Z*rng.uniform(.039,.143)+side*.02,
               a+v*.09+Z*.048-side*.019,JET,'Jet',
               uv=((1.,.2),(.99,.3),(.86,.34),(.90,.4)))
    if near:
        for i in range(32):
            splash(m,rng,np.array([reach,0,.0]))
    return m


def splash(m,rng,center):
    # A drop is a little stretched bipyramid. Its vertices share one phase
    # and one take-off velocity. The trajectory is evaluated in the shaders.
    a = rng.uniform(0,TAU)
    direction = np.array([math.cos(a),math.sin(a),0])
    p = center + direction*rng.uniform(.031,.12)
    uv = (rng.random(),rng.uniform(.29,.94))
    r = rng.uniform(.004,.013)
    vectors = (X,Y,-X,-Y,Z,-Z)
    points = [p+v*r*(1.92 if j>3 else 1) for j,v in enumerate(vectors)]
    faces = [(i,(i+1)%4,k) for i in range(4) for k in (4,5)]
    m.geom(points,vectors,[uv]*6,[JET]*6,faces,'Spray')


def garden_water(site):
    site.register('Cascade',weir(),301,shadow=False)
    site.place('Cascade',(-43.82,0,2.892))
    for i, (h,reach) in enumerate(((.72,1.04),(1.31,1.09),(1.88,3.26))):
        name = ('Spring','Fountain','Arc')[i]
        site.register(name,spout(h,reach,True,i+52),115,spout(h,reach,False,i+52),38,shadow=False)
    for s in (-1,1):
        for j in (0,3,6,8):
            # Leave a quiet line of sight to the glazed pavilion and its doors.
            x,z = -43.82+j*1.84, 2.892+j*.307
            for k in range(5):
                y = (5.21+(2.51-.113*j)*k)*s
                site.place('Spring' if k%2==0 else 'Fountain',(x+1.45,y,z),math.pi)
        for x in (-38.2,-35.4,-32.6,-29.8):
            for y,sign in ((26.3,1),(35.8,-1)):
                site.place('Arc',(x,s*y,2.57),s*sign*math.pi/2)
