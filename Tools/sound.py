"""Build the stereo game bank with original Foley, score and licensed in-car music."""
from assets import *
import scipy.signal as dsp
from math import pi,tau
import wave
import subprocess

sr=44100
rng=np.random.default_rng(5826)
def time(d):return np.arange(round(d*sr))/sr
def hz(n):return 440*2**((n-69)/12.)
def tone(t,f,p=0):return np.sin(t*tau*f+p)
def noise(t,lo=40,hi=17000):
    y=dsp.sosfilt(dsp.butter(3,[lo,hi],'bandpass',fs=sr,output='sos'),rng.normal(size=len(t)))
    return y/(np.std(y)+1.e-8)
def env(t,rate,attack=.003):
    return np.exp(-rate*t)*(1-np.exp(-t/attack))
def glide(t,f,start,rate):
    return np.sin(tau*(f*t+(start-f)*(1-np.exp(-t*rate))/rate))
def delay(y,ms,gain=1):
    k=int(ms*sr*.001)
    return np.pad(y,(k,0))[:len(y)]*gain
def gainset(y,peak=.84):
    return y*(peak/(np.max(np.abs(y))+1e-10))
def effect(y):
    y-=y.mean()
    y[:38]*=np.linspace(0,1,38)
    y[-min(1100,len(y)):] *= np.linspace(1,0,min(1100,len(y)))
    return gainset(y)
def bell(notes,interval=.071,duration=.55):
    t=time(duration+len(notes)*interval)
    x=np.zeros_like(t)
    for i,n in enumerate(notes):
        f=hz(n)
        one=(tone(t,f)+tone(t,2*f+.9)*.21+tone(t,3*f-.4)*.12)*env(t,7,.006)
        x+=delay(one,interval*i*1000)
    return x+delay(x,88,.15)+delay(x,165,.08)
def one_shots():
    s=[]
    s.append(bell([79],.06,.23))
    s.append(bell([71,78]))
    s.append(bell([74,67]))
    for i in range(2):
        t=time(.385)
        heel=glide(t,84+i*4,224,36)*env(t,26,.002)
        coat=noise(t,680,6750)*env(t,23,.007)*.19
        scrape=noise(t,420,2150)*env(t,32,.014)*.23
        thud=noise(t,74,555)*env(t,24,.006)*.49
        s.append(heel+thud+coat+delay(scrape+.33*thud,72+i*12)+delay(heel,137,.127))
    t=time(.49)
    s.append(noise(t,220,1280)*env(t,11,.095)+.28*noise(t,2800,4600)*env(t,9,.044)+glide(t,330,86,2)*env(t,12,.017))
    s.append(glide(t,51,188,24)*env(t,19)+.7*noise(t,60,500)*env(t,16,.005)+.32*noise(t,880,4700)*env(t,29)+delay(noise(t,65,2000)*env(t,22),53,.56))
    t=time(.56)
    lock=noise(t,430,8300)*env(t,77)*.31+tone(t,375)*env(t,45)+.77*noise(t,97,468)*env(t,44)
    clunk=noise(t,34,285)*env(t,26)+glide(t,74,113,36)*env(t,19)
    s.append(lock+delay(lock,43,.59)+delay(clunk,135,.86)+delay(noise(t,391,1258)*env(t,11,.04),138,.18))
    s.append(noise(t,63,880)*env(t,28,.01)+delay(lock,43,.45)+delay(clunk,39,1.55)+delay(clunk,62,.38))
    t=time(1.32)
    start=noise(t,415,1448)*env(t,6,.053)*(1+.53*tone(t,28))
    rise=sum(glide(t,46*k,125*k,3)*(.66**k) for k in range(1,9))
    s.append(.32*start+delay(rise*env(t,1.65,.11),193,1.43)+.13*noise(t,43,114)*env(t,2,.16))
    t=time(.43)
    s.append(sum(tone(t,f*k)*(.64**k) for k in range(1,6) for f in (391,489))*(1-np.exp(-t*44))*np.exp(-np.maximum(0,t-.29)*40))
    t=time(1.08)
    crunch=(noise(t,55,370)*1.24+glide(t,44,120,25)+.37*noise(t,1200,7300))*env(t,12,.0014)
    for k in range(16):
        n=rng.uniform(420,2700)
        crunch+=delay((tone(t,n)*.31+noise(t,870,11100)*.18)*env(t,28),rng.uniform(14,317),rng.uniform(.2,.77))
    s.append(np.tanh(crunch*1.43)+delay(crunch,87,.24))
    s.append(bell([69],.065,.18))
    s.append(bell([81,88],.043,.58))
    s.append(bell([76,83],.054,.53))
    s.append(bell([62,69,74,77,81,86],.115,.95))
    t=time(1.69)
    s.append(noise(t,66,704)*env(t,4,.035)+noise(t,1380,7850)*env(t,3,.16)*(.41+.22*tone(t,8)))
    s.append(bell([67,74,78,83],.078,.88))
    t=time(.31)
    s.append(glide(t,52,188,44)*env(t,22)+noise(t,350,1893)*env(t,30)*.58)
    s.append(lock[:len(t)]*.5+delay(tone(t,594)*env(t,48),26))
    assert len(s)==20
    return [effect(a) for a in s]

def loop_noise(y):
    blend=min(3000,len(y)//8)
    a=np.linspace(0,1,blend)
    y[:blend]=y[:blend]*a+y[-blend:]*(1-a)
    return y[:-blend]
def field():
    t=time(17)
    sea=noise(t,160,1990)*(.23+.06*tone(t,.12)+.06*tone(t,.23))
    sea+=noise(t,35,281)*(.35+.1*tone(t,.26))
    sea+=noise(t,2000,8900)*(.125+.065*tone(t,.38))
    for a in (2.26,2.53,6.18,6.69,6.9,12,12.96):
        bird=glide(t,rng.uniform(1598,1859),rng.uniform(2902,3213),13)*env(t,12,.075)
        sea+=delay(bird,a*1000,1.07)
    return gainset(loop_noise(sea))
def motors():
    t=time(2)
    rumble=noise(t,45,121)*.16+noise(t,150,721)*.082+noise(t,1150,5000)*.028
    rumble*=1+.36*tone(t,46)
    m=round(sr*.035)
    rumble[:m]*=np.linspace(0,1,m)
    rumble[-m:]*=np.linspace(1,0,m)
    firing=t*46+.02*tone(t,1.5)+.012*tone(t,4)
    for i,a in enumerate([.68,1,.47,.35,.47,.19,.16,.13,.08,.09,.06,.06,.08,.046,.044],1):
        rumble+=a*np.sin(tau*i*firing+rng.uniform(0,tau))*(1+.12*tone(t,23))
    engine=gainset(np.tanh(rumble*.65))
    skid=loop_noise(.35*noise(t,1200,3530)+.24*noise(t,413,950)+
                    np.sin(tau*960*t+2.9*tone(t,14))*np.sin(tau*183*t+tone(t,7))+.07*noise(t,3600,12034))
    wind=loop_noise(.35*noise(t,60,405)+.16*noise(t,465,2630)+noise(t,1100,8820)*.04)
    car=loop_noise(1.43*noise(t,56,268)+.52*noise(t,680,3110)+tone(t,94)+.63*tone(t,181))
    return [engine,gainset(skid),gainset(wind),gainset(car)]

def music(drive):
    # A plucked melody over a four-chord ostinato. All notes and effects wrap on the bar.
    bpm=112 if drive else 88
    beat=60/bpm
    bars=24 if drive else 16
    n=round(sr*bars*4*beat)
    mix=np.zeros((n,2),np.float32)
    echo=np.zeros_like(mix)
    t=time(.58)
    kick=glide(t,47,176,43)*env(t,10,.002)+.096*noise(t,1190,6300)*env(t,140,.001)
    clap=noise(t,960,9100)*env(t,19,.0008)*.4+tone(t,199)*env(t,22)*.26
    clap+=delay(clap,17,.5)+delay(clap,27,.39)
    hat=noise(t,6400,14400)*env(t,48,.001)*.28
    openhat=noise(t,5500,12300)*env(t,16,.001)*.15
    def place(y,pos,gain,pan=0,fx=.0):
        start=round(pos*beat*sr)%n
        samples=np.array(y[:,None]*gain*[1-pan,1+pan],dtype=np.float32)
        end=min(n-start,len(y))
        mix[start:start+end]+=samples[:end]
        echo[start:start+end]+=samples[:end]*fx
        if end<len(samples):
            mix[:len(samples)-end]+=samples[end:]
            echo[:len(samples)-end]+=samples[end:]*fx
    notes={}
    def voice(kind,key,duration):
        if (kind,key,duration) in notes:return notes[(kind,key,duration)]
        f=hz(key)
        t=time(duration*beat)
        if kind=='pad':
            y=(tone(t,f)+.47*tone(t,f*1.004)+.24*tone(t,f*1.994)+.215*tone(t,f*3+.5))
            y*=np.maximum(0,np.sin(np.pi*t/t[-1]))**.64
        elif kind=='pluck':
            y=np.zeros_like(t)
            for i,a in enumerate((1.,.63,.22,.31,.105,.061,.043),1):
                y+=tone(t,i*f*(1+.000051*i*i),.3*i)*env(t,2.23+i*1.09,.003)
            y+=noise(t,2600,7800)*env(t,94,.001)*.073
            y+=.36*tone(t,f*1.005)*env(t,3.82)
        elif kind=='bass':
            y=(tone(t,f)+.35*tone(t,f*2)+.15*tone(t,f*3))*env(t,2.7,.018)
        else:
            y=np.sin(tau*f*t+tone(t,f*2)*env(t,4)*.71)*env(t,2.2,.02)
        y[-441:]*=np.linspace(1,0,441)
        notes[(kind,key,duration)]=y
        return y
    chords=[(38,[53,57,60,64]),(34,[53,57,62,65]),(41,[53,57,60,67]),(36,[52,55,58,62])]
    riff=[[74,77,76,72,69,65,69],[70,74,77,81,77,74,65],[69,72,76,77,79,81,72],[67,70,74,76,74,69,73]]
    for bar in range(bars):
        i=bar%4;b=bar*4
        bass,keys=chords[i]
        for j,k in enumerate(keys):place(voice('pad',k,5.1),b+j*.065-.23,.072,(-1)**j*.44,.25)
        beatOn=(bar<16 or bar>=20) if drive else (4<=bar<12)
        for j in range(4):
            if beatOn:
                if drive or j in (0,2):place(kick,b+j,.77 if drive else .52)
                if j in (1,3):place(clap,b+j+.012,.45 if drive else .31,.055,.15)
                place(hat,b+j+.253,.39,.28)
                place(openhat,b+j+.5,.6,-.28,.18)
                if drive:place(hat,b+j+.766,.34,.43)
            elif j==0:place(kick,b,.34)
        for j,offset in enumerate([0,1.49,2.46,3.5] if drive else [0,2.5]):
            key=bass+(12 if j in (1,3) else 0)
            place(voice('bass',key,1.34),b+offset+.014,.39 if drive else .24)
        for j,v in enumerate([.04,.748,1.48,2.0,2.53,3.242,3.73]):
            if (j+bar)%5==0 and j!=0:continue
            if not drive and j%3==1:continue
            if drive and 16<=bar<20 and j>2:continue
            k=riff[i][j]
            if (bar//4)%2:k=riff[i][(j+3)%7]
            if bar%8==7 and j==6:k=73
            if drive and bar>=8 and bar<16:k+=12 if j in (1,5) else 0
            place(voice('pluck',k,1.63),b+v,float(rng.uniform(.118,.173)),.17*(-1)**j,.62)
        if (bar//4)%2:
            for j in (0,1,2):
                place(voice('ep',keys[-1]+(0 if j<2 else 7),2.19),b+j*1.5,.131,-.32,.65)
    for interval,gain,other in [(.75,.4,1),(1.5,.175,0),(2.25,.091,1),(.127,.089,1)]:
        mix+=gain*np.roll(echo[:,::-1] if other else echo,round(interval*beat*sr),axis=0)
    return gainset(np.tanh(mix*1.09),.91)

# Sound order is shared with Sfx and Mixer::Loop. The older effects and radio tracks
# retain their original random stream, even as new layers are added.
def detail_effects():
    t=time(1.52)
    def hum(notes,decay=4.6):
        return sum((tone(t,hz(k))+.18*tone(t,hz(k)*2+.8))*env(t,decay,.049)
                   for k in notes)/len(notes)
    def latch(f):
        return (.64*glide(t,66,f,44)+.54*noise(t,110,860)+.18*noise(t,1000,4200))*env(t,26,.002)
    awake=.23*latch(203)+delay(hum([62,69]),98)+delay(hum([74,78,81]),235,.69)
    off=.54*hum([78,74],7)+delay(hum([69,62],5),130,.76)+delay(latch(157),512,.19)
    # Sliding servo pairs and a pitch sweep under the sound of air passing the blades.
    servo=glide(t,175,640,4)*env(t,4,.053)+noise(t,374,1680)*env(t,4,.065)*.38
    fan=(glide(t,146,31,2.7)+.48*glide(t,292,62,2.7))*env(t,1.97,.236)
    lift=.39*latch(173)+.33*servo+delay(servo,136,.26)+1.14*fan+noise(t,77,880)*env(t,2.95,.34)
    fold=.51*servo+.44*glide(t,39,185,3)*env(t,3,.06)+delay(latch(129),486,.68)
    pad=1.2*latch(147)+delay(latch(122),47,.56)+.32*noise(t,100,1030)*env(t,10,.048)
    slide=(.54*glide(t,149,370,2.7)+noise(t,140,490)*.44+.18*noise(t,1040,5700))*env(t,4,.17)
    slide+=.11*latch(310)+delay(latch(167),657,.12)
    chime=hum([76,88],5)+delay(hum([71,83],4),235)
    stone=[]
    for i in range(2):
        sole=(.67*glide(t,116,390,33)+.52*noise(t,180,1370)+.27*noise(t,1750,5970))*env(t,34,.0018)
        toe=delay(.6*sole+noise(t,710,5800)*env(t,24,.012)*.22,62+i*14)
        stone.append((sole+toe+delay(sole+toe,105,.26)+delay(sole+toe,164,.15))[:sr//2])
    blip=glide(t,41,164,4)*env(t,6,.039)+.48*glide(t,82,328,4)*env(t,7,.015)+.27*latch(177)
    hiss=(noise(t,1110,5720)+.42*noise(t,174,1010))*env(t,8,.018)*(1+.4*tone(t,16))
    rattle=0.
    for _ in range(8):
        rattle+=delay(latch(rng.uniform(186,360)),rng.uniform(0,231),rng.uniform(.06,.6))
    horn=sum((tone(t,f)+.32*tone(t,2*f)+.16*tone(t,f*3)) for f in [328.5,493.5,659])
    horn*=np.minimum(1,t*43)*np.exp(-np.maximum(0,t-.35)*11)
    return [effect(y) for y in (awake,off,lift,fold,pad,slide,chime,*stone,blip[:sr//2],hiss[:sr//2],rattle[:sr//2],horn[:sr])]

def detail_loops():
    def cyclic(y,peak=.88):
        # Include the endpoint so the mixer's interpolator wraps exactly.
        return gainset(np.concatenate((y,y[:1])),peak)
    t=time(2)
    def soft_noise(lo,hi):
        return loop_noise(noise(time(2+3000/sr),lo,hi))
    def exhaust(rate,weights):
        phase=rate*t+.037*tone(t,1.5)+.014*tone(t,6)
        harmonics=sum(v*np.sin(tau*(i+1)*phase+rng.uniform(0,tau)) for i,v in enumerate(weights))
        pulses=1+.22*tone(t,rate*.5)+.14*tone(t,rate*.25)
        combustion=.25*soft_noise(49,185)+.12*soft_noise(250,710)+.039*soft_noise(1200,3500)
        return cyclic(np.tanh(.53*(harmonics+combustion)*pulses))
    eight=exhaust(44,[1,.68,.63,.24,.4,.28,.18,.19,.08,.12,.043,.05])
    twelve=exhaust(72,[.73,.93,.35,.58,.27,.22,.21,.145,.11,.096,.061,.058,.038,.03,.021])
    def stereo(left,right):return np.column_stack([left,right])
    # Two offset electric motors, with a quiet PWM harmonic and a filtered gearbox.
    def motor(side):
        a=tau*(126+.5*side)*t+.073*tone(t,6)
        return .72*np.sin(a)+.51*np.sin(2*a+.4)+.17*np.sin(4*a)+.049*np.sin(9*a)+.068*soft_noise(84,440)
    electric=cyclic(stereo(motor(0),motor(1)))
    regen=cyclic(.72*tone(t,239)+.42*tone(t,477.5)+.12*tone(t,718)+.26*soft_noise(130,970))
    def duct(f):
        beat=1+.32*tone(t,f*.5)+.11*tone(t,2)
        return ((.51*tone(t,f)+.64*tone(t,2*f)+.27*tone(t,6*f)+.084*tone(t,12*f))*beat+
                .32*soft_noise(46,318)+.17*soft_noise(323,1720))
    fan=cyclic(stereo(duct(39),duct(41)))
    def stream():
        return (.62*soft_noise(54,297)+.44*soft_noise(290,1750)+.15*soft_noise(1800,6900))*(.83+.15*tone(t,3))
    thrust=cyclic(stereo(stream(),stream()))
    def tread():
        return .6*soft_noise(83,287)+.34*soft_noise(340,760)+.19*soft_noise(1200,5420)+.14*tone(t,75)
    tyres=cyclic(stereo(tread(),tread()))
    reverse=cyclic((.47*tone(t,392)+.25*tone(t,588)+.34*tone(t,196))*(.23+.77*(.5+.5*tone(t,2))**2))
    def air():
        return .28*soft_noise(30,120)+.51*soft_noise(186,642)+.17*soft_noise(672,1890)+.16*tone(t,99.5)
    foyer=cyclic(stereo(air(),air()))
    passby=cyclic(.54*soft_noise(57,255)+.27*soft_noise(400,1860)+.56*tone(t,71)+.24*tone(t,142))
    return [eight,twelve,electric,regen,fan,thrust,tyres,reverse,foyer,passby]

def impact_effects():
    # Distinct contact materials. The initial transient locates the hit, the
    # lower pitched tail gives weight. Wheel chirps and motor beds stay live.
    t=time(1.14)
    def body(mass,ring):
        return (glide(t,mass,4*mass,50)*env(t,13)+.47*noise(t,49,229)*env(t,11)
                +.31*noise(t,240,ring)*env(t,24)+.34*noise(t,1200,9200)*env(t,77,.0003))
    def shell():
        return sum(tone(t,f)*env(t,d) for f,d in [(192,15),(491,12),(875,12),(1175,22),(1401,10),(2470,17)])*.13
    def fragments(cutoff,delay_ms):
        bits=0
        for ms in delay_ms:
            bits+=delay(noise(t,cutoff,cutoff*4)*env(t,58,.0008),ms,32/(50+ms))
        return bits
    panel=body(49,1757)+shell()+fragments(1470,[12,21,48,85,144,175,202,286,306,406,508,689])
    rail=.81*body(93,2842)+shell()*1.35+delay(shell(),83,.55)+delay(shell(),182,.43)
    concrete=body(43,1260)*1.2+fragments(475,[55,106,136,162,241,334,465,568])
    timber=body(72,980)+fragments(729,[17,32,43,49,86,98,137,157,228,389])
    timber+=delay(.49*glide(t,152,478,20)*env(t,13),38)
    spring=.76*body(40,640)+delay(.55*body(88,1551),99)
    soft=body(59,379)*.9+delay(.71*noise(t,196,2400)*env(t,20),34)
    # Clothing, stance and padded unarmed contact. No vocal recordings.
    t=time(.49)
    cloth=noise(t,290,2100)
    sweep=cloth*np.exp(-310*(t-.133)**2)+1.3*noise(t,57,487)*np.exp(-270*(t-.15)**2)
    punch=body(81,870)+.31*noise(t,1300,9000)*env(t,100,.0007)+delay(.23*cloth*env(t,17),13)
    kick=body(52,1430)+delay(body(128,1900)*.46,32)+delay(.41*cloth*env(t,22),52)
    block=body(138,986)+delay(.74*body(86,1153),55)+.39*cloth*env(t,15)
    tumble=body(55,410)+delay(.58*body(85,1428),90)+delay(.41*cloth*env(t,13),98)
    return [effect(y) for y in [panel,rail,concrete,timber,spring,soft,sweep,punch,kick,block,tumble]]

def scrape():
    t=time(2.52)
    scrape=(noise(t,530,3850)+.64*noise(t,92,370))*(.87+.21*tone(t,15.48)+.14*tone(t,111.5))
    ring=tone(t,1213,1.51*tone(t,6.8))+.51*tone(t,2836,.92*tone(t,7.2))
    return gainset(loop_noise(scrape+.56*ring))

def soundtrack(filename):
    # No network or platform decoder is needed at play time. Preserve the
    # stereo mix and normalize integrated loudness across disparate masters.
    cmd=['ffmpeg','-v','error','-threads','1','-i',str(RAW/'Radio'/filename),'-map','0:a:0',
         '-af','loudnorm=I=-15:LRA=11:TP=-1.5','-ar',str(sr),'-ac','2','-f','s16le','pipe:1']
    return np.frombuffer(subprocess.check_output(cmd),'<i2').reshape((-1,2))

def main():
    shots=one_shots()
    loops=motors()+[field(),music(False),music(True)]
    shots.extend(detail_effects())
    loops.extend(detail_loops())
    assert len(shots)==33 and len(loops)==17
    shots.extend(impact_effects())
    loops.append(scrape())
    radio=['freeway_fumes_0.mp3','allnightroad_0.mp3','hot_roadway_bpm160_0.ogg']
    files=shots+loops
    out=File(WORK/'Sound.td')
    out.put('4sII',b'TDS1',sr,len(files)+len(radio))
    for i,y in enumerate(files):
        pcm=np.rint(np.clip(y,-1,1)*32767).astype('<i2')
        channels=1 if pcm.ndim==1 else 2
        assert 0<np.max(abs(pcm))<32767
        out.put('II',channels,len(y))
        out.write(pcm.tobytes())
        print(i,round(len(y)/sr,3), 's',round(np.max(abs(y)),3),round(np.sqrt(np.mean(y**2)),3))
        if i in (len(shots),len(shots)+5,len(shots)+6):
            with wave.open(str(WORK/f'clip{i}.wav'),'wb') as demo:
                demo.setparams((channels,2,sr,0,'NONE','NONE'))
                demo.writeframes(pcm.tobytes())
    for song in radio:
        pcm=soundtrack(song)
        assert sr*90 < len(pcm) < sr*235
        out.put('II',2,len(pcm))
        out.write(pcm.tobytes())
        print(song,len(pcm),len(pcm)/sr,'s',np.max(abs(pcm)),np.std(pcm),np.std(pcm[:sr*3]))
    out.close()
    (WORK/'Sound.td').replace(DATA/'Sound.td')
if __name__=='__main__':main()
