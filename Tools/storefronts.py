"""Street-facing portals authored in metres, with the sliding doors as separate meshes.
Local X points towards the street. Viewed from the street, positive Y is left.
"""
from math import sin,cos,pi,tau,sqrt
import numpy as np
from PIL import ImageDraw,ImageFont
from vehicles import Mesh

# Pixel rectangles are inset to keep emissive text away from neighbouring swatches.
regions={
 'reception':(1024,0,1024,160), 'boutik':(1024,160,1024,160), 'galleria':(1024,320,1024,160),
 'lobby':(1024,480,1024,208),'door':(1024,688,512,96),'information':(1536,688,512,96),
 'retail':(1024,784,512,512),'dining':(1536,784,512,512),'boutikDisc':(1024,1296,512,512),
 'leaflet':(1536,1296,512,512),'residence':(1024,1808,1024,240),
 'pierced':(0,1024,512,512),'oak':(512,1024,512,512),'tile':(0,1536,512,512),
 'fluted':(512,1536,512,512)
}
def signage(atlas):
    base,mask,emit=atlas
    targets=[ImageDraw.Draw(im) for im in atlas]
    b,_,glow=targets
    def region(key,color,rough=.42,metal=.09,lit=0):
        x,y,w,h=regions[key]
        for draw,c in zip(targets,[color,(0,int(255*rough),int(255*metal)),(0,0,int(lit*255))]):
            draw.rectangle((x,y,x+w-1,y+h-1),c)
    def write(key,word,cy,size,fill='#fff9e7',font='SansDisplay-SemiBold',cx=.5,lit=216):
        x,y,w,h=regions[key]
        font=ImageFont.truetype('/usr/share/fonts/truetype/noto/Noto'+font+'.ttf',size)
        l,t,r,bottom=font.getbbox(word)
        p=(x+w*cx-(l+r)/2,y+h*cy-(t+bottom)/2)
        assert (r-l)<w*.97,(word,r-l)
        b.text(p,word,font=font,fill=fill)
        glow.text(p,word,font=font,fill=(0,0,lit))
    for key,bg in [('reception','#38281e'),('boutik','#152c36'),('galleria','#132028')]:
        region(key,bg,.29,.37,.07)
        x,y,w,h=regions[key]
        b.rectangle((x+9,y+9,x+w-10,y+h-10),outline='#b99c66',width=3)
    write('reception','RECEPTION',.5,78,cx=.28)
    write('reception','الاستقبال',.47,86,font='SansArabic-Medium',cx=.745)
    write('boutik','ENTRANCE',.50,78,cx=.28)
    write('boutik','المدخل',.47,92,font='SansArabic-Medium',cx=.734)
    write('galleria','T H E   G A L L E R I A',.36,67,font='SansDisplay-Medium')
    write('galleria','A L   M A R Y A H   I S L A N D',.765,32,'#ebc891')
    region('lobby','#3a251c',.47,.13,.28)
    write('lobby','مانغروف بليس',.3,81,'#edd19a','SansArabic-Regular')
    write('lobby','M A N G R O V E    P L A C E',.75,56,'#ffedce','Serif-Regular')
    region('door','#185259',.4,.09,.29)
    write('door','AUTOMATIC  DOOR',.5,47)
    region('information','#183a41',.35,.11,.2)
    write('information','INFORMATION',.5,51)
    region('boutikDisc','#46484b',.61,.44,.12)
    write('boutikDisc','Shams',.421,98,font='SansDisplay-Regular')
    write('boutikDisc','BOUTIK',.59,102,font='SansDisplay-Bold')
    region('residence','#725340',.55,.14,.08)
    write('residence','M A N G R O V E    P L A C E',.44,59,'#ffefce','Serif-Regular')
    write('residence','R E S I D E N C E S',.764,39,'#edc389')
    # Original decorative wall posters. Abstract shorelines, sunlight and fountain arches.
    for k,colors,title,subtitle in [
        ('retail',['#e5c9a2','#e58d5e','#441e34','#753850','#ac5262'],'THE EDIT','F A S H I O N   /   0 1'),
        ('dining',['#bdd3c3','#fff2cc','#102f3a','#1a5157','#4c8580'],'BAY TABLE','D I N I N G   /   0 2'),
        ('leaflet',['#e8e1d1','#ca8c42','#153443','#396273','#6b9596'],'AL MARYAH','W A T E R F R O N T')]:
        region(k,colors[0],.48,0,.45)
        x,y,w,h=regions[k]
        b.ellipse((x+188,y+48,x+324,y+184),colors[1])
        for i in range(3):
            for j in range(3):
                l=x+14+168*i+j*18;t=y+106+j*31+(1-i%2)*42
                b.rounded_rectangle((l,t,l+147-j*36,y+391),radius=74-j*18,fill=colors[2+j])
                b.rectangle((l,t+78,l+147-j*36,y+398),colors[2+j])
        b.rectangle((x+5,y+350,x+506,y+504),colors[2])
        write(k,title,.775,56,font='Serif-Regular')
        write(k,subtitle,.907,23)
    region('pierced','#b7b4a8',.51,.4,.095)
    for y in range(1024,1536,16):
        for x in range(0,512,16):
            b.ellipse((x+1,y+2,x+14,y+15),'#f2e9d4')
            b.ellipse((x+1,y+1,x+14,y+13),'#393b3e')
    region('fluted','#433b34',.37,.6,.11)
    for x in range(512,1024,12):
        b.rectangle((x,1536,x+2,2047),'#a1815e')
        b.rectangle((x+3,1536,x+6,2047),'#6b5845')
    rng=np.random.default_rng(360)
    region('oak','#946346',.52,.1,.18)
    region('tile','#dbcebc',.28,.09,.17)
    for j in range(475):
        x=int(rng.uniform(530,1004));z=int(rng.uniform(1025,1410))
        b.line((x,z,x+rng.uniform(-3,3),z+rng.uniform(31,124)),fill=rng.choice(['#885437','#9e7150','#a37453']),width=int(rng.integers(1,5)))
    for j in range(57):
        x=int(rng.uniform(0,315));z=int(rng.uniform(1542,1854))
        b.line((x,z,x+79,z+64,x+124,z+105,x+189,z+176),fill=rng.choice(['#d5c9b7','#ded1bf','#ded3bf']),width=int(rng.integers(1,4)))
    b.rectangle((1,1537,510,2046),outline='#ab9f8b',width=3)

def surface(m,k,pts,normal=(1,0,0)):
    x,y,w,h=regions[k]
    m.face(pts,'paper',normal)
    pad=4
    m.uv[-4:]=[((x+dx)/1024,(y+dy)/512) for dx,dy in [(pad,h-pad),(w-pad,h-pad),(w-pad,pad),(pad,pad)]]

def sign(m,k,x,y,z,width,height):
    surface(m,k,[(x,y+s*width*.5,z+t*height*.5) for s,t in ((1,-1),(-1,-1),(-1,1),(1,1))])

def pane(m,x,y,z,w,h,vertical=False):
    points=[(x+dy*w/2*vertical,y+dy*w/2*(not vertical),z+dz*h/2) for dy,dz in ((-1,-1),(1,-1),(1,1),(-1,1))]
    # Keep the two faces flat. Sharing a smoothing group across a pane
    # averages opposite normals to zero and the reflections turn black.
    for side in [-1,1]:
        m.face(points,'glass',(0,side,0) if vertical else (side,0,0))
        m.glass[-2:]=[1,1]

def door(side):
    m=Mesh()
    y=.586*side
    pane(m,0,y,1.507,1.15,2.917)
    for pos in (.031,1.147):
        m.box((0,side*pos,1.514),(.077,.05,2.991),'steel')
        m.box((.044,side*pos,1.514),(.014,.013,2.952),'rim')
    for z in [.076,2.96]:m.box((0,y,z),(.074,1.166,.113),'chrome')
    # Etched visibility band, safety dots, door decal and two direction chevrons.
    for j in range(13):m.box((.011,side*(.116+.079*j),1.098),(.015,.035,.032),'paper')
    for z in [1.018,1.155]:m.box((0,y,z),(.032,1.128,.013),'brushed')
    sign(m,'door',.018,y,1.683,.61,.116)
    for j in range(2):
        v=y+side*(.081+.084*j)
        for k in (-1,1):m.beam((.02,v,1.535),(.02,v-side*.064,1.535+k*.047),.017,.014,'white')
    return m

def planter(m,x,y,scale=1):
    def p(a,b,z):return np.array((x+a*scale,y+b*scale,z*scale))
    for z,r,t,d,mat in [(.068,.25,.27,.136,'plinth'),(.491,.264,.365,.746,'stone'),(.848,.369,.375,.047,'bronze'),(.873,.326,.326,.014,'soil')]:
        m.tube(p(0,0,z),(0,0,1),r*scale,t*scale,d*scale,mat,16,True)
    for j in range(29):
        a=j*2.4
        u=np.array([cos(a),sin(a),0]);v=np.array([-sin(a),cos(a),0])
        r=.21+.26*(j%8)/7;h=.95-.48*(j%8)/7
        start=p(0,0,.876)+u*.055*scale
        mid=start+scale*(u*r*.61+np.array([0,0,h*.75]))
        tip=start+scale*(u*r+np.array([0,0,h*(.85+.22*cos(j))]))
        mat=['reed','leaf','lime','reed','leaf'][j%5]
        for s in (-1,1):
            m.face([start,mid+s*v*scale*.071-u*.036*scale,tip,mid],mat,[0,0,1])
        if j%7==0:m.tube(tip,(0,0,1),.051*scale,.028*scale,.082*scale,'blossom',6,True)

def desk(m,d):
    m.box((-d+.98,0,.514),(.624,3.09,.921),'walnut')
    m.box((-d+1.01,0,1.013),(.737,3.262,.107),'marble')
    m.box((-d+1.02,0,.1),(.655,3.16,.128),'plinth')
    m.box((-d+1.336,0,.204),(.024,3.086,.027),'sconce')
    for i in range(-21,22):
        m.box((-d+1.32,i*.071,.586),(.063,.029,.693),'oak')
    m.box((-d+1.355,0,.614),(.036,1.49,.269),'bronze')
    sign(m,'reception',-d+1.381,0,.614,1.435,.23)
    for s in [-1,1]:
        y=s*1.03
        m.box((-d+.914,y,1.094),(.242,.319,.042),'black')
        m.box((-d+.932,y,1.181),(.052,.083,.193),'frame')
        m.box((-d+.934,y,1.358),(.044,.467,.291),'frame')
        m.box((-d+.966,y,1.354),(.015,.06,.049),'chrome')
        for j in range(4):m.box((-d+1.1,.63*s,1.077+j*.013),(.161,.119,.011),'paper')
    m.tube((-d+1.14,0,1.093),(0,0,1),.084,.084,.05,'bronze',14,True)
    m.tube((-d+1.14,0,1.135),(0,0,1),.067,.032,.073,'gold',14,True)
    m.box((-d+1.14,0,1.183),(.025,.026,.031),'gold')

def mangrove(m,d,w):
    desk(m,d)
    # A paved walk crosses the recessed grass strip between the two sidewalks.
    m.box((4.57,0,-.054),(7.13,2.91,.154),'stone')
    for i in range(8):
        for j in range(-2,2):
            l,r=1.03+i*.887,1.03+(i+1)*.887
            a,b=j*.675,(j+1)*.675
            surface(m,'tile',[(l,a,.026),(r,a,.026),(r,b,.026),(l,b,.026)],(0,0,1))
    for side in (-1,1):
        m.box((4.57,side*1.41,.021),(7.13,.113,.032),'sand')
        for j in range(4):
            x=1.69+1.861*j
            m.box((x,side*1.408,.041),(.246,.082,.018),'frame')
            m.box((x,side*1.408,.052),(.188,.053,.01),'sconce')
    m.box((-d+.14,0,2.362),(.186,4.102,1.016),'bronze')
    sign(m,'lobby',-d+.248,0,2.36,3.94,.897)
    for s in [-1,1]:
        # Sandstone jambs, brass reveal, downlights, intercom and access reader.
        for y in (2.576,w-.126):
            m.box((.028,s*y,2.209),(.332,.213,4.408),'sand')
            m.box((.211,s*y,2.209),(.037,.041,4.287),'inlay')
        m.box((.116,1.391*s,1.348),(.103,.224,.509),'steel')
        m.box((.177,1.391*s,1.422),(.031,.176,.237),'piano')
        m.box((.201,1.391*s,1.477),(.019,.13,.064),'display')
        for i in range(3):
            for j in range(3):
                m.box((.201,(1.345+i*.047)*s,1.223-j*.039),(.022,.025,.029),'brushed')
        for j in range(5):
            y=s*(w+.32+.234*j)
            m.box((-.72,y,2.188),(3.37,.129,4.34),'sand')
            m.box((.968,y,2.188),(.039,.041,4.25),'bronze')
        for j in range(3):
            y=s*(9.57+j*5.36)
            x=-3.62-y*.014
            m.box((x,y,2.0),(.47,5.22,3.983),'sand')
            m.box((x+.255,y,2.474),(.072,4.643,1.231),'black')
            sign(m,'fluted',x+.306,y,2.474,4.59,1.174)
            for z in (1.852,3.083):m.box((x+.329,y,z),(.089,4.744,.059),'bronze')
            m.box((x+.259,y,.144),(.074,5.187,.288),'plinth')
        for i in range(3):
            x=-d+.91+.53*i;y=s*(2.57+i*.287);z=2.58+.244*i
            m.tube((x,y,(4.439+z)*.5),(0,0,1),.013,.013,4.439-z,'frame',7,True)
            m.tube((x,y,z),(0,0,1),.137,.137,.497,'lamp',14,True)
            for h in (-.236,.236):m.tube((x,y,z+h),(0,0,1),.144,.144,.035,'bronze',14)
        sign(m,'oak',-d+.102,s*3.018,2.17,1.361,4.136)

def boutik_roundel(m,x,y,z,r):
    m.tube((x,y,z),(1,0,0),r,r,.109*r,'frame',56,True)
    ox,oy,_,_=regions['boutikDisc']
    p=[(x+r*.064,y+r*.987*cos(i*tau/56),z+r*.987*sin(i*tau/56)) for i in range(56)]
    m.face(p,'frame',[1,0,0])
    m.uv[-56:]=[((ox+256-249*cos(i*tau/56))/1024,(oy+256-249*sin(i*tau/56))/512) for i in range(56)]
    for i in range(56):
        def ring(k):return (x+r*.081,y+r*.964*cos(k*tau/56),z+r*.964*sin(k*tau/56))
        m.beam(ring(i),ring(i+1),.038*r,.038*r,'lamp')

def shams(m,d):
    for j in range(-9,10):
        m.box((-d+.102,j*.12,1.66),(.053,.045,3.16),'oak')
    boutik_roundel(m,-d+.202,0,1.936,.943)
    for j in range(3):
        m.box((-d+.194,0,.266+j*.144),(.109,2.18,.067),'sea')
    # The perforated screen sits forward of the old podium band. Square
    # bronze panels are separated by continuous aluminium rails.
    x=-2.716
    for j in range(-15,15):
        y=2.64*(j+.5)
        for i in range(4):sign(m,'pierced',x,y,6.657+2.358*i,2.649,2.362)
        m.box((x+.08,y-1.32,10.2),(.161,.052,9.49),'brushed')
        m.box((x+.053,y,10.2),(.115,.028,9.49),'inlay')
    for i in range(5):
        m.box((x+.084,0,5.478+2.358*i),(.23,79.46,.13 if i in (0,4) else .06),'paper')
    for side in (-1,1):
        m.box((x+.095,39.57*side,10.213),(.285,.231,9.559),'paper')
        y=side*16.58
        z=11.39
        boutik_roundel(m,x+.142,y,z,2.583)
        for n in range(4):
            m.box((.144,side*(6.65+.185*n),2.26),(.18,.075,4.456),'brushed')

def galleria(m,d):
    # Concierge counter with radiused stone ends, brass reveals and a
    # suspended wave of individual lights behind the truss canopy.
    x=-d+.853
    for z,r,h,mat in [(.157,.343,.247,'bronze'),(.614,.358,.721,'marble'),
                       (1.004,.356,.06,'inlay'),(1.068,.401,.076,'stone')]:
        m.box((x,0,z),(r*2,1.432,h),mat)
        for side in (-1,1):
            m.tube((x,side*.716,z),(0,0,1),r,r,h-.004,mat,24,True)
    sign(m,'information',x+.366,0,.645,1.36,.23)
    for j in (-1,1):
        m.box((x,j*.595,1.197),(.082,.078,.209),'inlay')
        m.box((x,j*.595,1.333),(.041,.397,.275),'frame')
        m.box((x+.024,j*.595,1.333),(.014,.055,.042),'inlay')
    for j in range(-11,12):
        y=j*.149
        x=-d+1.29+.32*cos(y*2.579)
        z=3.101+.255*sin(y*3.02)
        m.tube((x,y,(5.196+z)*.5),(0,0,1),.008,.008,5.196-z,'bronze',6)
        m.tube((x,y,z),(0,0,1),.041,.041,.529,'inlay',10,True)
        m.tube((x,y,z-.284),(0,0,1),.051,.051,.224,'lamp',10,True)
    for j in (-1,1):
        m.box((-d+.118,j*1.181,2.1),(.076,.045,3.934),'sconce')
    sign(m,'galleria',-d+.089,0,2.226,2.27,.33)
    # A rising lattice of open diamonds rests on two curved trusses.
    def at(i,j):
        y=i*1.54
        return (-4.87+j*1.61,y,9.72-.00745*y*y+.147*j)
    for j in range(6):
        for i in range(-12,12):
            a=at(i,j);b=at(i+1,j)
            if j in (0,5):
                m.beam(a,b,.335,.366,'inlay')
                m.beam(np.array(a)-[0,0,.21],np.array(b)-[0,0,.21],.199,.059,'lamp')
            if j==5:continue
            if (i+j)%2==0:
                m.beam(at(i,j),at(i+1,j+1),.146,.214,'bronze')
                m.beam(at(i+1,j),at(i,j+1),.146,.214,'inlay')
            if j==4 and i%2==0:
                m.beam(at(i,j+1),at(i+1,j+2),.143,.184,'inlay')
                m.beam(at(i+1,j+2),at(i+2,j+1),.143,.184,'inlay')
    for side in [-1,1]:
        for n in [6,11]:
            top=at(n*side,5)
            m.beam((top[0],top[1],6.18),top,.185,.164,'inlay')
            m.beam((top[0],top[1],6.42),at((n-2)*side,5),.168,.176,'bronze')
            m.beam((top[0],top[1],6.42),at(n*side,2),.168,.176,'bronze')
            m.beam((top[0],top[1],6.18),(-4.75,top[1],6.18),.19,.17,'brushed')
        for y in [2.45,4.52,6.62]:
            m.box((.09,side*y,2.662),(.348,.148,5.31),'bronze')
            m.box((.269,side*y,2.662),(.021,.047,5.18),'lamp')
        for j in range(4):
            y=(6.82+j*.238)*side
            m.box((.019,y,2.725),(.212,.114,5.392),'inlay')
    for i in range(9):
        y=(i-4)*1.642
        m.beam((-.412,y,5.36),(1.707,y,5.17),.073,.098,'brushed')
        m.beam((1.671,y,5.17),(-4.61,y,7.58),.039,.038,'steel')
    m.box((1.72,0,5.153),(.123,13.261,.116),'bronze')
    m.box((1.789,0,5.137),(.022,13.175,.047),'lamp')

def entry(style):
    m=Mesh()
    d,w,h=[(3.32,4.75,4.49),(3.66,6.57,4.49),(4.43,6.46,5.21)][style]
    trim=['bronze','brushed','inlay'][style]
    line=['walnut','teal','frame'][style]
    m.box((-d*.5,0,-.034),(d+.634,2*w,.13),'stone')
    for j in range(10):
        for i in range(4):
            a,b=-d+i*d/4,-d+(i+1)*d/4
            l,r=-w+j*w*.2,-w+(j+1)*w*.2
            surface(m,'tile',[(a,l,.036),(b,l,.036),(b,r,.036),(a,r,.036)],(0,0,1))
    m.box((-d+.015,0,h/2),(.119,w*2,h),line)
    m.box((-d/2,0,h+.014),(d+.23,w*2,.101),'oak' if style==0 else 'stone')
    m.box((-.289,0,.045),(1.031,2.711,.018),'frame')
    for i in range(15):m.box((-.753+.063*i,0,.058),(.021,2.694,.009),'slate')
    for x in (.098,-.051):m.box((x,0,.059),(.027,4.76,.024),'chrome')
    for z in [.137,h-.218]:m.box((-d+.137,0,z),(.06,2*w,.042),'sconce')
    for edge in [-1,1]:
        # Glass side lights, adjacent fixed panels and lock stile.
        for a,b in [(1.19,2.462),(2.462,w)]:
            pane(m,-.065,edge*(a+b)*.5,1.537,b-a,2.946)
            for z in [1.018,1.155]:m.box((-.066,edge*(a+b)*.5,z),(.027,b-a,.015),'rim')
        pane(m,-d*.5,edge*w,h*.5,d,h-.11,True)
        for j in range(3):m.box((-d*j/2,edge*w,h*.5),(.089,.113,h),trim)
        for y in [1.223,2.464,(w+2.46)*.5,w]:
            m.box((-.068,edge*y,h*.5),(.103,.089,h),trim)
        for i in range(4):
            y=edge*(.852+i*1.103)
            for x in [-d*.69,-.64]:m.tube((x,y,h-.065),(0,0,1),.102,.102,.065,'lamp',12,True)
        planter(m,.5,edge*(w-.63),1)
        planter(m,-d+.55,edge*(w-.7),1.16)
        if style>0:
            # Backlit retail displays and concierge terminals.
            y=edge*3.23
            m.box((-d+.451,y,.278),(.873,2.41,.541),'plinth')
            m.box((-d+.493,y,.578),(.927,2.429,.084),trim)
            m.box((-d+.171,y,1.821),(.133,2.26,2.391),trim)
            sign(m,'retail' if edge<0 else 'dining',-d+.255,y,1.841,2.15,2.25)
            for j in range(4):
                m.box((-d+.334,edge*(4.68+j*.143),1.967),(.356,.082,3.826),'inlay')
            m.box((-d+.286,edge*1.541,1.02),(.294,.453,2.015),'steel')
            m.box((-d+.456,edge*1.541,1.38),(.054,.427,.648),'display')
            sign(m,'leaflet' if style==2 else 'boutikDisc',-d+.492,edge*1.541,1.39,.402,.402 if style==1 else .571)
        m.box((0,edge*(w+1.19)/2,.126),(.117,w-1.19,.161),trim)
    m.box((0,0,3.099),(.195,2*w,.202),'steel')
    m.box((.113,0,3.093),(.044,2*w,.074),trim)
    m.box((.156,0,3.043),(.171,.365,.147),'piano')
    m.box((.249,0,3.051),(.019,.128,.025),'signal')
    m.box((.081,0,3.638),(.229,2*w,.863),line)
    sign(m,['reception','boutik','galleria'][style],.209,0,3.624,4.86 if style<2 else 5.49,.801)
    m.box((.208,0,4.067),(.053,w*2,.042),'sconce')
    m.box((-.047,0,(4.074+h)*.5),(.106,2*w,h-4.074),'curtain')
    if style==0:mangrove(m,d,w)
    elif style==1:shams(m,d)
    else:galleria(m,d)
    return m

def storefronts(meshes):
    for i,key in enumerate(('Mangrove','Shams','Galleria')):meshes['SM_Entry_'+key]=entry(i)
    for side,key in [(-1,'DoorL'),(1,'DoorR')]:meshes['SM_Entry_'+key]=door(side)
