"""Low planting along the median, stone tree surrounds and the boulevard banners."""
import random
import math

import numpy as np

from boulevard_mesh import X, Y, Z, FLOOR, START, END, TAU, finish, tint, unit
from boulevard_ground import TREES, LAMPS
from boulevard_arcade import BRASS, BRONZE, TRIM, DARK, IVORY, STRIP
from boulevard_signs import uv

def ray(angle):
    return np.array((math.cos(angle),math.sin(angle),0.))

def fan(b,p,rng,size,blades,reed=False):
    # Each blade has a dark root, a crease and a curved, lighter tip.
    base = rng.uniform(.90,1.21)
    col = finish(rng.choice(('8f9c61','9b994d','658353','769466','5b6842') if reed else
                            ('4c8057','678c68','739277','75905e','70804d')), .78)
    for j in range(blades):
        angle = j*2.4+rng.uniform(-.33,.33)
        d = ray(angle)
        w = ray(angle+math.pi*.5)*size*(.049 if reed else .085)
        t = j/blades
        shoulder = p+(d*(.12+.46*t)+Z*(.6-.11*t))*(size*base)
        tip = p+(d*(.14+t*.81)+Z*(1.28-.8*t))*(size*base)
        normal = unit(Z-d*(.45+t*.54))
        foot = tint(col,.3)
        light = tint(col,1.37)
        b.geom([p-w*.34,p+w*.34,shoulder+w,shoulder-w,tip], [normal]*5,
               [(0,0),(1,0),(1,.6),(0,.6),(.5,1)], [foot,foot,col,tint(col,.78),light],
               [(0,1,2),(0,2,3),(3,2,4)])

def shrub(b,p,rng,r,h,floral):
    dark = finish('1f361a',.83)
    red = finish(floral,.6,.03,.12)
    # Tufts inside the open canopy prevent the low poly soil showing through.
    b.turn(p,[(r*.19,-.04),(r*.54,h*.28),(.17*r,h*.62)],dark,7)
    for j in range(32):
        angle = j*2.4
        out = ray(angle)
        fu = rng.uniform(.15,.98)
        stem = p + out*r*fu*.93 + Z*h*(.09+.62*(1.-fu)+rng.uniform(-.15,.21))
        for k in range(3):
            f = rng.uniform(.8,1.13) if k==0 else rng.uniform(.48,.79)
            base = stem + out*(k*.048)+Z*(.085*k)
            tangent = ray(angle+(k-1)*.94)
            edge = ray(angle+(k-1)*.94+math.pi*.5)*r*.30*f
            span = (tangent*.6+Z*rng.uniform(-.12,.89))*r*f
            n = unit(np.cross(span,edge))
            hue = finish(rng.choice(('9fb4a1','95ab90','a6ba8d','779980','cac98c','97bea1')),.68)
            colors = [tint(hue,.63)]*2+[tint(hue,1.29)]*2
            b.quad(base-edge,base+edge,base+span+edge,base+span-edge,hue,'Leaves',
                   ((.203,.772),(.472,.772),(.472,.403),(.203,.403)),colors,-n)
        if j%7==0:
            top = stem+Z*.272+out*.084
            for k in range(5):
                a = ray(k*TAU/5)
                perp = ray(k*TAU/5+math.pi*.5)
                size = rng.uniform(.044,.064)
                b.quad(top,top+(a*.58-perp*.46+Z*.35)*size,top+(a+Z*.63)*size,
                       top+(a*.58+perp*.46+Z*.35)*size,tint(red,rng.uniform(.8,1.26)))
            b.panel(top+Z*.014,X*.036,Y*.036,finish('ffdc79',.6,.1,.18))

def bed(b,x,y,number,rng):
    b.start('Garden',y)
    base = np.array([x,y,10.566])
    soil = finish('37352b',.94)
    b.panel(base,X*2.578,Y*4.84,soil)
    for side in (-1,1):
        # Flat semicircular ends, matching the rounded noses of the planters.
        r = min(1.289, END-y-2.42-.01) if side>0 else 1.289
        p = base + Y*2.42*side
        for j in range(12):
            t0,t1 = math.pi*j/12, math.pi*(j+1)/12
            a,c = ray(t0)*side, ray(t1)*side
            b.geom([p,p+a*r,p+c*r],[Z]*3,[(0,0),(1,0),(0,1)],[soil]*3,[(2,1,0)])
        for j in range(12):
            angle = rng.uniform(.12,3.)
            at = p+ray(angle)*rng.uniform(.29,max(.41,r-.183))*side
            if at[1] < END-.4:fan(b,at,rng,.31,9)
    
    # The existing planters stay solid. Dress their faces with inset bands,
    # rounded returns and a downlight below the top lip.
    for side in (-1,1):
        b.box((x+1.45*side,y,10.36),(.039,4.81,.303),TRIM)
        b.box((x+1.475*side,y,10.43),(.04,4.805,.044),BRASS)
        b.box((x+1.478*side,y,10.264),(.036,4.79,.024),finish('ffca7d',.53,.09,.51))
        b.box((x+1.405*side,y,10.544),(.165,4.825,.09),IVORY,'Stone',1.96)
        for j in range(24):
            b.box((x+side*1.477,y+(j-11.5)*.193,10.356),(.02,.032,.16),BRONZE)
    flowers = ('d06647','e6bc81','af3e51','cb5866','f8eee2')
    for t in range(-5,6):
        for s in (-1,1):
            p = base+np.array([s*rng.uniform(.45,.82),t*.556+rng.uniform(-.1,.1),0.])
            if p[1]>END-.53:continue
            shrub(b,p,rng,rng.uniform(.37,.49),rng.uniform(.33,.69),flowers[(number+int(t>0))%5])
    for i in range(15):
        offset = rng.uniform(-2.92,2.92)
        p = base+Y*offset+X*((1 if i%2 else -1)*rng.uniform(.90,1.07))
        if p[1]<END-.58:
            fan(b,p,rng,rng.uniform(.25,.44),10)
    for s in (-1,1):
        for t in (-1,1):
            p = base+X*s*.42+Y*t*.273
            fan(b,p,rng,.64,11)
    # A narrow brass uplight on either side of the existing trunk.
    for s in (-1,1):
        pos = base+X*s*.39
        b.turn(pos,[(.138,0),(.116,.076)],BRONZE,12)
        b.turn(pos,[(.087,.077),(.082,.085)],STRIP,12)

def banner(b,x,y,i):
    # The banner is supported by two steel arms on an actual street light.
    b.start('Arcade',y)
    s = 1 if x>136 else -1
    for z in (13.72,16.95):
        b.tube((x,y,z),(x+1.34*s,y,z),.024,BRONZE,8)
        b.turn((x,y,z),[(.132,-.075),(.132,.075)],BRASS,10)
    # A small amount of slack across the fabric keeps the silhouette legible.
    for face in (1,-1):
        idx = 20 + (i//2 + (s>0))%3
        coords = uv(idx)
        def point(u,v):
            t = u if face*s>0 else 1-u
            return np.array([x+s*(.216+1.04*t),
                y+.008*face+.085*math.sin(v*math.pi)*math.sin(t*4+v*3+i),16.915-3.156*v])
        def st(u,v):
            return (coords[0][0]+u*(coords[1][0]-coords[0][0]), coords[0][1]+v*(coords[2][1]-coords[1][1]))
        for j in range(5):
            for k in range(8):
                a,c = j/5,(j+1)/5
                d,e = k/8,(k+1)/8
                b.quad(point(a,d),point(c,d),point(c,e),point(a,e),finish('fff8ea',.81,0,.079),
                       'Banners',[st(a,d),st(c,d),st(c,e),st(a,e)])
    # Cast base and service hatch on the original smooth metal pole.
    b.start('Detail',y)
    p = np.array([x,y,FLOOR])
    b.turn(p,[(.26,.001),(.26,.106),(.223,.137),(.22,.505),(.184,.577),(.126,.61)],DARK,14)
    b.turn(p,[(.224,.41),(.224,.448)],BRASS,14)
    b.turn(p,[(.134,.59),(.131,.845)],TRIM,14)
    b.turn(p,[(.127,1.6),(.127,1.687)],BRONZE,12)
    b.box((x-.215*s,y,10.405),(.022,.141,.204),TRIM)

def landscape(b):
    rng = random.Random(91825)
    for i,(_,x,y) in enumerate(TREES):bed(b,x,y,i,rng)
    for i,(x,y) in enumerate(LAMPS):
        if abs(y-148)>7:banner(b,x,y,i)
    for i in range(540):
        y = START+.64+i*.368
        b.start('Garden',y)
        for s in (-1,1):
            p = np.array([136+s*rng.uniform(.09,.235),y+rng.uniform(-.13,.13),10.226])
            fan(b,p,rng,rng.uniform(.119,.32),8,True)
    for j in range(39):
        y = START+2+j*5.08
        b.start('Garden',y)
        # A low planter light sits between tufts with a reflector on each side.
        b.box((136,y,10.285),(.46,.115,.135),BRONZE)
        if j%3!=1:
            for s in (-1,1):
                shrub(b,np.array([136.,y+s*.46,10.243]),rng,.278,.32,'cc867a')
        for side in (-1,1):
            b.panel((136+side*.232,y,10.298),Y*(.092*side),Z*.038,finish('ffcd8e',.32,.23,.53))
