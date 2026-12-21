"""Small details for the furnishing strip. Keep both walking lanes free."""
import math

import numpy as np

from boulevard_mesh import X,Y,Z,FLOOR,TAU,finish,tint
from boulevard_arcade import BRASS,TRIM,DARK,STRIP,TEAK,sign
from boulevard_ground import BENCHES,DIRECTORIES,RACK
from boulevard_signs import slot

STEEL=finish('acaba3',.31,.75)
POWDER=finish('354249',.44,.41)
RUBBER=finish('232321',.78)
BLACK=finish('0e1316',.76)

def directory(b,x,y):
    b.start('Detail',y)
    p=np.array([x,y,FLOOR])
    b.box(p+Z*.078,(.915,.288,.156),TRIM,'Stone',1.55)
    b.box(p+Z*1.28,(.823,.176,2.374),POWDER)
    for s in (-1,1):
        b.box(p+X*(s*.418)+Z*1.292,(.056,.229,2.439),BRASS)
        b.box(p+X*(s*.432)+Z*1.293,(.033,.234,2.279),TRIM)
        b.box(p+Y*(s*.098)+Z*1.404,(.787,.043,2.018),BRASS)
        sign(b,23,p+Y*(s*.125)+Z*1.404,X*(.741*s),Z*1.961,.92)
        b.box(p+Y*(s*.127)+Z*.276,(.56,.022,.021),STRIP)
    b.box(p+Z*2.491,(.895,.283,.072),DARK)
    b.box(p+Z*2.441,(.842,.278,.028),STRIP)

def bin_pair(b,x,y):
    b.start('Detail',y)
    p=np.array([x,y,FLOOR])
    b.box(p+Z*.051,(.447,.814,.102),TRIM)
    b.box(p+Z*.463,(.497,.871,.775),POWDER)
    b.box(p+Z*.844,(.531,.899,.064),TRIM)
    b.box(p+Z*.982,(.528,.883,.083),DARK)
    b.box(p+Z*1.04,(.546,.911,.04),STEEL)
    for j in (-1,0,1):
        b.box(p+Y*(j*.424)+Z*.912,(.502,.029,.23),TRIM)
    for face in (-1,1):
        for i in range(14):
            at=p+X*(.25*face)+Y*((i-6.5)*.059)
            b.box(at+Z*.373,(.024,.045,.523),TEAK,'Walnut',.97)
        for j in (0,1):
            center=p+Y*((j-.5)*.43)
            b.box(center+X*(.132*face)+Z*.91,(.082,.392,.09),BLACK)
            ox,oy,_,_=slot(19)
            coords=[((ox+512*j+u)/2048,(oy+v)/2048) for u,v in ((5,6),(507,6),(507,136),(5,136))]
            b.panel(center+X*(face*.253)+Z*.748,-Y*(.388*face),-Z*.119,
                    finish('ffffff',.55,.02,.196),'Signs',uv=coords)
    for side in (-1,1):
        for i in range(8):
            b.box(p+X*((i-3.5)*.061)+Y*(side*.438)+Z*.455,(.043,.026,.68),TEAK,'Walnut',1.17)

def cycle(b,x,y):
    b.start('Detail',y)
    foot=np.array([x,y,FLOOR+.009])
    blue=finish('176578',.23,.67)
    saddle=finish('85472b',.6,.07)
    for j in (-1,0,1):
        # Three bent stainless steel hoops bolted through the paving.
        anchor=foot+X*.122+Y*j*1.65
        for s in (-1,1):
            a=anchor+Y*s*.386
            b.turn(a,[(.071,-.009),(.073,.015),(.059,.024)],STEEL)
            b.turn(a,[(.032,.02),(.029,.756)],POWDER,10)
            b.turn(a,[(.033,.57),(.033,.627)],BRASS,10)
            for i in range(5):
                def point(t):
                    return anchor+Y*(s*(.267+.119*math.cos(t)))+Z*(.754+.119*math.sin(t))
                b.tube(point(i*TAU/20),point((i+1)*TAU/20),.029,POWDER,10)
        b.tube(anchor+Y*.268+Z*.873,anchor-Y*.268+Z*.873,.029,POWDER,10)
    # The city bike is locked to the middle stand.
    def p(a,h,d=0):return foot+Y*a+Z*h+X*(d-.075)
    def rod(a,c,r,material=blue):b.tube(a,c,r,material,8)
    def hub(c,radius,width,col,detail=14):
        b.turn(c,[(radius,-width),(radius,width)],col,detail,(Y,Z,X))
    for j in (-1,1):
        c=p(.556*j,.352)
        # Tyres, polished rims, hand-laced spokes and the two hubs.
        tyre=[(.333+.022*math.cos(i*TAU/8),.024*math.sin(i*TAU/8)) for i in range(9)]
        b.turn(c,tyre,RUBBER,40,(Y,Z,X),False)
        b.turn(c,[(.295,.009),(.295,-.009),(.312,-.011),(.312,.011),(.295,.009)],
               STEEL,40,(Y,Z,X),False)
        hub(c,.026,.059,STEEL)
        hub(c+X*.039,.073,.006,STEEL,20)
        for k in range(24):
            theta=k*TAU/24.
            end=c+Y*(.3*math.cos(theta))+Z*(.3*math.sin(theta))
            rod(c+X*(.031*(1 if k%2 else -1)),end,.0018,STEEL)
        if j==1:hub(c-X*.051,.065,.013,DARK)
        for s in (-1,1):
            start=c+X*(.05*s)
            rod(start,p(-.375,.697,.029*s) if j<0 else p(.135,.743,.029*s),.012)
            if j>0:rod(start,p(.052,.293,s*.03),.014)
        b.box(c+Z*.23,(.022,.054,.016),finish('fa9c24',.4,.1,.22))
    crank=p(.052,.293)
    rod(p(.135,.74),crank,.025)
    rod(crank,p(-.36,.692),.034)
    rod(p(.135,.712),p(-.344,.803),.023)
    rod(p(-.38,.661),p(-.323,.868),.028)
    rod(p(.135,.741),p(.161,.887),.017,STEEL)
    rod(p(-.332,.821),p(-.316,.953),.014,STEEL)
    rod(p(-.32,.951),p(-.395,.962),.019,POWDER)
    b.turn(p(.164,.88),[(.067,0),(.092,.029),(.078,.056)],saddle,12,squash=1.45)
    b.box(p(.063,.913),(.077,.148,.047),saddle)
    b.box(p(.243,.835),(.051,.018,.045),finish('b30e09',.16,.09,.44))
    b.box(p(-.363,.814),(.066,.019,.043),finish('fcf2e7',.23,.09,.25))
    hub(crank,.042,.065,POWDER)
    hub(crank-X*.043,.109,.006,STEEL,26)
    hub(crank-X*.052,.083,.005,POWDER,22)
    for side in (-1,1):
        grip=p(-.39,1.018,side*.192)
        rod(p(-.395,.962),grip,.012,STEEL)
        rod(grip,p(-.332,1.012,side*.286),.017,saddle)
        rod(p(-.393,1.012,side*.164),p(-.435,1.001,side*.25),.006,STEEL)
        # Looped brake cables.
        last=grip
        for j in range(1,10):
            t=j/9
            at=grip*(1-t)+p(-.387,.714)*t-Y*.109*math.sin(t*math.pi)
            rod(last,at,.003,RUBBER)
            last=at
        rod(crank+X*side*.062,p(.052+side*.157,.293,side*.065),.012,STEEL)
        b.box(p(.052+side*.157,.293,side*.107),(.103,.069,.017),POWDER)
        rod(p(.052,.293+side*.111,-.044),p(.556,.352+side*.067,-.044),.005,RUBBER)
    # Small U-lock around the rail and crossbar.
    for d in (-.075,.12):
        rod(foot+X*d+Z*.664,foot+X*d+Z*.944,.011,BLACK)
    for h in (.664,.944):
        rod(foot-X*.075+Z*h,foot+X*.12+Z*h,.014,BRASS if h>.7 else BLACK)

def furniture(b):
    for x,y in BENCHES:bin_pair(b,x,y-1.98)
    for x,y in DIRECTORIES:directory(b,x,y)
    cycle(b,*RACK)
