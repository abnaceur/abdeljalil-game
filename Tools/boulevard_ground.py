"""Surface wear, service covers, pavers and light pools on the Galleria block."""
import json
import random
import math

import numpy as np

from boulevard_mesh import Block, X, Y, Z, START, END, FLOOR, BAYS, TAU, RAW, finish, rgb, tint

def fixtures():
    # Read actual placements, including the odd gaps by the bridge and garage.
    city = json.loads((RAW/'Islands/World.json').read_text())
    for item in city['placements']:
        x,y,z = np.array(item['position']) * .01
        if 119 < x < 155 and START < y < END and 10 < z < 11:
            yield item['asset'][6:], x, y, z, math.radians(item['yaw']), float(item['scale'][0])

PLACED = list(fixtures())
PALMS = [p for p in PLACED if p[0] in ('DatePalm','FanPalm')]
FIXTURES = [p[:4] for p in PLACED]
TREES = [(k,x,y) for k,x,y,_ in FIXTURES if k in ('DatePalm','FanPalm','Ghaf')]
LAMPS = [(x,y) for k,x,y,_ in FIXTURES if k=='RoadLantern']
BENCHES = [(x,y) for k,x,y,_ in FIXTURES if k=='Bench']
DIRECTORIES = [(122.8,151.78),(151.08,190.86)]
RACK = (150.94,162.18)

def field(b, x, y, height, scale, mat, tint_color):
    # Bake a coarse occlusion and illumination field at the vertices. Fine
    # texture and surface normals still respond to moving lamps and sunlight.
    u,v = np.meshgrid(x,y)
    u,v = u.ravel(),v.ravel()
    f = np.arange(u.size).reshape(len(y),len(x))[:-1,:-1].ravel()
    across = len(x)
    faces = np.vstack((np.column_stack((f+across+1,f+1,f)),np.column_stack((f+across,f+across+1,f))))
    attrs = np.tile(finish(tint_color),(len(u),1))
    sky = 1. - .48 * np.exp(-((v-148.)/9.)**4)
    spill = np.zeros_like(u)
    for lx,ly in LAMPS:
        spill += .78 * np.exp(-((u-lx+math.copysign(3,lx-136))**2 + (v-ly)**2)/27.)
        sky *= 1. - .55*np.exp(-((u-lx)**2 + (v-ly)**2)/.33)
    spill += .31*np.exp(-((v-148.)/6.)**4)
    wash = .96 + .023*np.sin(v*1.5+u*.5) + .025*np.sin((v+u)*.62)*np.cos(1.2*u)
    if mat in ('Asphalt','Repairs'):
        curb = np.minimum(8.1-np.abs(u-136), np.abs(u-136)-.60)
        sky *= 1.-.62*np.exp(-curb*4.6)
        # The tyres polish and darken two wandering tracks in each lane.
        lane = np.abs(np.abs(np.abs(u-136.)-4.24)-1.77+.085*np.sin(v*.165+u*.47))
        polished = np.exp(-((lane-.84)/.255)**2)
        patchy = np.sin(.177*v+.36*u)*np.sin(.73*u+.032*v)
        wash = wash * (.96-.119*polished+.068*patchy-.048*np.exp(-lane**2/.18))
        wash += .074*np.exp(-((curb-.17)/.14)**2)
        attrs[:,4] = .82 - .098*polished + .07*patchy
    else:
        for _,tx,ty in TREES:
            d = np.hypot(u-tx, np.maximum(0,np.abs(v-ty)-2.4))
            sky *= 1.-.64*np.exp(-np.maximum(0,d-1.34)*2.75)
            sky *= 1.-.20*np.exp(-(d**2)/15.)
            spill += .28*np.exp(-((d-1.32)/.36)**2)
        for bx,by in BENCHES:
            sky *= 1.-.48*np.exp(-((u-bx)**2/.32+(v-by)**4/2.4))
            sky *= 1.-.79*np.exp(-((u-bx)**2/.19+(v-by+1.98)**2/.382))
        for bx,by in DIRECTORIES:
            sky *= 1.-.8*np.exp(-((u-bx)**2/.372+(v-by)**2/.164))
            spill += .29*np.exp(-((u-bx)**2+(v-by)**2)/2.49)
        sky *= 1.-.48*np.exp(-((u-RACK[0])**2/.21+(v-RACK[1])**2/.92))
        sky *= 1.-.54*np.exp(-np.maximum(0,161.-u)*.64)
        sky *= 1.-.42*np.exp(-np.maximum(0,u-117.)*.86)*np.exp(-((v-176)/45)**10)
        spill += .67*np.exp(-((u-161.3)/3.5)**2)*(.8+.18*np.cos((v-187.7)*.61))
        attrs[:,4] = .62+.06*np.cos(.36*v)
    attrs[:,:3] *= wash[:,None]
    attrs[:,6:8] = np.column_stack((sky, spill))
    xyz = np.column_stack((u,v,np.full_like(u,height)))
    # Keep UVs close to zero for half precision texture coordinates in UE.
    uv = (xyz[:,:2] - np.round(xyz[:,:2].mean(0) / scale)*scale) / scale
    b.geom(xyz,np.tile(Z,(len(u),1)),uv,attrs,faces,mat)

def manhole(b,x,y):
    b.start('Detail',y)
    p = np.array([x,y,10.007])
    iron = finish('494341',.67,.62)
    top = finish('766d61',.5,.66)
    black = finish('221f1d',.83)
    b.turn(p,[(.40,0),(.395,.005),(.356,.006)],iron,40)
    b.turn(p,[(.353,.006),(.352,.008)],black,40)
    b.turn(p,[(.333,.008),(.328,.011)],top,40)
    b.turn(p,[(.302,.011),(.3,.012)],iron,36)
    for n in range(26):
        t = TAU*n/26
        a = np.array([math.cos(t),math.sin(t),0])
        b.panel(p+a*.265+Z*.013,a*.051,np.cross(Z,a)*.02,black)
    for n in range(-6,7):
        t = n*.032
        width = math.sqrt(.222**2-t*t)
        b.panel(p+X*t+Z*.013,X*.014,Y*(width*2),top)
    b.turn(p,[(.095,.013),(.09,.015)],black,20)
    b.turn(p,[(.079,.015),(.075,.016)],top,20)

def drain(b,x,y):
    b.start('Detail',y)
    b.panel((x,y,10.013),X*.223,Y*.83,finish('373835',.42,.55))
    b.panel((x,y,10.015),X*.192,Y*.773,finish('181918',.72))
    for n in range(-8,9):
        b.panel((x,y+n*.043,10.018),X*.20,Y*.015,finish('696764',.41,.71))
    b.panel((x,y,10.019),X*.017,Y*.785,finish('88837d',.4,.71))

def ground(b: Block):
    rng = random.Random(1622)
    for tile in range(BAYS):
        y0 = START+40*tile
        b.start('Deck',y0)
        for s in (-1,1):
            # One road surface, split at asphalt resurfacing cuts and expansion
            # joints. All are below the existing paint, GPS arrows and skid marks.
            xx = np.sort(136+s*np.linspace(.599,8.102,50))
            cut = [0,5.55,15.85,32.,40.]
            for j,(a,z) in enumerate(zip(cut,cut[1:])):
                centre=y0+(a+z)/2
                aged = (164<centre<204 or 45<centre<61) if s>0 else (107<centre<151 or 181<centre<189)
                field(b,xx,np.linspace(y0+a,y0+z,int((z-a)*1.6)+1),10.006,
                      5.4 if aged else 3.85, 'Repairs' if aged else 'Asphalt', 'bfc0c1' if aged else 'fffdf9')
            # Continuous warm paving with a darker band and narrow drain.
            for a,z,style in ((8.10,8.66,'bbb9ba'), (8.66,9.68,'9b9790'), (9.68,16.82,'fffefa'),
                                (16.82,17.20,'b2aba1'),(17.20,20.5 if s<0 else 26.16,'fcfaf5')):
                if s<0 and z>17.2 and (y0<109 or y0>=229):continue
                field(b,np.sort(136+s*np.linspace(a,z,1+math.ceil((z-a)/.35))),
                      np.linspace(y0,y0+40,125),10.147,2.84,'Paving',style)
            for dx,width,col in [(8.38,.5,'bfbab0'),(9.67,.07,'61564c'),(16.82,.12,'cbaa76')]:
                b.panel((136+s*dx,y0+20,10.151),X*width,Y*40,finish(col,.63,.1),'Paving',2.84)
            # Recessed runoff channels and separated curb stones on both sides.
            x = 136+s*8.099
            b.panel((x-s*.009,y0+20,10.078),s*Y*40,-Z*.142,finish('bab6b0',.7),'Paving',2.66)
            b.panel((x-s*.106,y0+20,10.008),X*.21,Y*40,finish('757171',.88),'Paving',2.75)
            for i in range(32):
                y = y0+1.25*i+.625
                shade = rng.uniform(.86,1.)
                b.panel((x+s*.149,y,10.155),X*.31,Y*1.238,tint(finish('fffdfa',.61),shade),'Paving',2.63)
                b.panel((x-s*.013,y,10.080),s*Y*1.236,-Z*.147,tint(finish('e6e3dd',.73),shade),'Paving',2.63)
                b.panel((136+s*.525,y,10.164),X*.161,Y*1.226,tint(finish('fffcf2',.6),shade),'Paving',2.24)
                b.panel((136+s*.605,y,10.084),s*Y*1.225,Z*.156,tint(finish('eeebde',.62),shade),'Paving',2.24)
            for offset in (9.58,9.62):
                b.panel((136+s*offset,y0+20,10.155),X*.017,Y*40,finish('383a37',.8,.35))
            for i in (0,1):
                drain(b,x-s*.12,y0+3+20*i+rng.uniform(-1,1))
            b.start('Deck',y0)
            for y in np.arange(y0+2.,y0+40.,5.):
                b.panel((136+s*12.45,y,10.149),X*8.0,Y*.023,finish('524f49',.63))
            # Match the old lane survey to within a millimetre. The aggregate
            # shows through the paint and the older lines remain at distance.
            for lane,width,paint in ((.865,.181,'ffcf5e'),(7.74,.151,'f6f3ec')):
                for k in range(10):
                    y=y0+2+4*k
                    style=tint(finish(paint,.69,pool=.096),rng.uniform(.94,1.))
                    b.panel((136+s*lane,y,10.024),X*width,Y*4,style,'Marking',3.85)
    for x,y in [(129.6,62.3),(138.48,42.75),(142.05,94.72),(133.29,105.7),
                (139.9,135.27),(130.6,160.7),(138.43,184.03),(142.85,210.8)]:
        manhole(b,x,y)
    for s in (-1,1):
        for k in range(24):
            a=27.95864+8.451033*k
            z=a+3.243
            a=max(a,START)
            y=(a+z)*.5
            b.start('Deck',y)
            b.panel((136+s*4.24,y,10.026),X*.156,Y*(z-a),finish('f9f6ef',.66,pool=.102),
                    'Marking',rng.uniform(2.90,3.85))
        for i in range(24):
            y = 33.804+8.45103*i
            if y>=END:continue
            b.start('Detail',y)
            for x,col in ((136+s*4.24,'f6f0dc'),(136+s*.866,'ffc267')):
                b.box((x,y,10.026),(.104,.096,.026),finish('525251',.52,.4))
                b.box((x,y,10.041),(.093,.08,.012),finish(col,.31,.2,.09))
        for y in [30.65,109.45,141.56,154.44,226.88]:
            b.start('Deck',y)
            b.panel((136+s*4.35,y,10.009),X*7.49,Y*.043,finish('3c3835',.8))
