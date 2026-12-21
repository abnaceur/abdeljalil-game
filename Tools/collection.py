"""Original luxury, electric and convertible flight models, plus street-level architecture.
Run with the authoring interpreter, then export_fleet.py in Blender.
"""
from math import sin,cos,pi,tau
import sys
import numpy as np
from PIL import Image,ImageDraw,ImageFont
from assets import RAW,DESKTOP,WORK,File,pack_image,indexed_mesh
import vehicles as road
from vehicles import Mesh,unit

COLLECTION=RAW/'Collection'
COLLECTION.mkdir(exist_ok=True)
# Adjacent material swatches share mip padding. Slot 3 in the old atlas is reserved for plates.
materials={
    'display':('299eca',.19,.18,.54),'cyan':('82f3ff',.22,.24,1),'blue':('2983ef',.21,.15,.96),
    'bronze':('c58143',.28,.73,0),'pearl':('edece3',.26,.41,0),'carbon':('1b2230',.37,.41,0),
    'tan':('b67945',.64,.05,0),'violet':('cea2ff',.21,.25,1),'inlay':('eadab5',.24,.71,0),
    'stone':('d8cbaf',.58,.08,.05),'sand':('aa8263',.53,.08,.06),'marble':('ece7da',.31,.09,.13),
    'tile':('9d9483',.45,.15,.09),'walnut':('5e3827',.48,.05,.23),'oak':('b7895d',.47,.07,.18),
    'teal':('12353c',.36,.23,.13),'lamp':('ffe8b9',.27,.08,.99),'steel':('697478',.29,.67,.05),
    'curtain':('29485a',.16,.47,.07),'frame':('24292c',.26,.52,.06),'soil':('31261e',.81,0,0),
    'leaf':('2e6043',.61,0,.06),'lime':('80a54a',.67,0,.09),'reed':('518358',.65,0,.06),
    'blossom':('fda675',.46,0,.13),'sconce':('ecb06c',.3,.16,1),'linen':('e7cd99',.72,0,.16),
    'paper':('f6f5f1',.6,0,.23),'shadowbox':('152835',.65,0,.15),'plinth':('5c544c',.52,.15,.12),
    'sea':('1a626a',.46,.08,.42),'signal':('2ee59d',.25,.14,1)
}
assert len(materials)==32

def palette():
    original=road.maps(False)
    atlas=[Image.new('RGB',(2048,2048),c) for c in ['#ece9e4',(0,132,20),(0,0,0)]]
    for sheet,small in zip(atlas,original):sheet.paste(small,(0,0))
    for i in range(8):road.finish['unused'+str(i)]=road.finish['white']
    for k,(color,rough,metal,glow) in materials.items():
        i=len(road.finish)
        x,y=i%8*128,i//8*128
        rect=(x,y,x+127,y+127)
        road.finish[k]=(color,rough,metal,0,0,0,glow)
        for im,c in zip(atlas,['#'+color,(0,int(rough*255),int(metal*255)),(0,0,int(glow*255))]):
            ImageDraw.Draw(im).rectangle(rect,fill=c)
    from storefronts import signage
    signage(atlas)
    for im,name in zip(atlas,('BC','ORM','E')):im.save(COLLECTION/('T_Collection_'+name+'.png'))
    return atlas

# Bumper-to-bumper styling stations. Front positive X, half-width offset, shoulder height.
profiles={
 4: (1.56,.07,.175,(-2.01,-1.44,.27,1.09),(.92,.81,.79,.77,.88),True,'gold',(.54,.355),
    [(-2.59,-.109,.792),(-2.51,-.054,.844),(-2.30,-.012,.866),(-1.57,.015,.896),
     (-.99,-.004,.904),(-.455,-.019,.906),(.18,-.022,.904),(.782,-.016,.895),
     (1.22,-.004,.886),(1.57,.013,.875),(2.13,-.012,.827),(2.49,-.051,.798),(2.59,-.113,.761)]),
 5: (1.28,-.138,.134,(-2.055,-.78,.13,1.285),(.83,.68,.66,.66,.83),False,'gold',(.409,.319),
    [(-2.42,-.121,.795),(-2.33,-.045,.85),(-1.91,.014,.924),(-1.38,.034,.956),
     (-.96,-.031,.891),(-.455,-.067,.804),(.12,-.064,.775),(.782,-.032,.814),
     (1.38,.022,.899),(1.78,.003,.781),(2.16,-.043,.712),(2.32,-.1,.671),(2.42,-.19,.615)]),
 6: (1.45,-.013,.155,(-2.17,-1.04,.23,1.26),(.82,.739,.7,.696,.83),True,'cyan',(.492,.37),
    [(-2.37,-.15,.795),(-2.26,-.066,.88),(-1.84,-.006,.914),(-1.455,.019,.93),
     (-.88,.003,.893),(-.455,-.025,.873),(.28,-.028,.85),(.782,-.015,.838),
     (1.455,.014,.838),(1.89,-.025,.733),(2.2,-.085,.682),(2.37,-.202,.598)]),
 7: (1.82,.18,.226,(-2.29,-1.82,.36,1.29),(.89,.80,.77,.77,.91),True,'inlay',(.614,.401),
    [(-2.5,-.081,.816),(-2.46,-.04,.86),(-2.32,-.012,.883),(-1.505,.006,.92),
     (-.92,-.009,.91),(-.455,-.018,.902),(.32,-.02,.89),(.782,-.014,.883),(1.505,.013,.885),
     (2.21,-.004,.842),(2.41,-.045,.811),(2.5,-.105,.764)]),
 8: (1.34,-.097,.163,(-2.09,-.95,.18,1.34),(.85,.64,.639,.648,.812),True,'cyan',(.425,.327),
    [(-2.4,-.081,.717),(-2.21,-.008,.85),(-1.41,.034,.935),(-.975,-.005,.877),
     (-.455,-.032,.845),(.02,-.072,.803),(.782,-.026,.841),(1.41,.017,.886),
     (1.85,-.021,.765),(2.27,-.137,.652),(2.4,-.255,.569)]),
 9: (1.78,.147,.235,(-2.31,-1.38,.25,1.38),(.83,.74,.763,.75,.836),True,'blue',(.584,.453),
    [(-2.51,-.112,.811),(-2.39,-.037,.867),(-2.04,-.01,.882),(-1.515,.017,.915),
     (-.95,-.017,.892),(-.455,-.035,.85),(.35,-.041,.836),(.782,-.017,.846),(1.515,.012,.857),
     (2.,-.027,.813),(2.37,-.1,.755),(2.51,-.204,.65)])
}
def styling(m,doors,shape,low,length,w,floor,belt,base,tyre,width,top,design):
    front=length;rear=-length
    trim=design['trim']
    lux=shape==4;sport=shape==5;air=shape>=8;tall=shape in (7,9)
    light='cyan' if air else 'drl'
    # Each lighting signature wraps the real fender curve at both ends.
    zf=top(front)-.077
    zr=top(rear)-.07
    for side in (-1,1):
        def rail(a,b,u,v,mat):m.beam((a[0],a[1]*side,a[2]),(b[0],b[1]*side,b[2]),u,v,mat)
        def bar(x,y,z,dx,dy,dz,mat):m.box((x,y*side,z),(dx,dy,dz),mat)
        if lux:
            bar(front+.02,.638,zf-.016,.064,.394,.162,'piano')
            bar(front+.058,.64,zf+.044,.022,.398,.024,'drl')
            bar(front+.051,.528,.385,.064,.192,.134,'black')
            bar(rear-.029,.765,zr-.105,.079,.152,.342,'piano')
            for n in [-1,1]:
                bar(rear-.076,.76+n*.041,zr-.097,.018,.03,.297,'brake')
            bar(rear-.049,.329,zr,.039,.652,.024,'gold')
            if not low:
                for j in range(2):
                    m.tube((front+.07,side*(.533+.171*j),zf-.03),(1,0,0),.051,.046,.024,'beam',16,True)
                for k in range(3):bar(rear-.082,.76,zr-.056*k,.014,.109,.021,'brake')
                for k in range(10):
                    bar(front+.072,.016+.035*k,.564,.047,.017,.465,'rim')
                bar(front+.066,.36,.557,.058,.038,.48,'chrome')
                bar(rear-.066,.641,.26,.093,.276,.085,'brushed')
                bar(rear-.117,.641,.26,.017,.24,.053,'black')
                for x in (-1.12,-.308):
                    bar(x,width(x)+.019,top(x)-.124,.161,.013,.019,'gold')
                for x in (-1.1,-1.02,-.94):bar(x,w+.003,.88,.027,.028,.133,'gold')
                rail((1.13,.45,top(1.13)+.058),(2.52,.245,top(2.52)+.071),.016,.012,'rim')
        elif sport:
            bar(front+.043,.534,.392,.041,.396,.126,'piano')
            rail((front+.073,.32,.446),(front+.065,.695,.399),.022,.034,'drl')
            rail((front+.063,.695,.399),(front-.174,.91,.556),.038,.036,'drl')
            bar(rear-.03,.444,zr-.032,.084,.876,.192,'carbon')
            for j in range(2):
                cy=.437+.247*j
                m.tube((rear-.085,cy*side,zr-.023),(-1,0,0),.086,.086,.026,'brake',16,True)
                m.tube((rear-.102,cy*side,zr-.023),(-1,0,0),.059,.059,.011,'piano',16,True)
            if not low:
                for k in range(6):
                    x=-1.074-.114*k
                    rail((x,.38,1.214-.043*k),(x,0,1.243-.043*k),.068,.034,'carbon')
                for k in range(4):
                    bar(rear-.081,.32+.134*k,floor+.059,.2,.027,.142,'carbon')
                for j in range(2):
                    cy=.52+.15*j
                    m.tube((rear-.073,cy*side,.328),(-1,0,0),.074,.063,.154,'chrome',18,True)
                    m.tube((rear-.156,cy*side,.328),(-1,0,0),.053,.053,.013,'black',18,True)
                bar(front+.065,.6,.269,.035,.275,.116,'black')
                rail((front+.087,0,.157),(front-.09,.941,.154),.124,.042,'carbon')
                rail((-.945,.947,.67),(-.54,.962,.632),.081,.066,'inlay')
                rail((-.54,.962,.632),(-.928,1.011,.256),.055,.047,'carbon')
                bar(rear+.241,.672,.824,.072,.045,.195,'piano')
                rail((rear+.15,.68,.919),(rear+.035,.99,.964),.134,.042,'carbon')
                bar(rear+.048,.987,.96,.237,.043,.16,'carbon')
                for j in range(3):
                    rail((1.419+j*.104,.541,.836-j*.024),(1.471+j*.104,.364,.829-j*.025),.053,.016,'piano')
        else:
            # Sealed front fascia, slim continuous lighting and split rear diffuser.
            bar(front+.018,.381,zf,.051,.773,.097,'piano')
            bar(front+.05,.368,zf+.008,.024,.739,.026,light)
            bar(rear-.02,.407,zr,.058,.824,.134,'piano')
            bar(rear-.064,.419,zr+.016,.025,.834,.033,'brake')
            bar(rear-.064,.645,zr-.038,.022,.334,.022,'brake')
            if shape==7:
                bar(front+.061,.758,.689,.027,.119,.314,'drl')
                bar(front+.071,.758,.689,.021,.065,.248,'black')
                bar(rear-.073,.786,zr-.163,.032,.083,.342,'brake')
                rail((-.932,.835,1.825),(.287,.77,1.825),.057,.065,'brushed')
            elif shape==6:
                rail((front+.053,.72,zf+.018),(front-.086,.878,.708),.036,.027,light)
                rail((rear-.07,.805,zr+.016),(rear+.31,.945,zr+.114),.044,.029,'brake')
                bar(rear+.013,.442,zr+.145,.12,.899,.029,'piano')
            elif air:
                for j in range(4):
                    bar(rear-.072,.382+j*.104,zr-.109,.048,.057,.068,trim)
                    bar(front+.069,.417+j*.076,zf-.063,.027,.049,.064,'beam')
                rail((rear+.195,.573,zr+.061),(rear+.022,.885,zr+.367),.114,.116,'carbon')
                rail((rear+.195,.573,zr+.118),(rear+.022,.885,zr+.422),.116,.021,trim)
                if shape==9:
                    rail((rear+.18,.731,zr+.11),(rear+.57,.736,1.64),.155,.078,'carbon')
                    bar(rear+.52,.4,1.66,.259,.868,.077,'piano')
                else:
                    rail((rear+.117,.858,zr+.268),(rear+.828,.754,1.034),.142,.076,'paint')
            if low:continue
            for end in [-1,1]:
                x=front if end==1 else rear
                bar(x+.067*end,.601,floor+.146,.068,.266,.167,'carbon')
                for j in range(3):bar(x+.11*end,.6,floor+.094+j*.05,.027,.234,.018,'slate')
            bar(rear-.099,.669,floor+.249,.03,.17,.022,'reflector')
            for j in range(4):bar(rear-.064,.109+j*.175,floor+.009,.17,.039,.088,'piano')
            bar(-.811,width(-.811)+.006,belt-.185,.194,.037,.078,'piano')
            bar(-.823,width(-.811)+.029,belt-.185,.138,.012,.021,trim)
            if air:
                bar(-.672,w-.003,.482,.346,.119,.25,'carbon')
                for j in range(3):
                    bar(-.684,w+.065,.399+.078*j,.215-j*.03,.022,.019,trim)
                rail((-1.02,w+.014,floor+.018),(.972,w+.014,floor+.018),.057,.044,trim)
                rail((.914,.828,belt+.035),(1.737,.801,top(1.737)+.071),.05,.042,'piano')
        if low:continue
        # Sill, waistline and hood pinstripes live on the actual panels.
        for part,x0,x1 in [(m,-base+.46,-.455),(doors[side],-.455,.782),(m,.782,base-.46)]:
            if x1<=x0:continue
            for a,b in zip(np.linspace(x0,x1,6)[:-1],np.linspace(x0,x1,6)[1:]):
                z0=top(a)-.059 if lux else floor+.129
                z1=top(b)-.059 if lux else floor+.129
                part.beam((a,side*(width(a)+.009),z0),(b,side*(width(b)+.009),z1),.015,.016,trim)
        if not lux:
            for x in [1.73,1.84,1.95]:
                bar(x,width(x)+.003,top(x)-.104,.049,.026,.027,'amber')
    if lux:
        m.box((front+.02,0,.574),(.06,.77,.522),'black')
        for z in (.326,.815):m.box((front+.059,0,z),(.079,.778,.038),'brushed')
        m.tube((front-.214,0,.938),(0,0,1),.03,.03,.122,'gold',12,True)
        m.box((front-.214,0,1.004),(.076,.022,.041),'gold')
    if sport:m.box((rear+.158,0,.923),(.209,1.51,.049),'carbon')
    if not low:
        for sx,z in [(front+.095,zf+.038),(rear-.101,zr+.047)]:
            for side in (-1,1):
                m.beam((sx,.069*side,z),(sx,0,z-.047),.014,.018,'gold' if lux or sport else 'rim')
                m.beam((sx,.054*side,z+.024),(sx,0,z-.01),.011,.012,'gold' if lux or sport else trim)

def rim(kind):
    m=Mesh()
    def ring(y0,y1,r0,r1,mat,cap=False):
        m.tube((0,(y0+y1)/2,0),(0,1,0),r0,r1,y1-y0,mat,40,cap)
    ring(-.327,-.239,.869,1,'tyre',True)
    for j in range(5):
        y=-.239+.098*j
        ring(y,y+.084,1,1,'tyre');ring(y+.084,y+.098,.975,.975,'black')
    ring(.251,.34,1,.897,'tyre')
    ring(.34,.375,.897,.768,'rubber')
    ring(.375,.37,.768,.729,'gold' if kind==0 else 'cyan' if kind==2 else 'rim')
    ring(.37,.156,.729,.674,'piano')
    ring(.132,.157,.694,.692,'slate',True)
    ring(.161,.18,.561,.557,'disc' if kind!=2 else 'black',True)
    if kind!=2:m.box((-.427,.218,.03),(.19,.095,.49),'red' if kind==0 else 'gold')
    n=(16,6,10)[kind]
    def point(a,r,y):return (r*cos(a),y,r*sin(a))
    for j in range(n):
        a=j*tau/n
        if kind==0:
            m.beam(point(a,.158,.365),point(a+.12,.74,.333),.068,.056,'brushed')
            m.beam(point(a,.16,.369),point(a-.067,.74,.332),.048,.037,'rim')
        else:
            mat='carbon' if kind==1 else 'slate'
            m.face([point(a,.17,.37),point(a+.21,.735,.317),point(a+.57,.736,.356),point(a+.44,.17,.38)],
                   mat,[0,1,0])
            m.beam(point(a+.01,.172,.377),point(a+.211,.718,.37),.051,.033,'rim' if kind==1 else 'cyan')
            if kind==1:m.beam(point(a+.54,.362,.366),point(a+.566,.73,.344),.039,.038,'chrome')
    ring(.338,.386,.19,.17,'rim',True);ring(.386,.399,.147,.147,'piano',True)
    ring(.4,.412,.074,.074,'gold' if kind==0 else 'cyan',True)
    if kind==2:
        ring(-.329,-.346,.903,.778,'cyan')
        ring(-.346,-.35,.777,.738,'frame',True)
        ring(-.357,-.365,.364,.367,'cyan',True)
    return m

def arm():
    # +Y extends outwards from the spindle pivot. The pivot turns about local X.
    m=Mesh()
    m.box((0,.238,0),(.217,.49,.118),'carbon')
    m.box((0,.295,.059),(.12,.41,.026),'brushed')
    for sign in (-1,1):
        m.box((.11*sign,.29,0),(.028,.393,.045),'cyan')
    m.tube((0,.395,0),(0,0,1),.112,.113,.195,'slate',16,True)
    return m

def vehicles(meshes):
    for shape,(height,offset,floor,cabin,roof_width,roof_black,trim,plates,stations) in profiles.items():
        design=dict(height=height,offset=offset,floor=floor,cabin=cabin,roof_width=roof_width,
                    roof_black=roof_black,trim=trim,plates=plates,stations=stations,detail=styling)
        parts=(*road.build(shape,False,design),road.build(shape,True,design)[0])
        for key,obj in zip(('Body','Left','Right','Far'),parts):meshes[f'SM_Road_{shape}_{key}']=obj
    for j,key in enumerate(('Luxury','Electric','Lift')):meshes['SM_Road_'+key]=rim(j)
    meshes['SM_Road_Arm']=arm()

def main():
    from storefronts import storefronts
    maps=palette()
    meshes={}
    raw={}
    def extract():
        for name,m in meshes.items():
            for k,v in zip(('p','n','u','i'),m.data()):raw[name+'_'+k]=v
            raw[name+'_glass']=np.asarray(m.glass,dtype=np.int32)
        meshes.clear()
    if '--reuse-cars' in sys.argv:
        with np.load(WORK/'extras.npz') as data:raw.update(dict(data))
    else:
        vehicles(meshes)
        extract()
        np.savez(WORK/'extras.npz',**raw)
    storefronts(meshes)
    extract()
    out=File(WORK/'new_collection.td')
    out.write(b'TDF2')
    for im in maps:pack_image(out,im,2048)
    names=[k[:-2] for k in raw if k.endswith('_i')]
    assert len(names)==33
    out.put('I',len(names))
    for name in names:
        p,n,uv,idx,glass=[raw[name+'_'+k] for k in ('p','n','u','i','glass')]
        if name.endswith('_Far'):glass[:]=0
        assert np.allclose(np.linalg.norm(n,axis=1),1,atol=.001),name
        uv*=[.5,.25]
        assert np.min(uv)>=0 and np.max(uv)<=1 and len(glass)==len(idx)
        out.name(name)
        indexed_mesh(out,p,n,uv,idx[np.argsort(glass,kind='stable')])
        out.put('I',3*int(glass.sum()))
        print(name,len(idx),'triangles',int(glass.sum()),'glass')
    out.close()
    np.savez(WORK/'collection.npz',**raw)
    (WORK/'new_collection.td').replace(DESKTOP/'Collection.td')
if __name__=='__main__':main()
