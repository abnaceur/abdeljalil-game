"""Layered planting on the actual planter faces, never on the footpath."""
import math
import random
import numpy as np
import shapely as shp

from assets import city, surface_points
from maryah_mesh import Piece, X, Y, Z, TAU, compass, unit, tint, finish
from maryah_trees import sprig

O = np.zeros(3)


def agave(seed, low=False):
    rng = random.Random(seed)
    b = Piece()
    count = 17 if low else 34
    for i in range(count):
        t = (i+.5)/count
        a = i*2.3999+rng.uniform(-.1,.1)
        f = compass(a)
        s = compass(a+TAU*.25)
        reach = rng.uniform(.78,1.06)*(.14+.73*t)
        height = rng.uniform(.81,1.05)*(1.-t*.72)
        color = finish(rng.choice(['739672','90a881','588965','91a16c','648871','698666']),.61)
        if t>.89:
            color = finish(rng.choice(['7c844c','a09559','899458']),.76)
        def axis(q):
            return Z*(height*q+.28*math.sin(math.pi*q)*t)+f*(.056+reach*q**1.36)
        start, end = axis(.01), axis(1.)
        if low:
            w = s*.088
            b.quad(start,axis(.46)-w,end,axis(.46)+w,color,colors=[tint(color,.44),color,tint(color,1.33),color])
            continue
        # Fold each leaf into a shallow trough with a pale margin and tip.
        prev = None
        for j, q in enumerate((.0,.22,.49,.79,.96,1.)):
            p = axis(q)
            shoulder = (.016+.071*math.sin(math.pi*(.1+q*.87)))*(1-.26*t)
            if j==5:
                shoulder = .001
            if j==4:
                shoulder = .012
            vector = unit(axis(q+.015)-p)
            ridge = unit(np.cross(vector,s))
            left, right = p-s*shoulder, p+s*shoulder
            crease = p-ridge*shoulder*.41
            c = tint(color,rng.uniform(.93,1.07)*(.47+.68*q))
            if prev is not None:
                l,m,r,foot = prev
                b.quad(l,m,crease,left,c,colors=[tint(foot,1.23),foot,c,tint(c,1.32)])
                b.quad(m,r,right,crease,c,colors=[foot,tint(foot,1.12),tint(c,1.27),c])
            prev = left,crease,right,c
    return b


def bloom(b,p,rng,color,scale):
    # Real petals on the nearest shrubs. Offset the outer row along the
    # direction of growth to break the flat star silhouette at grazing angles.
    size = rng.uniform(.032,.069)*scale
    axis = compass(rng.random()*TAU)
    outward = unit(Z+axis*rng.uniform(.17,1.9))
    side = unit(np.cross(outward, axis))
    forward = unit(np.cross(side,outward))
    for i in range(5):
        angle = i*TAU/5
        a = forward*math.cos(angle)+side*math.sin(angle)
        w = np.cross(outward,a)
        tip = p+size*(a+outward*rng.uniform(.24,.76))
        center = p+size*(a*.52+outward*.17)
        edge = size*w*.48
        style = tint(color, rng.uniform(.91,1.21))
        b.quad(p,center-edge,tip,center+edge,style,colors=(tint(style,.65),style,tint(style,1.25),style))
    b.panel(p+outward*.011, forward*(size*.58), side*(size*.58), finish('ffd277',.59,.05,.1))


def shrub(seed, long=False, floral=False, low=False):
    rng = random.Random(seed)
    b = Piece()
    h = .81 if long else rng.uniform(.29,.49)
    r = .79 if long else .56
    colors = ['ee997d','da4c79','f2c5b9','ed8186','fff3e0','a53868']
    petal = finish(rng.choice(colors),.67,.015,.086)
    origin = O-Z*(.013 if long else .129)
    stems = 27 if long else 10
    if low:
        stems = 14 if long else 5
    for i in range(stems):
        a = i*2.39996+rng.uniform(-.21,.21)
        f = compass(a)
        d = math.sqrt((i+.5)/stems)
        p = origin+f*r*d*.72
        if long:
            p[0] *= 2.
        tip = p+Z*h*(rng.uniform(.73,1.21)-.46*d**2)
        if long:
            b.tube(p,tip,.017,finish('695632'),4,.006,False)
        for j in range(5 if not low else 3):
            heading = a+j*TAU/5
            out = compass(heading)
            side = compass(heading+TAU*.25)
            direction = unit(out+Z*rng.uniform(-.42,1.71))
            leaf = finish(rng.choice(['e7f2ae','ecf7ca','fcffc8','d4e2bf','fdde99']),.84,
                          occlusion=rng.uniform(.78,1.))
            root = p+(tip-p)*rng.uniform(.11,.86)
            length = rng.uniform(.265,.53)*(1.06 if long else .88)*(1.45 if low else 1.)
            sprig(b,root,direction,side,length,leaf)
        if (floral or long) and not low and (long or i%3==0):
            for j in range(3 if long else 2):
                position = tip+compass(a+j*2.1)*rng.uniform(.044,.136)+Z*rng.uniform(-.071,.018)
                bloom(b,position,rng,petal,1.)
    return b


def reeds(seed, low=False):
    rng = random.Random(seed)
    b = Piece()
    for k in range(14 if low else 46):
        angle = k*2.3999
        t = rng.uniform(.06,1.)
        out, side = compass(angle),compass(angle+TAU*.25)
        root = out*(.03+.076*t)-Z*.112
        tip = root + (.05+t*.42)*out+Z*(.84-.45*t)*rng.uniform(.74,1.3)
        mid = root*.57+tip*.43+Z*.168
        w = side*rng.uniform(.015,.033)
        style = finish(rng.choice(['aeb16d','89964e','718448','989948','6f8656','819f59']),.86)
        b.quad(root-w*.6,root+w*.6,mid+w,mid-w,style,colors=(tint(style,.4),tint(style,.4),style,tint(style,.9)))
        n = unit(np.cross(w,tip-mid))
        b.geom([mid-w,mid+w,tip],[n]*3,[(0,0),(1,0),(.5,1)],
               [style,tint(style,.88),tint(style,1.39)],[(2,1,0)])
        if k%5==0 and not low:
            stalk = tip+Z*.13
            b.tube(mid,stalk,.0046,finish('a39362'),3,.002,False)
            b.tube(stalk,stalk+Z*.093+out*.032,.021,finish('eed6a4',.79),4,.007,False)
    return b


def flowerPatch(seed):
    rng = random.Random(seed)
    b = Piece()
    for i in range(21):
        a = i*2.3999
        f,s = compass(a),compass(a+TAU*.25)
        pos = f*rng.uniform(.01,.26)-Z*.035
        top = pos+f*.074+Z*rng.uniform(.17,.41)
        b.card(pos,s*.265,top-pos,'Sprig',finish('e7f6c1',.8),(.035,.044,.825,.963))
        if i%2:
            v = unit(np.cross(s,f+Z*rng.uniform(-1.2,.4)))
            b.card(top-v*.054,s*.108,v*.108,'Petals',finish('fff7c4',.68,0.,.082),(.007,.648,.347,.977))
    return b


def beds(site):
    gl = city()
    for name, height in (('FormalGardens',11.12), ('GalleriaAtrium',10.911),
                         ('GalleriaBoulevard',11.295), ('UpperRoads',10.88),
                         ('RosewoodPodium',22.67)):
        key = 'SM_AM_'+name
        m = next(m for m in gl.g['meshes'] if m['name']==key)
        rec = next(p for p in site.chart['placements'] if p['asset']==key)
        faces = next(t for mat,t in surface_points(gl,m,rec) if mat=='Hedge')
        mask = (abs(faces[:,:,2]-height)<.003).all(1)
        tops = [shp.Polygon(tri[:,:2]) for tri in faces[mask]]
        shapes = shp.get_parts(shp.union_all(tops,grid_size=.001))
        for shape in shapes:
            if shape.area>1. and shape.geom_type=='Polygon':
                yield name, shape, height


def gardens(site):
    print('Planting hedges, borders and raised planters',flush=True)
    rng = random.Random(415192)
    for i in range(2):
        site.register('Agave'+str(i),agave(291+i),134,agave(291+i,True),36)
        site.register('Oleander'+str(i),shrub(i+36,True),169,shrub(i+36,True,low=True),49)
    site.replace('Agave',['Agave0','Agave1'])
    site.replace('Oleander',['Oleander0','Oleander1'])
    for i in range(4):
        site.register('Border'+str(i),shrub(623+i,floral=i>=2),80,
                      shrub(623+i,low=True),29,shadow=False)
    site.register('Reeds',reeds(345),114,reeds(345,True),35,shadow=False)
    site.register('Gazania',flowerPatch(83),48,shadow=False)
    # A clipped row along each moulding, including the interior gardens.
    for name, area, h in beds(site):
        poly = area.buffer(-.12)
        x0, y0, x1, y1 = poly.bounds
        outdoor = name in ('FormalGardens','UpperRoads')
        def position(key,x,y,size=1.):
            site.place(key,[x,y,h-.018],rng.random()*TAU,size)
        for outline in shp.get_parts(poly):
            rim = outline.exterior
            for j in np.arange(.05,rim.length,.536):
                pt = rim.interpolate(j)
                kind = 2+int(math.sin(j*.54)>0) if rng.random()>.6 else rng.randrange(2)
                position('Border'+str(kind),pt.x,pt.y,rng.uniform(.69,.99))
                if rng.random()<.23:
                    position('Gazania',pt.x,pt.y,rng.uniform(.89,1.15))
        inside = poly.buffer(-.44)
        for y in np.arange(y0+.25,y1,.722):
            for x in np.arange(x0+.32,x1,.76):
                u,v=x+rng.uniform(-.15,.15),y+rng.uniform(-.17,.17)
                if not shp.contains_xy(inside,u,v):continue
                pattern = math.sin(x*.52)+math.cos(y*.69)
                key = ('Reeds' if pattern>1.03 else 'Agave0' if rng.random()<.07 else
                       'Border'+str(rng.randrange(4)))
                position(key,u,v,rng.uniform(.87,1.31))
        if outdoor and poly.area>100:
            # Small, staggered trees inside the planted areas only. Space the
            # new trees clear of mature trunks and stay inside their curbs.
            taken = [np.array(loc[:2]) for loc,_,_ in site.original['Olive']+site.original['Ghaf']]
            for j in range(26):
                c = np.array([rng.uniform(x0,x1),rng.uniform(y0,y1)])
                if (not shp.contains_xy(poly.buffer(-2.),*c)
                        or any(np.sum((c-p)**2)<5.7**2 for p in taken)):
                    continue
                position('Olive'+str(j%2),*c,rng.uniform(.73,.94))
                taken.append(c)
    # Match the original raised palm seats. Their hedge cap is 96 cm above
    # the pavement and the ledges on each side must remain unplanted.
    for center, yaw, scale in site.original['GardenSeat']:
        f,side = compass(yaw),compass(yaw+TAU*.25)
        for i in range(-3,4):
            if not i:continue
            p = center+f*i*.636+side*rng.uniform(-.13,.13)+Z*.946
            site.place(rng.choice(['Border2','Border3','Reeds']),p,rng.random()*TAU,rng.uniform(.72,1.))
            site.place('Gazania',p+side*.163,rng.random()*TAU,.79)
    # Low, flowering ground cover in the circular planting pits.
    for center, yaw, scale in site.original['Olive']+site.original['Ghaf']:
        if abs(center[2]-10.14)>.08 or abs(center[1])>125 or center[0]>112:continue
        for i in range(7):
            p = center+compass(i*TAU/7)*.603+Z*.057
            site.place('Reeds' if i%3==0 else 'Border2',p,yaw+i*.27,.684)
