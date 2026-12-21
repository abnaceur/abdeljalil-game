"""Marina fixtures. Keep the original pivots and the walkable widths.
All dimensions are in metres. Close and distance models share silhouettes."""
import math
import numpy as np

from maryah_mesh import Piece, X, Y, Z, TAU, compass, finish, unit, tint

O = np.zeros(3)
IRON = finish('343b3e',.41,.62)
BLACK = finish('151e23',.39,.46)
BRASS = finish('c6985d',.28,.84)
PEWTER = finish('899093',.31,.74)
NICKEL = finish('b8bcb8',.265,.85)
WALNUT = finish('ffe6c7',.39,.01,.023)
TRIM = finish('786855',.36,.72)
LIGHT = finish('ffdfa5',.38,.1,1.77)
BAND = finish('ffcd79',.35,.18,.87)
FROST = finish('fff3d5',.47,.05,2.32)
DARK = finish('171919',.83)
STONE = finish('f0e6d9',.49)


def slat(b, p, size, style=WALNUT, axes=(X,Y,Z), radius=.01, material='Walnut', offset=0.):
    """Machined rails with a small softened edge, end grain and continuous UV."""
    p = np.asarray(p)
    d, u, v = axes
    length, y, z = np.array(size)*.5
    r = min(.69*y,.69*z,radius)
    outline = []
    for j in range(4):
        y0, z0 = (y-r)*(1 if j in (0,3) else -1), (z-r)*(1 if j<2 else -1)
        for k in range(3):
            angle = (2*j+k)*TAU/8.
            normal = u*math.cos(angle)+v*math.sin(angle)
            outline.append((p+u*y0+v*z0+normal*r,normal))
    pts, normals, st, faces = [], [], [], []
    distance = offset
    for j, (point, normal) in enumerate(outline+[outline[0]]):
        if j:
            distance += np.linalg.norm(point-outline[j-1][0])
            a = j*2
            faces += [(a-2,a-1,a),(a,a-1,a+1)]
        pts += [point-d*length,point+d*length]
        normals += [normal,normal]
        st += [(-length*.64,distance*.64),(length*.64,distance*.64)]
    b.geom(pts,normals,st,[style]*len(st),faces,material)
    for sign in (-1,1):
        rim = [q+d*sign*length for q,_ in outline]
        b.geom(rim,[sign*d]*len(rim),[(a@u,a@v) for a in rim],
               [tint(style,.84)]*len(rim),[(0,i,i+1) for i in range(1,len(rim)-1)],material)


def radius_bar(b, points, radii, style, sides=8):
    b.branch(np.asarray(points),radii,style,sides)
    for a, i in ((0,1),(-1,-2)):
        p, delta = points[a], unit(np.subtract(points[a],points[i]))
        b.tube(p-delta*.004,p,radii[a],style,sides)


def screw(b,p,direction=Z,r=.009):
    b.tube(p-direction*.001,p+direction*.002,r,NICKEL,7)


def bench(near):
    b=Piece()
    back=unit(Z+Y*.193)
    depth=np.cross(back,X)
    for k in (-1,1):
        p=X*(k*.856)
        if near:
            # Cast foot and splayed A frame. The upper rail is set back a
            # little so that it touches all slats, even at the ends.
            for sign in (-1,1):
                base=p+Y*(.204*sign)
                b.box(base+Z*.022,(.223,.153,.044),BLACK)
                b.beam(base+Z*.042,p+Y*(.068*sign)+Z*.36,.102,.071,IRON)
                for x in (-.078,.078):screw(b,base+X*x+Z*.045,r=.014)
            b.box(p+Z*.37,(.115,.61,.078),IRON)
            for y in (-.26,.26):
                b.box(p+Y*y+Z*.404,(.127,.064,.011),TRIM)
            b.box(p+Z*.351,(.081,.543,.016),BAND)
            # Returned armrest, thumb mould, brass bands and fixings.
            rail = [p+Y*y+Z*z for y,z in ((-.218,.46),(-.218,.59),(-.211,.637),(-.175,.665),
                                          (.162,.665),(.252,.658),(.297,.611))]
            radius_bar(b,rail,[.025,.025,.028,.029,.029,.029,.026],TRIM)
            slat(b,p+Z*.689+Y*.019,(.38,.083,.032),axes=(Y,-X,Z))
            b.tube(rail[0],rail[0]+Z*.039,.032,BRASS)
        else:
            b.box(p+Z*.208,(.146,.43,.414),IRON)
        b.beam(p+Y*.261+Z*.381,p+Y*.356+Z*.886,.056,.048,IRON)
    b.box(Z*.355,(1.8,.075,.074),BLACK)
    for i in range(6):
        y=(i-2.5)*.105
        p=Y*y+Z*(.437+.15*y*y)
        size=(2.414,.093,.067)
        shade=tint(WALNUT,.912+.074*math.sin(i*2.4))
        if near:
            slat(b,p,size,shade,offset=i*.13)
            for x in (-.807,.807):
                screw(b,p+X*x+Z*.0336)
        elif i%2==0:
            b.box(p+Y*.052,(2.415,.204,.068),shade,'Walnut')
    for j in range(3):
        p=Y*(.244+j*.021)+Z*(.596+j*.117)
        size=(2.32,.064,.106)
        shade=tint(WALNUT,.95-.06*math.sin(j*4.9))
        if near:
            slat(b,p,size,shade,(X,depth,back),offset=(j+4)*.17)
            for x in (-.856,.856):
                screw(b,p+X*x-depth*.0321,-depth)
        else:b.box(p,size,shade,'Walnut',axes=(X,depth,back))
    return b


def litter(near):
    b=Piece()
    segments=24 if near else 10
    b.turn(O,[(.29,0),(.302,.073),(.309,.8),(.32,.825)],BLACK,segments)
    if near:
        b.turn(O,[(.32,.058),(.326,.071),(.326,.106)],PEWTER,segments)
        for j in range(18):
            a=j*TAU/18
            d,u=compass(a),compass(a+TAU*.25)
            slat(b,d*.319+Z*.448,(.706,.092,.033),
                 tint(WALNUT,.83+.11*math.sin(a*7)),(Z,-u,d),.006,offset=j*.1)
            for z in (.127,.764):
                screw(b,d*.336+Z*z,d,.008)
    else:b.turn(O,[(.331,.094),(.331,.79)],finish('80563b',.5),10)
    b.turn(O,[(.321,.79),(.336,.807),(.336,.84),(.319,.858),(.208,.858),
              (.179,.835),(.179,.8)],NICKEL,segments,caps=False)
    b.turn(O,[(.185,.795),(.185,.824)],DARK,segments)
    if near:
        for sign in (-1,1):
            b.box(X*sign*.276+Z*.91,(.044,.083,.125),IRON)
        b.turn(O,[(.34,.963),(.34,.984),(.309,1.009),(.149,1.018)],IRON,segments)
        b.turn(O,[(.339,.956),(.34,.967)],BRASS,segments)
    else:b.turn(O,[(.331,.954),(.328,1.012)],IRON,10)
    return b


def base(b,r,h,near):
    n=20 if near else 8
    if not near:
        b.turn(O,[(r,0),(r,h)],BLACK,n)
        return
    b.turn(O,[(r*.94,-.01),(r,.011),(r,h*.68),(r*.84,h*.86),(r*.74,h)],IRON,n)
    b.turn(O,[(r*1.008,.023),(r*1.008,.037)],TRIM,n)
    for i in range(4):
        p=compass(i*TAU*.25+TAU*.125)*r*.898+Z*h*.77
        b.tube(p-Z*.02,p+Z*.017,r*.079,PEWTER,6)


def marker(near):
    b=Piece()
    base(b,.153,.074,near)
    n=24 if near else 8
    b.turn(O,[(.117,.042),(.123,.12),(.117,.669),(.113,.699)],IRON,n)
    b.turn(O,[(.11,.694),(.109,.839)],LIGHT,n)
    b.turn(O,[(.12,.829),(.125,.846),(.123,.883),(.081,.918)],TRIM,n)
    if near:
        for i in range(4):
            d=compass(i*TAU/4)
            q=compass((i+1)*TAU/4)
            b.box(d*.114+Z*.766,(.017,.023,.16),BLACK,axes=(d,q,Z))
            b.panel(d*.124+Z*.399,-q*.022,Z*.475,TRIM)
        for z,r,h in ((.091,.124,.018),(.681,.12,.021),(.744,.111,.008),(.789,.111,.008),(.83,.122,.014)):
            b.turn(O,[(r,z),(r,z+h)],BRASS,n,caps=False)
        b.turn(O,[(.086,.905),(.075,.92)],BLACK,n)
    return b


def quay_lamp(near):
    b=Piece()
    n=18 if near else 8
    base(b,.192,.132,near)
    b.turn(O,[(.117,.12),(.116,.85),(.095,.911),(.067,4.77),(.13,4.963)],IRON,n)
    b.turn(O,[(.117,4.917),(.179,5.395),(.177,5.504)],FROST,n)
    b.turn(O,[(.235,5.479),(.255,5.53),(.25,5.577),(.122,5.659)],IRON,n)
    if near:
        for i in range(6):
            d=compass(i*TAU/6.)
            b.tube(d*.128+Z*4.911,d*.19+Z*5.515,.012,TRIM,6)
            b.tube(d*.115+Z*.153,d*.115+Z*.777,.008,TRIM,6)
        for h,r,d in ((.161,.122,.046),(.78,.123,.053),(.93,.098,.031),
                      (4.819,.092,.023),(4.926,.139,.044),(5.399,.19,.024),(5.477,.242,.049)):
            b.turn(O,[(r,h),(r,h+d)],BRASS,n,caps=False)
        b.turn(O,[(.139,5.016),(.147,5.032)],LIGHT,n)
        b.turn(O,[(.132,5.639),(.051,5.693)],BRASS,n)
    return b


def avenue(near):
    b=Piece()
    base(b,.233,.211,near)
    n=14 if near else 7
    b.turn(O,[(.15,.18),(.143,1.71),(.072,8.873)],TRIM,n)
    shape=[(0,8.23),(-.012,8.67),(-.039,8.87),(-.17,9.075),(-.39,9.287),
           (-.688,9.44),(-1.03,9.547),(-1.66,9.651),(-2.339,9.688)]
    pts=[Y*y+Z*z for y,z in shape]
    if near:
        radius_bar(b,pts,[.084,.091,.088,.081,.081,.073,.067,.058,.053],TRIM,10)
    else:
        b.tube(pts[1],pts[5],.087,TRIM,6,.073)
        b.tube(pts[5],pts[-1],.073,TRIM,6,.059)
    center=-Y*2.32+Z*9.693
    if near:
        slat(b,center,(1.19,.416,.174),IRON,(Y,-X,Z),.059,'Solid')
        for i in range(3):
            p=center+Y*(i-1)*.302-Z*.085
            b.box(p,(.328,.281,.027),PEWTER)
            b.box(p-Z*.017,(.274,.242,.024),FROST)
        for i in range(11):
            b.box(center+Z*.092+Y*((i-5)*.099),(.387,.027,.026),BLACK)
        for h,r in ((.205,.157),(.29,.154),(1.18,.151),(1.33,.151),(1.49,.15),(8.52,.096)):
            b.turn(O,[(r,h),(r,h+.064)],BRASS,n)
    else:
        b.box(center,(.418,1.19,.18),IRON)
        b.box(center-Z*.1,(.318,.964,.032),FROST)
    return b


def fixtures(site):
    for src, key, maker, close, far in (
            ('Marker','Bollard',marker,24,121),('QuayLamp','Quay',quay_lamp,46,368),
            ('RoadLantern','Avenue',avenue,53,437),('Bench','Seat',bench,33,158),
            ('Bin','Litter',litter,21,99)):
        site.register(key,maker(True),far,maker(False),close)
        site.replace(src,[key])
