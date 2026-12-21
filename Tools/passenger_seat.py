"""A padded passenger seat sized to the animated child and the shared vehicle cabin."""
from math import cos,sin,pi
import numpy as np
from vehicles import Mesh
from assets import WORK

m=Mesh()

def pad(center,size,radius,mat):
    """Upholstered shell with rounded corners in the horizontal plane."""
    x,y,z=center
    a,b,h=np.array(size)*.5
    rings=[]
    for height,bevel in ((-h,.007),(-h+.009,0),(h-.01,0),(h,.007)):
        ring=[]
        for i,(u,v) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for j in range(4):
                t=(i+j/3)*pi/2
                ring.append([x+u*(a-radius)+cos(t)*(radius-bevel),
                             y+v*(b-radius)+sin(t)*(radius-bevel),z+height])
        if rings:
            p=rings[-1]
            for j in range(len(ring)):
                m.face([p[j-1],p[j],ring[j],ring[j-1]],mat,band=center)
        rings.append(ring)
    m.face(rings[-1],mat,[0,0,1])
    m.face(rings[0],mat,[0,0,-1])

# All heights relative to the passenger rig origin. The seat follows the
# suspension, including banking, in the same local space as the passenger.
pad((.023,0,.209),(.326,.395,.148),.052,'piano')
pad((.023,0,.278),(.328,.395,.021),.051,'slate')
pad((.022,0,.302),(.326,.392,.053),.052,'rubber')
pad((-.115,0,.499),(.068,.370,.420),.032,'rubber')
pad((-.133,0,.735),(.059,.321,.161),.028,'black')
for side in (-1,1):
    pad((-.048,.166*side,.481),(.174,.057,.341),.027,'rubber')
    pad((-.06,.137*side,.742),(.160,.052,.144),.025,'rubber')
    pad((-.06,.137*side,.813),(.157,.049,.022),.022,'slate')
    pad((.073,.174*side,.354),(.237,.047,.102),.023,'black')
    pad((.073,.174*side,.403),(.237,.046,.029),.022,'slate')
    # Continuous shoulder webbing and lap branches leading to the buckle.
    straps=[(-.097,.066,.666),(-.026,.066,.695),(.023,.065,.688),(.066,.063,.65),
            (.088,.055,.595),(.111,.039,.54),(.126,.011,.478),
            (.111,.076,.466),(.06,.147,.441),(.012,.170,.378)]
    for i,(a,b) in enumerate(zip(straps,straps[1:])):
        p=(a[0],side*a[1],a[2]);q=(b[0],side*b[1],b[2])
        if i<6:
            tangent=np.array(q)-p
            length=np.linalg.norm(tangent)
            f=tangent/length
            w=np.cross(f,[0,1,0])
            w/=np.linalg.norm(w)
            m.box((np.array(p)+q)*.5,(length+.004,.028,.008),'black',(f,np.cross(w,f),w))
        else:
            m.beam(p,q,.009,.032,'black')
m.box((.131,0,.48),(.020,.052,.045),'piano')
m.box((.143,0,.482),(.007,.031,.022),'red')

data={'SM_NoraSeat_'+key:value for key,value in zip('pnui',m.data())}
data['SM_NoraSeat_glass']=np.zeros(len(m.faces),dtype=np.int32)
np.savez(WORK/'nora/seat.npz',**data)
