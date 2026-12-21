"""In-place, full-body sparring clips for the realistic rig, sampled at 30 Hz."""
from pathlib import Path
import math
import numpy as np
from scipy.spatial.transform import Rotation

WORK=Path(__file__).resolve().parents[1]/'.work'
data=np.load(WORK/'ajr-motion.npz')
rest=data['rest']
names=list(data['names'])
parents=data['parent']
index=names.index
p0=rest[:,:3,3]
P=lambda name:p0[index(name)]
I=np.eye(3)
def vec(*xyz):return np.asarray(xyz,dtype=float)
def unit(a):return a/max(1e-9,np.linalg.norm(a))
def turn(z=0,y=0,x=0):
    return Rotation.from_euler('ZYX',[z,y,x],degrees=True).as_matrix()
def swing(src,dst):
    src=unit(src);dst=unit(dst)
    cross=np.cross(src,dst)
    s=np.linalg.norm(cross)
    return Rotation.from_rotvec(unit(cross)*np.arctan2(s,src@dst)).as_matrix()
def basis(a,b):
    x=unit(a);z=unit(np.cross(a,b));y=np.cross(z,x)
    return np.stack([x,y,z],axis=1)
def ramp(t,l,r):
    a=max(0.,min(1.,(t-l)/(r-l)))
    return a*a*(3-2*a)
def pulse(t,a,b,c,d):
    return ramp(t,a,b)*(1-ramp(t,c,d))
def mix(a,b,x):return a+(b-a)*x

def frame(clip,k,count):
    t=k/count
    # Weight transfer starts before the wrist or foot extends. The guard
    # breathes over a 1.6 s loop. Other animations return to its first pose.
    breath=math.sin(t*math.tau) if clip=='Guard' else 0
    left=pulse(k,1,5,6,13) if clip=='Jab' else 0
    right=pulse(k,3,8,9,17) if clip=='Cross' else 0
    kick=pulse(k,6,11,12,19) if clip=='Kick' else 0
    raise_leg=pulse(k,0,7,17,24) if clip=='Kick' else 0
    recoil=pulse(k,0,4,5,13) if clip=='Recoil' else 0
    guard=pulse(k,0,5,24,29) if clip=='Cover' else 0
    fall=pulse(k,0,15,30,56) if clip=='Recover' else 0
    sit=pulse(k,23,36,42,58) if clip=='Recover' else 0
    fold=pulse(k,29,41,44,59) if clip=='Recover' else 0
    wind=pulse(k,0,3,3,8) if clip=='Cross' else 0
    lean=left+right
    yaw=14+18*left-49*right+8*wind-24*raise_leg-14*recoil-12*fall
    tilt=8+7*lean-19*raise_leg-22*recoil-89*fall+62*sit+6*guard
    shift=vec(-.015+.117*lean-.07*recoil-.055*fall+.126*fold,
              .006*breath-.095*raise_leg+.032*right,
              .865+.012*breath+.033*lean-.043*guard+.025*raise_leg-.042*recoil)
    if clip=='Recover':
        shift[2]=.865-.72*fall-.22*fold*(1-fall)
    D={n:I.copy() for n in names}
    loc={}
    def joint(name):
        if name not in loc:
            if name=='root':loc[name]=P(name)
            elif name=='pelvis':loc[name]=shift
            else:
                par=names[parents[index(name)]]
                loc[name]=joint(par)+D[par]@(P(name)-P(par))
        return loc[name]
    D['pelvis']=turn(.63*yaw,tilt*.53)
    for i in range(1,6):
        D['spine_0'+str(i)]=turn(yaw*(.6+.08*i),tilt*(.6+.08*i),3*right-4*left+7*raise_leg)
    for i,n in enumerate(('neck_01','neck_02','head')):
        D[n]=turn(yaw*(.46-.19*i)-14*recoil,tilt*(.77-.24*i)+i*(6*guard+3)-46*fall-12*recoil)
    def solve(keys,target,pole,rot1=I,rot2=I):
        a,b,c=keys
        pa,pb,pc=map(P,keys)
        l1=np.linalg.norm(pb-pa);l2=np.linalg.norm(pc-pb)
        ray=target-joint(a);axis=unit(ray)
        length=np.clip(np.linalg.norm(ray),abs(l1-l2)+.004,l1+l2-.003)
        along=(length**2+l1**2-l2**2)/(2*length)
        hinge=axis*along+unit(pole-axis*(axis@pole))*math.sqrt(max(0,l1*l1-along*along))
        D[a]=swing(rot1@(pb-pa),hinge)@rot1
        D[b]=swing(rot2@(pc-pb),axis*length-hinge)@rot2
        return joint(c)
    for side in (-1,1):
        s='_l' if side<0 else '_r'
        thigh,calf,foot,ball=[n+s for n in ('thigh','calf','foot','ball')]
        step=raise_leg if side==1 else 0
        ankle=vec(-.18*side,side*.187,.07554)
        ankle=mix(ankle,vec(.365+.47*kick,.116, .637+.377*kick),step)
        ankle=mix(ankle,vec(.72-.57*fold,side*.19,.084+.015*math.cos(3.7*side)),fall)
        ankle=mix(ankle,vec(-.18*side,.19*side,.07554),fold*(1-fall))
        bend=vec(1-step*.6,side*.15,.35+step+.9*fall)
        solve([thigh,calf,foot],ankle,bend)
        D[foot]=D[ball]=turn(11+side*10+18*step,-52*step-22*kick*(side==1)-74*fall*(1-fold))
        arm=left if side<0 else right
        cl,u,l,h=[n+s for n in ('clavicle','upperarm','lowerarm','hand')]
        D[cl]=D['spine_05']@turn(-side*(7+14*arm+12*guard),0,-3*side)
        wrist=vec(.232+.065*(side<0)+.012*breath,side*.164,1.335+.041*(side>0)+.008*breath)
        wrist=mix(wrist,vec(.799,side*.032,1.402),arm)
        wrist=mix(wrist,vec(.247,side*.098,1.489),guard)
        wrist=mix(wrist,vec(.08-side*.11,side*.374,1.21),raise_leg)
        wrist=mix(wrist,vec(.11,side*.365,1.264),recoil)
        wrist=mix(wrist,vec(-.29+.39*fold,.397*side,.124+.12*fold),fall)
        pole=vec(-.12,side*(.49+arm*.39),-1)
        shoulder=joint(u)
        base=turn(0,0,-side*39)
        hand=solve([u,l,h],wrist,pole,base,base)
        fore=unit(hand-joint(l))
        natural=unit(vec(.36,-side*.07,1))
        axis=unit(mix(natural,fore,.49+.51*max(arm,fall)))
        middle=P('middle_01'+s)-P(h)
        across=P('index_01'+s)-P('pinky_01'+s)
        up=unit(np.cross(axis,vec(0,side,0)))*side
        target=unit(mix(vec(1,0,-.26),up,arm))
        if abs(axis@target)>.91:target=up
        D[h]=basis(axis,target)@basis(middle,across).T
        for digit in ('index','middle','ring','pinky','thumb'):
            for j in (1,2,3):
                key=digit+'_0'+str(j)+s
                # Curl the fingers towards the palm while leaving the thumb outside.
                if digit=='thumb':
                    D[key]=D[h]@turn(side*(10+j*9),11-j*17)
                else:
                    angle=(55,133,188)[j-1]
                    direction=unit(P('middle_01'+s)-P(h))
                    toward=unit(vec(-.2,-side,.38))
                    hinge=unit(np.cross(direction,toward))
                    D[key]=D[h]@Rotation.from_rotvec(math.radians(angle)*hinge).as_matrix()
    out=rest.copy()
    for i,n in enumerate(names):
        out[i,:3,:3]=D[n]@rest[i,:3,:3]
        out[i,:3,3]=joint(n)
    assert np.isfinite(out).all() and np.max(abs(np.linalg.det(out[:,:3,:3])-1))<.001
    return out

poses={}
for key,length in [('Guard',48),('Jab',14),('Cross',18),('Kick',25),('Cover',30),('Recoil',14),('Recover',60)]:
    poses[key]=np.stack([frame(key,k,length) for k in range(length+1)])
    ends=poses[key][:,:,:3,3][:,[index('hand_l'),index('hand_r'),index('foot_l'),index('foot_r')]]
    print(key,length,'reach',np.round(ends[:,:,0].max(0),2),'feet min Z',ends[:,2:,2].min())
# The original bundled cabins used a small, wide-headed driver. Keep their
# steering rims in place and re-solve the supplied grip against those rims.
def seat(m):
    out=m.copy()
    def connect(bones,target):
        i,j,k=map(index,bones)
        a,b,c=m[[i,j,k],:3,3]
        axis=unit(target-a)
        along=np.linalg.norm(target-a)
        n1,n2=np.linalg.norm(b-a),np.linalg.norm(c-b)
        assert abs(n1-n2)<along<n1+n2
        x=(n1*n1-n2*n2+along*along)/(2*along)
        mid=a+x*axis+unit((b-a)-axis*((b-a)@axis))*math.sqrt(max(0,n1*n1-x*x))
        out[i,:3,:3]=swing(b-a,mid-a)@m[i,:3,:3]
        out[j,:3,:3]=swing(c-b,target-mid)@m[j,:3,:3]
        out[j,:3,3]=mid
        # Move the rest of each hand and foot as one connected hierarchy.
        for n in range(k,len(m)):
            anc=n
            while anc>k:anc=parents[anc]
            if anc==k:out[n,:3,3]+=target-c
    for side in ('_l','_r'):
        wrist=m[index('hand'+side),:3,3]
        finger=m[index('middle_01'+side),:3,3]
        hub=vec(0,0,.65)
        hand=hub+(finger-hub)/1.26-vec(0,0,.09)+(wrist-finger)
        connect(['upperarm'+side,'lowerarm'+side,'hand'+side],hand)
        ankle=m[index('foot'+side),:3,3].copy()
        ankle[0]=.752 if side=='_l' else .777
        ankle[2]=.484
        connect(['thigh'+side,'calf'+side,'foot'+side],ankle)
    return out
poses['Cockpit']=np.stack([seat(f) for f in data['Drive']])
np.savez(WORK/'ajr-combat.npz',**poses)
