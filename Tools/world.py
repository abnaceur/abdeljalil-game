"""Compile actual UCX polyhedra and spline paths, and draw the street atlas from the meshes."""
from assets import *
from scipy.spatial import ConvexHull
from collections import defaultdict, Counter
from PIL import ImageDraw
import districts
from ground import compile_surface
import csv, math

source=RAW/'Islands'
meta=json.loads((source/'World.json').read_bytes())
shapes=json.loads((source/'Hulls.json').read_bytes())
routes=json.loads((source/'Routes.json').read_bytes())['routes']
instances=defaultdict(list)
layout=districts.read(districts.LAYOUT)
original=Counter(p['asset'] for p in meta['placements'])
for name,rec in meta['assets'].items():
    assert len(shapes[name])==rec['hulls'] and original[name]==rec['copies'],name
placements=list(districts.waterfront_instances(meta,layout))
for item in placements:instances[item['asset']].append(item)

# Cover the port, the two islands and the bridge approaches. See Chart.cpp.
S=2
DIM=4096
X0,Y0=-3450,-4300
SPAN=7800
def xy(v):
    return ((v[:,:2]-[X0,Y0])*(DIM*S/SPAN)).round().astype(int)
ocean='#163447'
atlas=Image.new('RGB',(DIM*S,DIM*S),ocean)
pen=ImageDraw.Draw(atlas)
def shape(points,fill,outline=None):
    coords=list(map(tuple,xy(points)))
    pen.polygon(coords,fill=fill)
    if outline:pen.line(coords+[coords[0]],fill=outline,width=S)
def point(p,r,c):
    x,y=xy(p.reshape(1,-1))[0]
    pen.ellipse((x-r*S,y-r*S,x+r*S,y+r*S),fill=c)
def polyhedra():
    for name,parts in shapes.items():
        if not parts or interactive_car(name):continue
        for v,faces in parts:
            vertices=np.array(v)*[1,-1,1]
            outline=ConvexHull(vertices[:,:2]).vertices
            for p in instances[name]:
                R,t=trs(p)
                yield name,vertices@R+t,outline,faces

def write_hull(out,pts,outline,faces,group):
    lo=pts.min(0)
    hi=pts.max(0)
    # Local coordinates retain precision at the far end of the islands.
    center=.5*(lo+hi)
    q=pts-center
    foot=q[outline,:2]
    delta=np.roll(foot,-1,0)-foot
    norms=np.stack([delta[:,1],-delta[:,0]],axis=1)
    norms/=np.linalg.norm(norms,axis=1,keepdims=True)
    depth=(norms*foot).sum(axis=1)
    flat=np.all(np.abs(np.abs(q[:,2])-(hi[2]-lo[2])*.5)<.0001)
    eq=[]
    # A horizontal footprint plus upper/lower planes accommodates decks, ramps and stairs.
    if not flat or len(outline)*2!=len(pts):
        # Unlike the centre of a bounding box, the mean of the vertices lies
        # inside a convex wedge. Orient the sloping faces around that point.
        interior=q.mean(axis=0)
        for face in faces:
            a,b,c=q[face[:3]]
            normal=np.cross(b-a,c-a)
            normal/=np.linalg.norm(normal)
            if (a-interior)@normal<0: normal=-normal
            if abs(normal[2])<1e-5:continue
            coeff=(*normal,float(normal@a))
            if not any(np.allclose(coeff,e,atol=1e-6) for e in eq):eq.append(coeff)
    if not eq: eq=[(0,0,1,(hi[2]-lo[2])*.5),(0,0,-1,(hi[2]-lo[2])*.5)]
    out.put('6fIII',*center,*((hi-lo)*.5),len(outline),len(eq),int(group))
    out.array(np.c_[norms,depth])
    out.array(eq)

def navigation(data):
    # Share points and directed edges across every route in the island planner.
    # Direction matters at the ramps and on the one-way streets.
    drive=json.loads((source/'Drives.json').read_bytes())
    positions=np.array(drive['points_cm'],dtype=np.float64)*.01
    edge=set()
    ends=[set() for _ in drive['stops']]
    assert len(ends)==34
    for key,(_,_,chain) in drive['drives'].items():
        a,b=map(int,key.split('-')[:2])
        assert len(chain)>1 and min(chain)>=0 and max(chain)<len(positions)
        ends[b-1].add(chain[-1])
        edge.update(zip(chain,chain[1:]))
    assert all(ends) and np.isfinite(positions).all()
    assert all(a!=b for a,b in edge)
    data.put('3I',len(positions),len(edge),len(ends))
    data.array(positions)
    data.array(sorted(edge),'<u4')
    for name,vertices in zip(drive['stops'],ends):
        data.name(name.replace('Zayed Port · Marsa Mina', 'Marsa Mina'))
        data.put('I',len(vertices))
        data.array(sorted(vertices),'<u4')
    print(len(positions),'road points,',len(edge),'directed edges and',len(ends),'destinations')

def compile_map():
    data=File(WORK/'Islands.td')
    cars=[p for p in placements if interactive_car(p['asset'])]
    count=sum(len(h)*len(instances[k]) for k,h in shapes.items() if not interactive_car(k))
    starts=list(meta['starts'])
    # The authoring map has 17 starts and additional validated pedestrian views.
    # Keep the first 12 IDs stable for existing saves.
    with (source/'VisitorPoints.csv').open(encoding='utf-8-sig') as f:
        views={r['Name']:r for r in csv.DictReader(f)}
    for key in ('View_A1','View_C9','View_C6'):
        v=views[key]
        starts.append(dict(position=[float(v['UE_'+axis+'_cm']) for axis in 'XYZ'],yaw=float(v['Yaw_deg'])))
    assert len(starts)==20 and len(routes)==11
    data.put('4s4I',b'TDI6',count,len(cars),len(routes),len(starts))
    buildings=[]
    trees=[]
    ground=[]
    for name,pts,outline,faces in polyhedra():
        group=meta['assets'][name]['group']
        # On the atlas these two sloped gardens are walkable terrain. Other
        # group 27 shapes are buildings, some lower than the garden summits.
        hill=name in ('SM_AM_NorthGardenHill','SM_AM_SouthGardenHill')
        write_hull(data,pts,outline,faces,40 if hill else group)
        low=pts[:,2].min()
        top=pts[:,2].max()
        if name.startswith(('SM_AM_IslandBlock','SM_AM_ReemBlock','SM_AM_MinaShore','SM_AM_Beach','SM_AM_UpperPlaza')):
            ground.append(pts[outline])
        if group=='11':
            trees.append(pts.mean(axis=0))
        if group not in ('09','11','12','13','14','15','16','17','20','21','32','33') and top-low>4 and top>11 and low<12:
            buildings.append((top,pts[outline]))
    print(f'{count} fixed hulls, {len(cars)} original cars, {len(buildings)} footprints')
    for p in cars:
        kind=['PearlSedan','SlateSedan','GraphiteSUV','PearlSUV','Taxi'].index(p['asset'][6:])
        data.put('I5f',kind,*[v*.01 for v in p['position']],math.radians(p['yaw']),p['scale'][0])
    for r in routes:
        a=np.asarray(r['points_cm'])*.01
        data.put('3I',len(a),r['mode']=='drive',r['closed'])
        data.array(a)
    for start in starts:
        data.put('4f',*[v*.01 for v in start['position']],math.radians(start['yaw']))
    # Add thin surface patches on top of the general Reem collision slabs.
    # These follow the actual 10.6 cm difference between pavement and road.
    glb=city()
    patches=[]
    streets=[]
    parks=[]
    for m in glb.g['meshes']:
        key=m['name']
        rec=meta['assets'][key]
        if not any(k in rec['slots'] for k in ['M_AM_Road','M_AM_Lawn','M_AM_Limestone']):continue
        if rec['group'] in ('11','12','13','14','15','16','17'):continue
        for p in instances[key]:
            for mat,faces in surface_points(glb,m,p):
                if mat not in ('Lawn','Limestone','Road'):continue
                area=np.cross(faces[:,1]-faces[:,0],faces[:,2]-faces[:,0])
                keep=(np.abs(area[:,2])>.03) & (np.abs(area[:,2])>.8*np.linalg.norm(area,axis=1))
                if key.startswith(('SM_AM_ReemBlock','SM_AM_MinaShore')) and mat=='Limestone':
                    patches.extend(faces[keep&(abs(faces[:,:,2].mean(1)-2.56)<.008),:,:2])
                if mat=='Road': streets.extend(faces[keep])
                if mat=='Lawn': parks.extend(faces[keep])
    data.put('I',len(patches))
    data.array(patches)
    navigation(data)
    entries=json.loads((source/'Entrances.json').read_bytes())['entries']
    assert len(entries)==13
    data.put('I',len(entries))
    for e in entries:
        # The authored yaw faces into the building. Gameplay uses +X outward.
        data.put('6f',*[v*.01 for v in e['origin']],math.radians(e['yaw']+180),
                 e['width']*.005,e['height']*.01)
        assert len(e['leaves'])==2
        for leaf in e['leaves']:
            assert len(instances[leaf['asset']])==1 and meta['assets'][leaf['asset']]['group']=='31'
            data.name(leaf['asset'])
            for key in ('closed','open'):
                data.array(np.array(leaf[key])*.01)
    compile_surface(data,layout)
    data.close()
    (WORK/'Islands.td').replace(DATA/'Islands.td')
    print(len(patches),'sidewalk triangles')
    for poly in ground:shape(poly,'#364f5b')
    for poly in parks:shape(poly,'#22605b')
    for p in trees:point(p,2.6,'#24655e')
    for poly in streets:shape(poly,'#87a3ae')
    for top,poly in sorted(buildings,key=lambda p:p[0]):
        shape(poly,'#1e343f' if top<50 else '#142d3a','#496473')
    atlas.resize((DIM,DIM),Image.Resampling.LANCZOS).save(WORK/'Waterfront.png')
    from atlas import paint
    paint(layout)
if __name__=='__main__':compile_map()
