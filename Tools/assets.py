"""Small readers/writers for the supplied GLBs. All simulation coordinates are UE metres."""
from pathlib import Path
import struct, json, os, zlib
import numpy as np
from PIL import Image

ROOT=Path(__file__).resolve().parent.parent
ART=Path(os.getenv('TIDELINE_ART',Path.home()/'project/3d-modeling'))
RAW=ROOT/'Raw'
DATA=ROOT/'Content/DriveData'
DESKTOP=ROOT/'Linux/Data'
WORK=ROOT/'.work'
for d in (WORK,DESKTOP,DATA,RAW/'Interface',RAW/'Vehicles'): d.mkdir(parents=True,exist_ok=True)

class File:
    def __init__(self,path):
        self.f=path.open('wb')
    def write(self,data):
        self.f.write(data)
    def put(self,fmt,*values):
        self.write(struct.pack('<'+fmt,*values))
    def array(self,data,dtype='f'):
        self.write(np.asarray(data,dtype).tobytes())
    def name(self,value):
        b=value.encode()
        self.put('I',len(b))
        self.write(b)
    def close(self):
        self.f.close()

class Glb:
    def __init__(self,path):
        with path.open('rb') as f:
            magic,v,total,n,kind=struct.unpack('<4sIII4s',f.read(20))
            assert magic==b'glTF' and v==2 and kind==b'JSON'
            self.g=json.loads(f.read(n))
            size,typ=struct.unpack('<I4s',f.read(8))
            assert typ==b'BIN\0'
            self.bin=memoryview(f.read(size))
            assert len(self.bin)==size and f.tell()==total
    def view(self,index):
        view=self.g['bufferViews'][index]
        offset=view.get('byteOffset',0)
        return self.bin[offset:offset+view['byteLength']]
    def read(self,index):
        a=self.g['accessors'][index]
        cols={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']]
        dt={5120:'i1',5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4'}
        fmt=dt[a['componentType']]
        if 'bufferView' in a:
            assert 'byteStride' not in self.g['bufferViews'][a['bufferView']]
            data=np.frombuffer(self.view(a['bufferView']),fmt,offset=a.get('byteOffset',0),count=cols*a['count']).reshape(-1,cols)
        else: data=np.zeros((a['count'],cols),fmt)
        if 'sparse' in a:
            s=a['sparse']
            def read_sparse(d,t,columns):
                return np.frombuffer(self.view(d['bufferView']),t,count=s['count']*columns,offset=d.get('byteOffset',0))
            data=data.copy()
            j=read_sparse(s['indices'],dt[s['indices']['componentType']],1)
            data[j]=read_sparse(s['values'],fmt,cols).reshape(-1,cols)
        return data

def city():
    return Glb(RAW/'Islands/Al_Maryah_ADGM.glb')

def interactive_car(name):
    return name in ('SM_AM_PearlSedan','SM_AM_SlateSedan','SM_AM_GraphiteSUV','SM_AM_PearlSUV','SM_AM_Taxi')

def pack_image(file,im,limit=1024,mode='RGB',pixelated=False):
    im=im.convert(mode)
    if limit: im.thumbnail((limit,limit),Image.Resampling.LANCZOS)
    raw=zlib.compress(im.tobytes(),2)
    file.put('5I',*im.size,len(mode),int(pixelated),len(raw))
    file.write(raw)

def indexed_mesh(file,pos,norm,uv,indices):
    vertices=np.empty(len(pos),[('p','<f4',3),('n','i1',4),('uv','<f4',2)])
    vertices['p']=pos
    vertices['n'][:,:3]=np.rint(np.clip(norm,-1,1)*127)
    vertices['n'][:,3]=0
    vertices['uv']=uv
    assert np.isfinite(pos).all() and np.isfinite(norm).all() and np.isfinite(uv).all()
    assert np.max(indices)<len(vertices)
    file.put('II',len(vertices),indices.size)
    file.write(vertices.tobytes())
    file.array(indices,'<u4')

def trs(p):
    a=np.deg2rad(p['yaw'])
    c,s=np.cos(a),np.sin(a)
    return np.array([[c,s,0],[-s,c,0],[0,0,1]])*np.array(p['scale'])[:,None],np.array(p['position'])*.01

def surface_points(glb,m,rec):
    mat,tr=trs(rec)
    for prim in m['primitives']:
        material=glb.g['materials'][prim['material']]['name'][5:]
        pos=glb.read(prim['attributes']['POSITION'])[:,[0,2,1]]@mat+tr
        yield material,pos[glb.read(prim['indices']).reshape(-1,3)]
