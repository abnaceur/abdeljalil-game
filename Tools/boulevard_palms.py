"""13 palms at their existing tree pits, with individually curved fronds."""
import math
import random

import numpy as np

from boulevard_mesh import X, Z, TAU, finish, unit, tint

def compass(a):
    return np.array((math.cos(a),math.sin(a),0.))

def blade(b,p,q,r,styles):
    n=unit(np.cross(q-p,r-p))
    b.geom([p,q,r],[n]*3,[(0,0),(1,0),(0,1)],styles,[(2,1,0)])

def bark(b,base,height,scale,angle,rng):
    # Stagger the cut leaf bases. Light and shadow pick out the tilted lips.
    lean=compass(angle)*rng.uniform(.25,.54)
    def stem(t):
        return base+Z*height*t+lean*t*t
    levels=round(height/.184)
    sides=12
    for j in range(levels):
        t=j/levels
        radius=scale*(.209+.066*math.exp(-11*t)+.091*t**15)
        step=TAU/sides
        for k in range(sides):
            theta=step*(k+.5*j)+angle
            nxt=theta+step
            a=stem(t)+compass(theta)*radius
            c=stem(t)+compass(nxt)*radius
            point=stem(t+.51/levels)+compass((theta+nxt)*.5)*(radius+rng.uniform(.014,.038))
            foot=stem(t-1/levels)+compass((theta+nxt)*.5)*radius
            tip=stem(t+1/levels)+compass((theta+nxt)*.5)*radius
            color=finish(rng.choice(('856443','745238','645144','8a735b','6a5038','715c4a')),.91)
            bottom=tint(color,.56)
            top=tint(color,1.33)
            blade(b,foot,c,point,(bottom,color,top))
            blade(b,foot,point,a,(bottom,top,color))
            blade(b,a,point,tip,(color,top,bottom))
            blade(b,point,c,tip,(top,color,bottom))
    b.turn(stem(.992),[(.19,-.135),(.271,.123),(.148,.349)],finish('604935',.9),10)
    return stem(1.)

def date_frond(b,origin,i,scale,angle,rng):
    # Young spears stand up in the centre. Outer fronds bend below their
    # own weight, leaving a narrow fringe of ochre at the base of the crown.
    t=i/40.
    a=angle+2.39996*i+rng.uniform(-.13,.13)
    out=compass(a)
    side=compass(a+math.pi*.5)
    length=scale*(.86+2.86*math.sin(.19+t*2.14))*rng.uniform(.93,1.06)
    height=scale*(2.42-4.17*t+rng.uniform(-.21,.21))
    curve=scale*(.82+3.56*t)
    bend=rng.uniform(-.33,.33)
    near=origin+out*(.075+.105*t)+Z*(.232-.45*t)
    def point(f):
        return near+out*(length*f)+Z*((height+curve*(1-f))*f)+side*(bend*f*f)
    col=finish(rng.choice(('788457','95a564','828b56') if t<.15 else
                          ('597752','476249','768a56','6f8857','5b8452','687857') if t<.94 else
                          ('8f7b4b','93835b','786347')),.79)
    mid=finish('a6a260',.8)
    for j in range(6):
        a,c=point(j/6.),point((j+1)/6.)
        b.quad(a-side*(.037-j*.005),a+side*(.037-j*.005),
               c+side*(.032-j*.005),c-side*(.032-j*.005),mid)
    # Leaflets are tapered, swept forward and slightly folded out of plane.
    for j in range(25):
        f=(j+.75)/26
        span=scale*(.12+.47*math.sin(.325+f*2.74)**.69)*rng.uniform(.83,1.02)
        tangent=unit(point(f+.04)-point(f))
        across=unit(np.cross(tangent,side))
        for s in (-1,1):
            root=point(f+rng.uniform(-.007,.007))
            extent=span*rng.uniform(.88,1.14)
            ridge=side*(s*extent)+tangent*(.46+.44*f)*span+across*rng.uniform(.005,.21)
            tip=root+ridge-Z*(.108+.19*t)*extent
            knee=root+ridge*.57+Z*.021
            w=tangent*(.048-.015*f)
            leaf=tint(col,rng.uniform(.78,1.12)*(.88+.21*f))
            shadow=tint(leaf,.72)
            silver=tint(leaf,1.17)
            blade(b,root,knee-w,tip,(shadow,leaf,silver))
            blade(b,root,tip,knee+w,(shadow,silver,tint(leaf,.89)))

def fan_frond(b,origin,i,scale,angle,rng):
    angle=angle+2.39996*i+rng.uniform(-.1,.1)
    t=i/32.
    out=compass(angle)
    side=compass(angle+math.pi*.5)
    axis=unit(out*(.27+1.69*math.sin(t*2.3))+Z*(1.79-3.7*t))
    normal=unit(np.cross(axis,side))
    mid=finish('8c874e',.83)
    base=origin+out*.08+Z*(.16-.38*t)
    joint=base+axis*scale*rng.uniform(1.07,1.54)
    b.tube(base,joint,.028,mid,4,.013,False)
    green=rng.choice(('648154','74965a','5f8055','789a69','718445','4e7650') if t<.91 else ('a69266','957348'))
    col=finish(green,.8)
    for j in range(19):
        a,beta=(j/19-.5)*1.93,((j+1)/19-.5)*1.93
        def ray(v):
            return (axis*math.cos(v)+side*math.sin(v))*scale
        v0,v1=ray(a),ray(beta)
        l=joint+v0*.62
        r=joint+v1*.62
        ridge=joint+(v0+v1)*.422+normal*.07
        tip=joint+(v0+v1)*rng.uniform(.51,.69)-Z*rng.uniform(.06,.29)
        color=tint(col,rng.uniform(.89,1.13))
        shadow=tint(color,.66)
        bright=tint(color,1.21)
        blade(b,joint,l,ridge,(shadow,color,bright))
        blade(b,joint,ridge,r,(shadow,bright,shadow))
        blade(b,l,tip,ridge,(color,bright,bright))
        blade(b,ridge,tip,r,(bright,bright,shadow))

def palms(b,placements):
    rng=random.Random(178216)
    for kind,x,y,z,yaw,size in placements:
        b.start('Arcade',y)
        date=kind=='DatePalm'
        crown=bark(b,np.array([x,y,z]),(7.35 if date else 5.09)*size,size,yaw,rng)
        b.crown=crown
        for i in range(41 if date else 33):
            (date_frond if date else fan_frond)(b,crown,i,size,yaw,rng)
        b.crown=None
