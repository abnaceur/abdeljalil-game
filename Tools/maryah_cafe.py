"""Promenade cafés, individually upholstered chairs and outdoor tableware."""
import math
import random

import numpy as np

from maryah_mesh import Piece, X, Y, Z, TAU, compass, finish, unit, tint
from maryah_furniture import (O, BRASS, BLACK, NICKEL, WALNUT, IRON, TRIM,
                              BAND, DARK, slat, radius_bar)
from maryah_gardens import bloom

CREAM=finish('fcf1de',.31,.014)
COFFEE=finish('773813',.24)
GILT=finish('edbf79',.23,.87)
FRAME=finish('735442',.34,.54)
ROPE=finish('edc69d',.64,.02)
SAND=finish('ffe0ae',.81,.01,.094)
CLAY=finish('d9866b',.67)
BISQUE=finish('ebdfc9',.51)
BLUE=finish('24586c',.62)
SHADE=[finish('448aa8',.8,.015,.132),finish('fff7e8',.81,.02,.185),finish('4b9b9d',.8,.01,.124)]
CHAIR=[finish('70b8be',.84),finish('ebae8b',.81),finish('ffe9ca',.85)]


def parasol(b,style,near):
    # The fabric is stretched at each rib but falls away at the scallop.
    cloth=SHADE[style]
    beams=8
    b.turn(O,[(.337,.005),(.358,.044),(.309,.124)],IRON,14 if near else 7)
    b.turn(O,[(.052,.11),(.052,3.25)],FRAME,12 if near else 6)
    b.turn(O,[(.064,3.225),(.076,3.31),(.032,3.398)],BRASS,10 if near else 6)
    if near:
        for h,length in ((.113,.057),(.206,.038),(.719,.06),(1.16,.034),(2.11,.083),(2.944,.08)):
            b.turn(O,[(.068,h),(.068,h+length)],BRASS,12)
        b.turn(O,[(.125,2.776),(.153,2.85)],BAND,14)
        b.turn(O,[(.114,2.845),(.195,2.89),(.114,3.175)],FRAME,14)
    for i in range(beams):
        left=compass(i*TAU/beams)
        right=compass((i+1)*TAU/beams)
        def point(t,s):
            shape=left*(1.-s)+right*s
            crease=math.sin(s*math.pi)
            r=2.24*t*(1.-.021*crease)
            z=3.283-.754*t-.137*math.sin(t*math.pi)-.062*t*crease
            return shape*r+Z*z
        corners=4 if near else 1
        levels=[.022,.31,.67,1.] if near else [.021,1.]
        for j in range(corners):
            u=j/corners
            v=(j+1)/corners
            for a,c in zip(levels,levels[1:]):
                pts=[point(a,u),point(c,u),point(c,v),point(a,v)]
                colors=[tint(cloth,.82+.18*t) for t in (a,c,c,a)]
                b.quad(*pts,cloth,'Jersey',uv=[(p[0]*2,p[1]*2) for p in pts],colors=colors)
            p,q=point(1,u),point(1,v)
            b.quad(p,q,q-Z*.122,p-Z*.122,cloth,'Jersey')
            if near:
                b.quad(p-Z*.124,q-Z*.124,q-Z*.107,p-Z*.107,SAND)
        if near:
            for a,c in zip(levels,levels[1:]):
                b.tube(point(a,0)-Z*.018,point(c,0)-Z*.018,.016,TRIM,6)
                b.tube(point(a,0),point(c,0),.007,tint(cloth,.76),4,caps=False)
            b.tube(Z*2.16,point(.67,0)-Z*.02,.017,BRASS,6)
            b.tube(point(1,0)-Z*.028,point(1,0)+left*.01,.024,BRASS,6)


def chair(b,center,a,style,near):
    f=compass(a)
    u=compass(a+TAU*.25)
    axes=(u,-f,Z)
    seat=center+Z*.487
    if near:
        slat(b,seat,(.549,.474,.088),tint(CHAIR[style],1.11),axes,.037,'Jersey')
        b.box(seat-Z*.058,(.518,.451,.039),FRAME,axes=axes)
        # Curved timber posts, four strands and a woven rattan fan.
        for s in (-1,1):
            p=center+s*u*.257
            pts=[p+Z*h+f*d for d,h in ((-.174,.424),(-.186,.581),(-.162,.657),(-.116,.68),
                                        (.113,.681),(.202,.706),(.226,.867))]
            radius_bar(b,pts,[.017,.017,.019,.02,.02,.02,.018],BRASS,6)
        for j in range(13):
            t=j/12.
            angle=(t-.5)*2.25
            w=(math.cos(angle)-1)*.11
            v=math.sin(angle)*.284
            b.tube(center+f*(.232+w)+u*v+Z*.482,
                   center+f*(.281+w)+u*v+Z*(.941-.056*angle*angle),
                   .012,ROPE if j%2 else FRAME,5,caps=False)
        for h in (.528,.633,.905,.941):
            pts=[]
            for angle in np.linspace(-1.185,1.185,10):
                w=(math.cos(angle)-1)*.11
                v=math.sin(angle)*.284
                wave=.0 if h<.82 else -.056*angle*angle
                pts.append(center+f*(.232+w+.106*(h-.487))+u*v+Z*(h+wave))
            r=.019 if h>.94 else .013
            radius_bar(b,pts,[r]*len(pts),FRAME if h>.94 or h<.53 else ROPE,6)
    else:
        b.box(seat,(.54,.47,.089),CHAIR[style],axes=axes)
        b.box(seat+f*.209+Z*.239,(.485,.058,.389),FRAME,axes=axes)
    for j in (-1,1):
        for k in (-1,1):
            p=center+f*(j*.222)+u*(k*.232)
            q=center+f*(j*.193)+u*(k*.187)+Z*.452
            b.tube(p,q,.017,FRAME,6 if near else 4,.025)
            if near:
                b.tube(p,p+Z*.037,.021,BLACK,6)
                b.tube(p+Z*.038,p+Z*.052,.021,BRASS,6)


def cup(b,p,d):
    # Small Arabic coffee cup, gilded rim, dark liquid and saucer.
    b.turn(p,[(.071,0),(.083,.011),(.083,.014),(.066,.01)],CREAM,16)
    b.turn(p,[(.021,.01),(.023,.021),(.041,.069),(.04,.08),(.036,.08),
              (.033,.059)],CREAM,14,caps=False)
    b.turn(p,[(.041,.071),(.041,.076)],GILT,14,caps=False)
    b.turn(p,[(.036,.059),(.036,.065)],COFFEE,14)
    b.turn(p,[(.036,.064),(.036,.066),(.032,.066)],finish('d7996d',.29),14,caps=False)
    a=p+d*.104+Z*.005
    b.box(a,(.037,.128,.009),CREAM,axes=(d,np.cross(Z,d),Z))
    b.tube(a-d*.05+Z*.006,a+d*.033+Z*.006,.003,NICKEL,5)


def centerpiece(b,style,near):
    rng=random.Random(725+style)
    p=Z*.828
    b.turn(p,[(.107,.001),(.117,.019),(.15,.161),(.148,.186)],
           [CLAY,BISQUE,BLUE][style],18 if near else 8)
    b.turn(p,[(.136,.181),(.133,.19)],DARK,12)
    if near:
        b.turn(p,[(.149,.153),(.154,.172),(.154,.179)],BRASS,18,caps=False)
    for i in range(18 if near else 7):
        d=compass(i*2.4)
        side=np.cross(d,Z)
        h=rng.uniform(.136,.239)
        leaf=p+d*rng.uniform(.081,.143)+Z*.189
        apex=leaf+d*.107+Z*h
        b.card(leaf,side*.199,apex-leaf,'Sprig',finish('e8ffc5',.74,.02,.093),(.03,.06,.871,.94))
        if near and i%3==0:
            bloom(b,apex,rng,finish('ed9759' if style==1 else 'fff3e3',.62,.02,.076),.72)


def patio(style,near):
    b=Piece()
    parasol(b,style,near)
    steps=32 if near else 12
    b.turn(O,[(.611,.714),(.709,.748),(.72,.78)],TRIM,steps)
    b.turn(O,[(.723,.756),(.75,.771),(.75,.809),(.732,.828)],CREAM,steps)
    if near:
        b.turn(O,[(.752,.766),(.752,.782)],BRASS,steps,caps=False)
        ring=[compass(i*TAU/steps)*.734+Z*.8288 for i in range(steps)]
        b.geom(ring,[Z]*steps,[(p[0]*.68,p[1]*.68) for p in ring],[CREAM]*steps,
               [(0,i,i+1) for i in range(1,steps-1)],'Stone')
        for angle in (.5,2.5,4.73)[:2+style%2]:
            d=compass(angle+style*.42)
            cup(b,d*.513+Z*.829,d)
        p=compass(3.85+style*.42)*.394+Z*.829
        b.turn(p,[(.086,.002),(.119,.019),(.123,.027),(.093,.021)],CREAM,16)
        for j in range(6):
            d=compass(j*TAU/6)
            b.turn(p+d*.061,[(.013,.02),(.019,.032),(.011,.049)],
                   finish('703918' if j%2 else '925935',.37),8,squash=1.55,axes=(d,np.cross(Z,d),Z))
    centerpiece(b,style,near)
    for i in range(4):
        a=i*TAU/4.
        angle=a+.13*math.sin(i*5.2+style)
        r=1.119+.071*math.sin(i*6.73+style*1.46)
        chair(b,compass(a)*r,angle,style,near)
    return b


def cafes(site):
    for i in range(3):
        name='Terrace'+str(i)
        site.register(name,patio(i,True),213,patio(i,False),25)
        site.replace('Cafe'+str(i+1),[name])
