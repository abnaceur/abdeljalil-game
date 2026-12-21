"""Windows facing the lower corniche. Align the display cases with the
individual pilasters of the original twelve runs, including their returns."""
import math
import random
import numpy as np
from assets import city,trs
from maryah_mesh import Piece, X, Y, Z, TAU, compass, unit, tint, finish
from maryah_letters import paint
from maryah_furniture import O, BRASS, PEWTER, IRON, NICKEL, WALNUT, TRIM, DARK, BAND, slat
from maryah_cafe import BISQUE, CLAY, BLUE, CREAM, GILT, FRAME

GLASS=finish('b1d4de',.084,.39)
HONEY=finish('ffc577',.39,.045,1.2)
PLASTER=finish('dbc4ad',.65,.026,.018,.89,.42)
DARK_OAK=finish('975b36',.44,.027,.048,.74,.5)
DISPLAY=finish('ffe1b3',.42,.06,.079,.94,.46)
LAMPSHADE=finish('df9660',.48,.19,.22,.86,.47)
TEAL=finish('468786',.34,.11,.074,.91,.33)
KETTLE=finish('dad3c4',.31,.44,.054,1,.27)
BROWN=finish('83402c',.44,.18,.075,.95,.36)


def pendant(b,p,length,near):
    b.tube(p+Z*.18,p+Z*length,.013,IRON,6)
    b.turn(p,[(.191,.086),(.183,.178),(.065,.313),(.036,.409)],LAMPSHADE,12 if near else 6,caps=False)
    b.turn(p,[(.164,.064),(.16,.073)],HONEY,14 if near else 6)
    b.turn(p,[(.077,-.046),(.097,.022),(.064,.084)],HONEY,12 if near else 6)
    if near:
        for h,r in ((.062,.193),(.148,.191),(.262,.119),(.333,.071)):
            b.turn(p,[(r,h),(r,h+.014)],GILT,14,caps=False)


def vessel(b,p,rng,height,kind,tone):
    r=height*rng.uniform(.17,.295)
    if kind==0:
        contour=[(.49,0),(.98,.15),(1,.58),(.57,.86),(.51,.99),(.59,1.)]
    elif kind==1:
        contour=[(.56,0),(.81,.07),(1.,.41),(.91,.54),(.4,.66),(.34,1.)]
    elif kind==2:
        contour=[(.66,0),(.83,.037),(.93,.68),(.94,.87),(.885,.99)]
    else:
        contour=[(.84,0),(1,.08),(.94,.68),(.97,.82),(.95,1.)]
    b.turn(p,[(x*r,y*height) for x,y in contour],tone,10)
    lip=contour[-1][0]*r
    b.turn(p,[(lip*1.06,height-.014),(lip*1.06,height+.009)],GILT,10)
    if kind in (2,3):
        b.turn(p,[(r*.951,height*.303),(r*.992,height*.557)],DISPLAY if kind==3 else BROWN,9)
    else:
        b.turn(p,[(lip*.834,height+.0092),(lip*.836,height+.011)],DARK,8)


def coffee(b,p):
    # Espresso machine, group heads, cups and the adjoining grinder.
    b.box(p+Z*.032,(.75,.326,.064),IRON)
    b.box(p+Z*.166-Y*.091,(.75,.142,.297),KETTLE)
    b.box(p+Z*.36,(.78,.354,.191),KETTLE)
    b.box(p+Z*.371+Y*.182,(.69,.021,.089),IRON)
    for j in (-1,1):
        q=p+X*j*.186+Y*.081
        b.tube(q+Z*.214,q+Z*.305,.041,IRON,9)
        b.tube(q+Z*.236,q+X*.086+Y*.142+Z*.216,.014,FRAME,6)
        b.turn(q,[(.038,.063),(.041,.073),(.063,.147)],CREAM,12)
        for x in (-.084,0,.084):
            b.tube(q+Z*.376+X*x+Y*.111,q+Z*.376+X*x+Y*.126,.012,BAND,6)
    q=p+X*.646
    b.turn(q,[(.146,0),(.135,.074),(.118,.354)],TRIM)
    b.turn(q,[(.081,.35),(.153,.488),(.153,.631)],BROWN)
    b.turn(q,[(.159,.628),(.159,.659)],IRON)


def case(style,near):
    b=Piece()
    rng=random.Random(128+style)
    # Local Y points out to the tables. Upper and lower members butt directly
    # into the bar across the existing building, never crossing the path.
    back=[TEAL,PLASTER,BROWN,PLASTER][style]
    b.panel(Y*.028+Z*2.541,X*4.43,-Z*4.188,back,'Plaster',1.31)
    b.box(Y*.349+Z*.475,(4.436,.679,.177),TRIM)
    b.box(Y*.337+Z*4.512,(4.436,.656,.109),FRAME)
    b.box(Y*.486+Z*4.423,(4.313,.176,.036),BAND)
    b.box(Y*.535+Z*1.031,(4.34,.225,.093),DISPLAY,'Stone')
    b.box(Y*.292+Z*.814,(4.37,.528,.47),DARK_OAK,'Walnut',1.54)
    for x in (-2.14,-.89,.89,2.14):
        b.box(X*x+Y*.639+Z*2.503,(.063,.113,4.004),IRON)
        if near:b.box(X*x+Y*.711+Z*2.503,(.021,.034,3.95),BRASS)
    for h in (.574,3.429,4.43):
        b.box(Y*.666+Z*h,(4.38,.088,.067),BRASS)
    b.panel(Y*.682+Z*2.498,X*4.294,-Z*3.86,GLASS,'Glazing')
    for s in (-1,1):
        p=X*1.498*s
        b.box(p+Y*.164+Z*2.43,(1.187,.159,2.816),DARK_OAK,'Walnut',1.34)
        for j,h in enumerate((1.127,1.808,2.497,3.188,3.836)):
            q=p+Z*h+Y*.359
            b.box(q,(1.182,.368,.055),DISPLAY,'Walnut',1.46)
            b.box(q-Y*.122-Z*.049,(1.114,.061,.018),HONEY)
            if not near or j==4:continue
            count=3 if j==2 else (4 if style!=2 else 5)
            for i in range(count):
                q0=q+X*((i-(count-1)*.5)*.951/count)+Z*.029
                size=rng.uniform(.217,.392) if j!=2 else rng.uniform(.238,.496)
                kind=j if style in (0,3) else (3-j if style==1 else 2)
                vessel(b,q0,rng,size,kind,rng.choice([DISPLAY,GILT,TEAL,BROWN,KETTLE]))
        for tx in (-.558,.558):
            b.box(p+X*tx+Y*.536+Z*2.456,(.028,.027,2.84),BRASS)
    p=Z*2.364+Y*.251
    b.box(p,(1.35,.061,1.871),BRASS)
    paint(b,12+style,p+Y*.032,X*1.28,Z*1.791,.49)
    if near:
        coffee(b,np.array([-.271,.376,1.084]))
        for s in (-1,1):
            for h in (1.28,1.87):
                b.tube(X*.78*s+Y*.691+Z*h,X*.78*s+Y*.794+Z*h,.023,TRIM,7)
            b.tube(X*.78*s+Y*.793+Z*1.226,X*.78*s+Y*.793+Z*1.927,.026,BRASS,9)
        for i in range(24):
            b.box(X*(i-11.5)*.18+Y*.583+Z*.788,(.04,.083,.422),DARK_OAK)
        for i in range(13):
            b.box(X*(i-6)*.133+Y*.158+Z*3.983,(.064,.11,.911),DARK_OAK,'Walnut')
    for j in range(3):
        h=3.155+.18*(j%2)
        pendant(b,X*.47*(j-1)+Y*.436+Z*h,4.503-h,near)
    return b


def windows(site):
    data=city()
    for i in range(4):
        site.register('Coffee'+str(i),case(i,True),118,case(i,False),29,shadow=False)
    mesh=next(m for m in data.g['meshes'] if m['name']=='SM_AM_WatersideDining')
    instance=next(p for p in site.chart['placements'] if p['asset']==mesh['name'])
    r,pivot=trs(instance)
    part=next(v for v in mesh['primitives'] if data.g['materials'][v['material']]['name']=='M_AM_Arcade')
    attrs=part['attributes']
    vertices=data.read(attrs['POSITION'])[:,[0,2,1]]@r+pivot
    for j,t in enumerate(data.read(part['indices']).reshape(-1,3)):
        tri=vertices[t]
        ends=tri[tri[:,2]<2.581]
        if len(ends)!=2:continue
        a,b=ends
        length=np.linalg.norm(a-b)
        axis=unit(a-b)
        normal=np.cross(Z,axis)
        if normal[0]>.0:
            axis=-axis
        rot=math.atan2(axis[1],axis[0])
        count=round(length/4.75)
        for i in range(count):
            p=a+(b-a)*(i+.5)/count-Z*.18
            site.place('Coffee'+str((i//3+j)%4),p,rot,[(length/count-.343)/4.34,1.,1.])
