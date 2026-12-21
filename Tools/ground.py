"""Compile district floors, obstacles and safe travel candidates for both builds."""
import math
import numpy as np
from districts import mesh, read, RAW, BRIDGE, CARS

def places(layout):
    """Keep the western save IDs and road destinations unchanged. Three pages of 12."""
    sections=layout['placements']
    views={k:v for d in sections.values() for k,v in d['views'].items()}
    def view(key,label):
        v=views[key]
        assert v['walk']
        x,y,z=v['eye']
        a,b,_=v['target']
        return label,x,-y,z-1.63,math.atan2(y-b,a-x)
    def route(code,key,label,end=False):
        path=sections[code]['routes'][key]
        (x,y,z),(a,b,_)=path[::-1][:2] if end else path[:2]
        return label,x,-y,z,math.atan2(y-b,a-x)
    def parking(code,x,y,label):
        # Aim across the nearest row from the traffic aisle.
        rows=sections[code]['instances']
        cars=[p for k in CARS for p in rows.get(k,[])]
        u,v,z,t,*_=min(cars,key=lambda a:math.hypot(x-a[0],y-a[1]))
        return label,u+3.45*math.cos(t),-v-3.45*math.sin(t),z,math.remainder(math.pi-t,math.tau)
    def aisle():
        # Move from the ramp barrier along the main aisle to the P2 sign.
        _,a,b,*_=sections['YasMallDecks']['routes']['Yas Mall • CinemaGarage • level 2']
        x,y,z=a
        yaw=math.atan2(y-b[1],b[0]-x)
        return 'Cinema parking P2',x+37*math.cos(yaw),-y+37*math.sin(yaw),z,yaw
    result=[
        view('Louvre','Louvre Abu Dhabi'),view('RainOfLight','Dome court'),
        view('Guggenheim','Guggenheim Abu Dhabi'),view('Zayed','Zayed National Museum'),
        view('NaturalHistory','Natural History Museum'),view('Phenomena','teamLab Phenomena'),
        view('FamilyHouse','Abrahamic Family House'),view('Mamsha','Mamsha promenade'),
        view('StRegis','The St. Regis'),view('NYU','NYU Abu Dhabi'),view('Hidd','Hidd coastal lane'),
        parking('ParkingChannels',9220,5870,'Channel crossing'),
        view('CircuitStart','Yas Marina Circuit'),
        route('CircuitStands','Main Grandstand • aisle 6','Main grandstand'),
        route('CircuitWalks',BRIDGE,'Marina footbridge'),
        route('CircuitWalks','Marina Walk • bridge and steps','Marina Walk'),
        view('WEntry','W Abu Dhabi'),
        route('YasHotel','W • lounge','Hotel lounge'),
        view('MallDoors','Yas Mall'),
        route('YasMallArcades','Yas Mall • Debenhams to Town Square','Town Square',True),
        view('MallWalk','Ferrari World link'),
        aisle(),
        parking('ParkingAirport',25544,-1753,'Airport approach'),
        parking('ParkingAirport',29500,-1750,'Airport parking'),
        view('FerrariWorld','Ferrari World'),view('FerrariHub','Ferrari main plaza'),
        view('SeaWorld','SeaWorld'),view('OneOcean','One Ocean'),
        view('SWEndless','Endless Ocean'),view('SWMantaStation','Manta station'),
        view('WarnerWorld','Warner Bros. World'),view('WBPlaza','Fountain avenue'),
        view('WBGotham','Monarch Theater'),view('YasWaterworld','Yas Waterworld'),
        view('WWSouk','Souk Al Jewana'),view('WWMatTop','Matamir overlook')]
    assert len(result)==36 and len({p[0] for p in result})==36
    # The authoring camera is first-person. Look along the platform so the
    # third-person camera stays inside the railing at the boarding gates.
    for i,p in enumerate(result):
        if p[0]=='Manta station':result[i]=(*p[:-1],-2.98)
    assert {p['source'] for p in read(RAW/'Waypoints.json')[16:]}.issubset(views)
    return result

def solids(layout):
    for code,section in layout['placements'].items():
        for key,rec in section['assets'].items():
            if rec['collision']=='none':continue
            v,f=mesh(code,key,rec)
            t=np.asarray((v[:,:3]+rec['pivot'])*[1,-1,1],dtype='<f4')[f[:,:3]]
            yield code,key,rec,t,f[:,3]

def attributes(code,key,rec,t,material):
    # Mirroring Y reverses the winding. Include the walkable face of a deck,
    # excluding its soffit. Preserve all other faces for capsule and camera tests.
    norm=np.cross(t[:,2]-t[:,0],t[:,1]-t[:,0])
    area2=(norm*norm).sum(1)
    walk=(norm[:,2]>0)&(norm[:,2]**2>=.46*area2)
    h=t[:,:,2].max(1)
    v=np.asarray(rec['materials'])[material]
    direct=code.startswith(('Land','Roads','Parking','CircuitWalks','YasMallDecks'))
    if direct or (code=='CircuitTrack' and not key.endswith('Barriers')):
        travel=walk
    else:
        floor=np.isin(v,('Tile','Limestone','Lawn','Tarmac','Road','Deck','Dune','Sand','Pearl','SetStone'))
        travel=walk & ((floor & (h<14)) | (h<3.13))
    # Closed background buildings have no authored interiors. Use their roof
    # projection to exclude free pins on the underlying terrain.
    roof=walk & code.startswith('Homes')
    flags=walk.astype('u4')+2*travel.astype('u4')+4*roof.astype('u4')
    return flags,area2>1.e-13

def interleave(v):
    u=np.asarray(v,dtype=np.uint64)
    for s,mask in [(16,0x0000ffff0000ffff),(8,0x00ff00ff00ff00ff),(4,0x0f0f0f0f0f0f0f0f),
                   (2,0x3333333333333333),(1,0x5555555555555555)]:
        u=(u|(u<<s))&np.uint64(mask)
    return u

def compile_surface(data,layout):
    # Sort spatially once at build time. Keep large terrain faces separate from
    # fine details, which keeps the runtime hierarchy tight in dense interiors.
    rows=[]
    for code,key,rec,t,material in solids(layout):
        attrs,valid=attributes(code,key,rec,t,material)
        a=np.empty((len(t),10),'<f4')
        a[:,:9]=t.reshape(-1,9)
        a[:,9].view('u4')[:]=attrs
        rows.append(a[valid])
    a=np.concatenate(rows)
    t=a[:,:9].reshape(-1,3,3)
    xy=(t[:,:,:2].mean(1)+32768.)*128
    assert xy.min()>0 and xy.max()<2**24
    scale=np.searchsorted([2,12,65,240],np.ptp(t[:,:,:2],axis=1).max(1)).astype('u8')
    order=np.argsort((scale<<48)|interleave(xy[:,0])|(interleave(xy[:,1])<<1),kind='stable')
    targets=places(layout)
    print(len(a),'solid faces,',len(targets),'new destinations')
    data.put('4sII',b'TDE1',len(a),len(targets))
    data.array(a[order])
    for name,x,y,z,yaw in targets:
        data.name(name)
        data.put('4f',x,y,z,yaw)
    roads=read(RAW/'DriveLinks.json.gz')
    v,e=roads['vertices'],roads['edges']
    print(len(v),'regional GPS points,',len(e),'directed connections')
    data.put('4sIII',b'TDN1',roads['start'],len(v),len(e))
    data.array(v,'<f4')
    data.array(e,'<u4')
    # Authored corridors, stairs and pedestrian bridges remain readable
    # under the roofs on the minimap and in close-up Pin Point views.
    paths=[]
    for part in layout['placements'].values():
        for name,line in part['routes'].items():
            if name.startswith(('Khalifa_','Road_')):continue
            for (x,y,z),(u,v,w) in zip(line,line[1:]):
                if math.hypot(u-x,v-y)>.03:
                    paths.append([x,-y,z,u,-v,w])
    data.put('4sI',b'TDP1',len(paths))
    data.array(paths,'<f4')
