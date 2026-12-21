"""Al Maryah tree nursery. Joined bark, branchlets, folded leaflets and two
view distances. Instance scale and bearing come from the user's original site."""
import math
import random
import numpy as np

from boulevard_palms import date_frond, fan_frond, blade
from maryah_mesh import Piece, X, Y, Z, TAU, compass, unit, tint, finish

ORIGIN = np.zeros(3)


def palm(date, seed, low):
    rng = random.Random(seed)
    b = Piece()
    a = rng.random()*TAU
    lean = compass(a)*rng.uniform(.23, .58)
    height = (7.23 if date else 5.03)*rng.uniform(.94, 1.05)
    width = .213 if date else .196
    brown = finish('ead2b8' if date else 'cdb9a6',.88)
    knots = [ORIGIN-Z*.08, Z*.12, Z*.77, Z*height*.44+lean*.16,
             Z*height*.77+lean*.53, Z*height*.966+lean*.92, Z*height+lean]
    radii = np.array([1.42,1.34,1.12,1.,.92,1.33,1.38])*width
    b.branch(knots,radii,brown,8 if low else 15,'Palm')
    crown = knots[-1]
    if not low:
        # A real lip and shadow line at every leaf scar along the bole.
        for k in range(int((height-.09)/.16)):
            h = k*.16+.14
            f = h/height
            z = h*Z+lean*f*f
            r = width*(1.+.30*math.exp(-5*h)+.28*f**11)
            if (date and k>3) or f>.67:
                for i in range(8):
                    angle = (i+.5*k)*TAU/8
                    out = compass(angle)
                    side = compass(angle+TAU*.25)
                    left, right = z+out*r-side*.083, z+out*r+side*.083
                    bevel = z+out*(r+rng.uniform(.04,.079))+Z*.035
                    c = finish(rng.choice(['795a3e','937153','8f765a','73583d','907e64']), .93)
                    under = tint(c, .52)
                    top = tint(c, 1.17)
                    blade(b, z-Z*.16+out*(r*.98),right,bevel,(under,c,c))
                    blade(b, z-Z*.16+out*(r*.98),bevel,left,(under,c,c))
                    blade(b, left,bevel,z+out*r+Z*.125,(top,c,under))
                    blade(b, bevel,right,z+out*r+Z*.125,(top,c,under))
            elif not k%2:
                b.turn(z,[(r,-.036),(r+.014,-.009),(r+.011,.021),(r,.036)],
                       finish('685744',.88),11,caps=False)
        for i in range(16):
            f = compass(i*2.3999)
            b.tube(crown+f*.16-Z*.48, crown+f*.445-Z*rng.uniform(.04,.21),
                   .061,finish('705132',.87),6,.037)
    b.crown = crown
    total = 41 if date else 33
    if not low:
        for j in range(total):
            (date_frond if date else fan_frond)(b,crown,j,1.,a,rng)
        if date:
            for j in range(6):
                out = compass(j*TAU/6)
                s = compass(j*TAU/6+TAU*.25)
                tip = crown+out*.63-Z*rng.uniform(.55,.91)
                for k in range(10):
                    end = tip+rng.uniform(-.105,.105)*s+out*rng.uniform(-.109,.095)+Z*rng.uniform(-.12,.08)
                    b.tube(crown+out*.22,end,.013,finish('9c7c3c'),3,.009,False)
                    b.tube(end,end-Z*rng.uniform(.125,.27),.046,
                           finish(rng.choice(['b87932','86432a','ca8a34'])),4,.022)
        return b
    for j in range(total-6):
        t = j/(total-6)
        angle = a+j*2.39996
        out, side = compass(angle), compass(angle+TAU*.25)
        color = finish(rng.choice(['597450','48664c','7a905c','668059','58764a']),.79)
        if date:
            length = (.86+2.86*math.sin(.19+t*2.14))*rng.uniform(.93,1.06)
            height = 2.42-4.17*t
            def spine(u):
                return crown+out*(.15+length*u)+Z*(.2-.39*t+(height+(.82+3.56*t)*(1-u))*u)
            for i in range(6):
                root = spine(i/6)
                tip = spine((i+1.5)/6)
                for sign in (-1,1):
                    frill = spine((i+1.05)/6)+side*sign*(.23+.28*math.sin(i*.59))-Z*.06
                    blade(b,root,frill,tip,(tint(color,.6),color,color))
        else:
            axis = unit(out*(.27+1.69*math.sin(t*2.3))+Z*(1.79-3.7*t))
            start = crown+axis*1.21
            b.quad(crown-side*.043,crown+side*.043,start+side*.019,start-side*.019,finish('88814e'))
            for i in range(7):
                p = (i/7-.5)*1.87
                def point(q):
                    return start+axis*math.cos(q)*1.19+side*math.sin(q)*1.19-Z*.13
                blade(b,start,point(p),point(p+.227),(tint(color,.79),color,tint(color,1.1)))
    return b


def sprig(b, origin, out, side, size, style, fern=False):
    if fern:
        # A single bipinnate leaf. The rachis runs horizontally in the scan.
        v = out*size
        a = side*size*.236
        b.quad(origin-a,origin+a,origin+v+a,origin+v-a,style,'Cluster',
               ((1.,.59),(1.,1.),(.24,1.),(.24,.59)),
               (tint(style,.68),tint(style,.7),style,style))
    else:
        b.card(origin,side*size*.75,out*size,'Sprig',style,(.014,.015,.872,.991))


def broadleaf(ghaf, seed, low):
    rng = random.Random(seed)
    b = Piece()
    tau = rng.random()*TAU
    height = (2.66 if ghaf else 1.85)*rng.uniform(.90,1.09)
    radius = (.285 if ghaf else .183)*rng.uniform(.96,1.09)
    width = 2.68 if ghaf else 1.48
    canopy = 3.55 if ghaf else 2.53
    knot = compass(tau)*radius
    base = knot*1.09+Z*height
    trunk = finish('dcd4c5' if ghaf else 'e1cfb6',.91)
    knots = [-Z*.048,Z*.12, Z*.47+knot*.32,Z*(height*.69)-knot*.36,base]
    b.branch(knots,np.array([1.61,1.31,1.,.88,.79])*radius,trunk,8 if low else 14,'Bark',1.14)
    if not low:
        for i in range(6):
            radial = compass(i*TAU/6)
            b.branch([knots[2],knots[1]+radial*radius,radial*radius*2.29-Z*.037],
                     [radius*.5,radius*.53,radius*.17],trunk,6,'Bark')
    count = 10 if ghaf else 9
    for i in range(count):
        bearing = tau+i*2.39996
        out, side = compass(bearing), compass(bearing+TAU*.25)
        h = (i+.5)/count
        displacement = width*(.42+.54*math.sin(.05+h*2.77))*rng.uniform(.83,1.08)
        if i<2:
            displacement *= .53
        outer = base+out*displacement+Z*(canopy*(1.-.675*h)+rng.uniform(-.29,.34))
        jog = side*rng.uniform(-.44,.45)
        elbow = base*.66+outer*.34+jog*.32+Z*.17
        joint = elbow*.52+outer*.48+jog*.65+Z*.065
        branch = tint(trunk,rng.uniform(.85,1.02))
        b.branch([base-Z*(.3*h),elbow,joint,outer],
                 np.array([.68,.48,.26,.068])*radius,branch,4 if low else 8,'Bark',.67)
        for k in range(4 if ghaf else 3):
            angle = k*2.39+bearing
            f, s = compass(angle), compass(angle+TAU*.25)
            spread = rng.uniform(.31,.8)*(1.35 if ghaf else 1.)
            point = outer+f*spread+Z*rng.uniform(-.49,.55)
            mid = (point+joint)*.5+side*rng.uniform(-.12,.18)+Z*.21
            if not low:
                b.branch([joint,mid,point],[.042,.026,.009],branch,5,'Bark',.58)
            count2 = (5 if ghaf else 4) if not low else 2
            for l in range(count2):
                heading = angle+l*2.3999
                v = compass(heading)
                wing = compass(heading+TAU*.25)
                stem = point+v*rng.uniform(.14,.42)+Z*rng.uniform(-.31,.35)
                if not low:
                    b.tube(point,stem,.012,finish('775f3d',.82),4,.004,False)
                tone = rng.choice(['ffefc0','e2efda','dfe6bf','e1ecda','fff4df'])
                brightness = (.69+.29*(1-h))*rng.uniform(.87,1.08)
                style = tint(finish(tone,.75,occlusion=.78+.2*(1-h)),brightness)
                sprays = 7 if not low else 4
                for j in range(sprays):
                    azimuth = heading+j*2.39996
                    radial = compass(azimuth)
                    tangent = compass(azimuth+TAU*.25)
                    vert = rng.uniform(-.44,.94) if j else 1.6
                    stemDir = unit(radial+Z*vert)
                    lateral = unit(tangent+np.cross(stemDir,tangent)*rng.uniform(-1.32,1.14))
                    length = (.85 if ghaf else .6)*rng.uniform(.71,1.22)*(1.64 if low else 1.)
                    fern = ghaf and j%3!=0
                    sprig(b, stem*.92+point*.08-stemDir*.088,stemDir,lateral,length,style,fern)
    return b


def trees(library):
    for tree, maker, seed in (('DatePalm',palm,3165),('FanPalm',palm,8721),
                               ('Ghaf',broadleaf,4975),('Olive',broadleaf,7054)):
        print('Growing',tree,flush=True)
        kinds = []
        for k in range(2):
            name = tree+str(k)
            args = (tree in ('DatePalm','Ghaf'),seed+k)
            library.register(name, maker(*args, False), 392., maker(*args, True),
                             78. if tree in ('DatePalm','FanPalm') else 64.)
            kinds.append(name)
        library.replace(tree,kinds)
