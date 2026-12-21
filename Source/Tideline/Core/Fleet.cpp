#include "DriveGame.h"

namespace td {
bool DriveGame::visible(int i) const {
    if(page==Page::Garage||gridPreview())return i==loaner;
    if(gp.active())return i==loaner||(i>=gridIndex(1)&&!gp.cleared(i-gridIndex(1)+1));
    if(i==loaner)return job.active()||(race.active()&&race.info().vehicle>=0);
    if(cars[i].p.z<-40)return false;
    if(i>=trafficBegin&&cars[i].path>=0)return profile.cfg.traffic!=0&&!race.active();
    return true;
}

void DriveGame::gatherCars(){
    localCars.clear();
    carOrigin=center();
    for(int i=0;i<int(cars.size());++i){
        const auto& c=cars[i];
        if(i>=loaner||i==driving||c.loose>0||
           (std::abs(c.p.x-carOrigin.x)<320&&std::abs(c.p.y-carOrigin.y)<320))
            localCars.push_back(i);
    }
}
DriveGame::CarRange DriveGame::carsNear(V p) const {
    // The margin covers a traffic look-ahead of 36 m plus motion during
    // the maximum 0.2-second frame. Always retain moving vehicles.
    if(!localCars.empty()&&std::abs(p.x-carOrigin.x)<240&&std::abs(p.y-carOrigin.y)<240)
        return {localCars.data(),int(localCars.size())};
    return {nullptr,int(cars.size())};
}

Contact DriveGame::hitCars(V foot,float radius,float height,int ignore,bool arriving) const {
    Contact best;
    const bool restore=arriving&&(assignment()||(page==Page::PinPoint&&previousMenu==Page::Title));
    // The title and activities can move parked cars. A shortlist built from
    // their current positions would miss cars that return on arrival.
    const auto candidates=restore?CarRange{nullptr,int(savedCars.size())}:carsNear(foot);
    for(int n=0;n<candidates.count;++n){
        const int i=candidates[n];
        const Car& c=(restore||(arriving&&i==driving&&flying()))?savedCars[i]:cars[i];
        if(i==ignore||std::abs(c.p.x-foot.x)>4||std::abs(c.p.y-foot.y)>4||
           foot.z+.16f>=c.p.z+c.spec().height*c.scale||foot.z+height<c.p.z+.12f)continue;
        if(restore?(i==loaner||(c.path>=0&&!profile.cfg.traffic)):!visible(i))continue;
        const V f=dir(c.yaw),d=foot-c.p;
        const float x=d.dot(f),y=d.dot(f.right());
        const float a=c.spec().halfLength()*c.scale,b=c.spec().halfWidth*c.scale;
        V toward=f*(x-clamp(x,-a,a))+f.right()*(y-clamp(y,-b,b));
        float depth=radius-toward.length();
        if(toward.len2()<.000001f) {
            const float dx=a-std::abs(x),dy=b-std::abs(y);
            depth=radius+std::min(dx,dy);
            toward=dx<dy?f*signum(x):f.right()*signum(y);
        }
        if(depth>best.depth)best={toward.unit(),depth,15,i};
    }
    return best;
}

void DriveGame::settle(Car& c) const {
    const float z=world.floor(c.p+up(.34f));
    if(z>=0&&std::abs(z-c.p.z)<.46f)c.p.z=z;
    const V axle=dir(c.yaw)*(.5f*c.spec().base*c.scale);
    float front=world.floor(c.p+axle+up(.44f));
    float rear=world.floor(c.p-axle+up(.44f));
    c.pitch=(std::abs(front-rear)<.84f)?std::atan2(front-rear,axle.length()*2):0;
    c.roll=0;
}

bool DriveGame::clear(const Car& c,int ignore) const {
    const float end=c.spec().shape<4?1.37f:c.spec().halfLength()-c.spec().halfWidth;
    for(float f:{-end,0.f,end}){
        const V pos=c.local(f,0);
        const float width=c.spec().halfWidth*c.scale;
        if(std::abs(world.floor(pos+up(.42f))-pos.z)>.39f||
           world.obstacle(pos,width,c.spec().height*c.scale,.32f)||
           hitCars(pos,width,c.spec().height*c.scale,ignore))return false;
    }
    return true;
}

void DriveGame::placeCars() {
    cars.clear();
    cars.reserve(world.lots.size()+128);
    // A parking search can move at most 18 metres. One 32 m cell on each
    // side covers that movement, both bumpers and the aisle clearance.
    std::unordered_map<int,std::vector<int>> occupied;
    auto cellKey=[](V p){return int(std::floor(p.x/32))+4096*int(std::floor(p.y/32));};
    for(const auto& lot:world.lots){
        localCars.clear();
        carOrigin=lot.p;
        const int key=cellKey(carOrigin);
        for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
            auto nearbyCell=occupied.find(key+4096*y+x);
            if(nearbyCell!=occupied.end())
                localCars.insert(localCars.end(),nearbyCell->second.begin(),nearbyCell->second.end());
        }
        Car c;
        c.kind=lot.kind;c.scale=lot.scale;c.yaw=lot.yaw;c.p=lot.p;
        // Spread the new road models across both islands. Leave compact
        // spaces alone when a longer body would obstruct an adjacent bay.
        const unsigned slot=unsigned(cars.size());
        if(slot%13==4&&lot.scale>.9f){
            constexpr int variety[]={10,11,8,10,11,9};
            c.kind=variety[slot/13%std::size(variety)];
            // Leave a manoeuvring gap at both ends of a longer replacement.
            // A clear centre alone can still park its bumper against a facade.
            Car forward=c,back=c;
            forward.p=c.local(.46f,0);back.p=c.local(-.46f,0);
            if(!clear(c,-1)||!clear(forward,-1)||!clear(back,-1))c.kind=lot.kind;
        }
        settle(c);
        // Some of the original spaces share a lamppost, tree or shelter.
        // Search outwards from the authored centre for a free patch of ground.
        if(!clear(c,-1)){
            const Car parked=c;
            bool found=false;
            for(int ring=1;ring<=100&&!found;++ring) {
                const int n=12+ring;
                const float radius=ring*.18f;
                for(int j=0;j<n;++j){
                    c.p=parked.p+dir(parked.yaw+j*tau/n)*radius;
                    settle(c);
                    if(clear(c,-1)){found=true;break;}
                }
            }
            if(!found)c=parked;
        }
        occupied[cellKey(c.p)].push_back(int(cars.size()));
        cars.push_back(c);
    }
    localCars.clear();
    // The hero car is next to the driver's door at the boulevard start.
    const std::array<Parking,27> extras{{
        {{{142.05f,186.2f,10},-pi*.5f},5,1},
        {{{302.0f,164.6f,10},-pi*.5f},0,1},
        {{{129.9f,151,10},pi*.5f},2,1},
        {{{129.9f,111.5f,10},-pi*.5f},4,1},
        {{{-47.0f,186.7f,10.14f},-pi*.5f},6,1},
        {{{129.9f,34,10},-pi*.5f},3,1},
        {{{1240,701,2.46f},0},7,1},
        {{{1977,456,2.46f},-1.41f},1,1},
        {{{1876.53f,578.19f,2.46f},-1.27f},5,1},
        {{{141.7f,-420,2.4f},-pi*.5f},2,1},
        {{{2018,-920,2.46f},.44f},6,1},
        {{{172.43f,265.61f,10},0},7,1},
        {{{142.06f,-49,10},-pi*.5f},6,1},
        {{{141.7f,-174,10},-pi*.5f},4,1},
        {{{2131.02f,276.43f,2.46f},.398f},6,1},
        {{{2043.32f,703.44f,2.45f},-2.745f},1,1},
        {{{302.f,22.f,10},-pi*.5f},8,1},
        {{{129.9f,172.8f,10},-pi*.5f},9,1},
        {{{302.f,140.f,10},-pi*.5f},10,1},
        {{{129.9f,61.f,10},-pi*.5f},11,1},
        {{{129.9f,194.6f,10},-pi*.5f},12,1},
        {{{129.9f,83.f,10},-pi*.5f},13,1},
        // Lay-bys at the five new pedestrian approaches, clear of the GPS lanes.
        {{{-2264.46f,-1832.28f,2.45f},2.353f},10,1},
        {{{-1215.59f,-2999.18f,2.45f},.397f},6,1},
        {{{-1383.61f,-1254.48f,2.45f},2.104f},11,1},
        {{{-2038.57f,-1631.68f,2.45f},-.787f},8,1},
        {{{-1090.92f,-2979.49f,2.45f},2.484f},4,1}
    }};
    for(const auto& s:extras){
        Car c;c.p=s.p;c.yaw=s.yaw;c.kind=s.kind;
        settle(c);
        if(clear(c,-1))cars.push_back(c);
    }
    loaner=int(cars.size());
    cars.emplace_back();
    trafficBegin=int(cars.size());
    for(int j:{0,1}){
        const Route& r=world.tracks[j];
        const int count=int(r.length()/158);
        for(int i=0;i<count;i++){
            Car c;
            c.path=j;c.kind=(i*3+j*2)%5;
            if((i+3*j)%5==2){
                constexpr int variety[]={10,8,11,10,9,11};
                c.kind=variety[(i/5+2*j)%std::size(variety)];
            }
            c.travel=(i+.34f)*r.length()/count;
            const Pose at=r.along(c.travel);
            c.p=at.p;c.yaw=at.yaw;
            c.cruise=10+float((i*13+j*2)%9);
            c.speed=c.cruise;
            if(distance(c.p,world.starts[5].p)>34&&clear(c,-1))cars.push_back(c);
        }
    }
    savedCars=cars;
}

int DriveGame::nearby(V p,float reach) const {
    int id=-1;
    float best=reach;
    const auto candidates=carsNear(p);
    for(int n=0;n<candidates.count;++n){
        const int i=candidates[n];
        const Car& c=cars[i];
        if(i==driving||std::abs(p.x-c.p.x)>6||std::abs(p.y-c.p.y)>6||!visible(i)||std::abs(c.p.z-p.z)>1.5f)continue;
        V q=p-c.p;
        const V f=dir(c.yaw);
        float x=q.dot(f),y=q.dot(f.right());
        const float d=std::sqrt(sq(x-.1f)+sq(std::abs(y)-.93f)+sq(q.z));
        if(d<best&&std::abs(c.speed)<4.f&&world.cameraTrace(p+up(1),c.p+up(1),.12f)>.94f){
            id=i;best=d;
        }
    }
    return id;
}

bool DriveGame::exitSpot(const Car& c,int id,Pose& spot,float side) const {
    // Stand outside the arc of the 1.24 m front door when space permits.
    for(float x:{-.79f,-.6f,.13f,.83f,-1.54f,1.61f,-2.4f,2.4f}){
        for(float gap:{1.52f,1.35f,1.93f,2.22f,2.55f}){
            const V p=c.local(x,side*gap);
            const float z=world.floor(p+up(.42f));
            const V foot{p.x,p.y,z};
            if(z<.1f||std::abs(z-p.z)>.58f||world.obstacle(foot,.35f,1.94f,.33f)||
               hitCars(foot,.35f,1.94f,id)||world.cameraTrace(c.p+up(.95f),foot+up(.95f),.21f)<.98f)continue;
            spot={foot,wrap(c.yaw+side*pi*.42f)};
            return true;
        }
    }
    return false;
}

void DriveGame::use() {
    if(gp.active())return;
    if(interaction()||!live())return;
    if(job.active()&&job.stage==ParcelStage::Pickup){
        notify("Collect the parcel on foot",1.6f);return;
    }
    if(race.active()){
        notify(race.info().vehicle<0?"Finish this run on foot":"Finish the event in your car",1.5f);return;
    }
    if(drivingNow()){
        if(flying()){notify(usingPad?"Press RB to land before exiting":"Press T to land before exiting",2.f);return;}
        if(std::abs(car().speed)>2.1f||motor.airborne){notify("Slow down to get out",1.5f);return;}
        Car& c=car();
        float side=job.parked&&(job.drop-c.p).dot(dir(c.yaw).right())>0?1.f:-1.f;
        if(!exitSpot(c,driving,entryTo,side)){
            side=-side;
            if(!exitSpot(c,driving,entryTo,side)){notify("Move to a clear space",1.5f);return;}
        }
        c.openSide=side;c.speed=0;c.slip=0;c.stopping=true;
        entryFrom={c.local(.12f,side*.62f,.14f),c.yaw};
        leaving=true;entryPhase=0;
        if(showNora())passengerDoor(false);
        sound(Sfx::Open);
        if(c.spec().electric())sound(Sfx::PowerOff,.48f);
        return;
    }
    if(!hero.grounded||startJump>0)return;
    int id=nearby(hero.p);
    if(id<0){notify("Stand beside a stopped car",1.45f);return;}
    Car& c=cars[id];
    float side=(hero.p-c.p).dot(dir(c.yaw).right())<0?-1.f:1.f;
    Pose path;
    if(!exitSpot(c,id,path,side)) {
        if(!exitSpot(c,id,path,-side)){notify("Try another door");return;}
        side=-side;
    }
    c.openSide=side;c.speed=0;c.slip=0;c.spin=0;c.loose=0;c.path=-1;
    c.stopping=false;
    entryFrom={hero.p,hero.yaw};
    entryTo={path.p,c.yaw-side*pi*.5f};
    entering=id;entryPhase=0;
    if(showNora())passengerDoor(true);
    hero.velocity={};waveTime=0;
    sound(Sfx::Open);
}
void DriveGame::animateRide(float dt) {
    const bool out=leaving;
    Car& c=cars[out?driving:entering];
    if(!out&&entryPhase>=.35f&&showNora()&&!nora.doorPath.empty()&&nora.stalled<3.25f){
        hero.animate(Motion::Idle,std::fmod(worldClock,4.f),dt);
        return;
    }
    entryPhase=sat(entryPhase+dt/(out?.81f:.94f));
    const float t=entryPhase;
    c.door=smooth(out?t/.30f:(t-.105f)/.29f)*(1-smooth((t-.73f)/.27f));
    if(out) {
        hero.p=mix(entryFrom.p,entryTo.p,smooth((t-.16f)/.56f));
        hero.yaw=turn(entryFrom.yaw,entryTo.yaw,smooth(t/.64f)*(1-smooth((t-.75f)/.25f)));
        hero.fade=smooth((t-.23f)/.21f);
    } else {
        const float enter=smooth((t-.42f)/.36f);
        const float approach=.238f+.18f*sat(distance(entryFrom.p,entryTo.p)/2.65f);
        hero.p=mix(mix(entryFrom.p,entryTo.p,smooth(t/approach)),c.local(.1f,c.openSide*.68f,.12f),enter);
        hero.yaw=turn(entryFrom.yaw,entryTo.yaw,smooth(t/.48f));
        hero.fade=1-smooth((t-.5f)/.18f);
    }
    hero.animate(Motion::Walk,t*1.2f,dt);
    if(t>=1) {
        c.door=0;c.passengerDoor=false;entryPhase=0;
        sound(Sfx::Shut);
        if(out){
            driving=-1;leaving=false;hero.p=entryTo.p;hero.yaw=c.yaw;
            c.stopping=false;hero.grounded=true;
            safePosition=hero.p;safeYaw=hero.yaw;
            carTime=0;
        } else {
            driving=entering;entering=-1;motor={};carTime=0;
            startMotor();
            safePosition=c.p;safeYaw=c.yaw;
            turnIdle=2;entered=true;
            profile.garage|=1u<<c.kind;dirty=true;
            notify(c.spec().name,2.1f);
        }
        hero.fade=out?1:0;
    }
}

void DriveGame::startMotor(){
    radio.banner=5.5f;
    if(car().spec().electric()){
        motor.rpm=0;
        sound(Sfx::Ready,.78f,car().spec().tallRoof()?.91f:1.05f);
    }else sound(Sfx::Ignition,.95f,car().spec().tallRoof()?.81f:car().spec().shape==5?1.21f:1.f);
}
void DriveGame::traffic(float dt) {
    if(!profile.cfg.traffic||race.active())return;
    for(int i=trafficBegin;i<int(cars.size());++i){
        Car& c=cars[i];
        if(c.path<0)continue;
        const auto& path=world.tracks[c.path];
        const float ahead=distance2(center(),c.p);
        const bool close=ahead<sq(180);
        float target=c.cruise;
        if(close){
            const V f=dir(c.yaw);
            const float curve=std::abs(wrap(path.along(c.travel+15,4).yaw-c.yaw));
            target*=1-.65f*sat(curve);
            auto yieldTo=[&](V p,float clearance,float width){
                const V d=p-c.p;
                const float x=d.dot(f);
                if(x>-.02f&&x<34&&std::abs(d.z)<2&&std::abs(f.cross2(d))<width)
                    target=std::min(target,std::max(0.f,(x-clearance)*.7f));
            };
            if(!drivingNow())yieldTo(hero.p,4.6f,2.65f);
            if(showNora()&&!nora.seated)yieldTo(nora.actor.p,4.6f,2.1f);
            for(const auto& person:people)yieldTo(person.p,3.75f,1.47f);
            const auto candidates=carsNear(c.p);
            for(int n=0;n<candidates.count;++n){
                const int j=candidates[n];
                if(j==i||std::abs(cars[j].p.x-c.p.x)>36||std::abs(cars[j].p.y-c.p.y)>36||!visible(j))continue;
                yieldTo(cars[j].p,6.4f,2.33f);
            }
        }
        c.stopping=c.speed>target+.6f||target<1;
        c.speed=approach(c.speed,target,dt*(c.speed>target?11.f:3.25f));
        c.travel=std::fmod(c.travel+dt*c.speed,path.length());
        const Pose p=path.along(c.travel,2.8f);
        c.steer=wrap(p.yaw-c.yaw)*2;
        c.p=p.p;c.yaw=p.yaw;
        c.wheel=wrap(c.wheel+c.speed*dt/c.spec().tyre);
        c.lamps=profile.cfg.light==2;
        if(close)settle(c);
    }
}

void DriveGame::drive(float dt,const Input& in) {
    Car& c=car();
    const Tuning& spec=c.spec();
    const float speed=std::abs(c.speed);
    const float throttle=clamp(in.forward,-1,1);
    const float sport=spec.lowRoof()?1.f:spec.tallRoof()?0.f:.54f;
    const bool reverse=c.speed<-.35f;
    const bool counter=c.speed*throttle<-.15f;
    const float power=counter?0:std::abs(throttle);
    const bool electric=spec.electric();
    motor.overrun=std::max(0.f,motor.overrun-dt);
    if(!electric&&motor.load>.76f&&power<.08f&&speed>16&&motor.overrun==0){
        sound(Sfx::Surge,spec.lowRoof()?.47f:.23f,.89f+.18f*randomUnit());
        motor.overrun=1.15f;
    }
    motor.load=mix(motor.load,power,follow(electric?13.f:8.f,dt));
    float regen=electric&&power<.04f&&!motor.airborne?sat(speed*.25f)*(counter||in.brake?1.f:.68f):0.f;
    motor.regen=mix(motor.regen,regen,follow(11,dt));
    c.stopping=counter||in.brake||motor.regen>.39f;
    motor.braking=mix(motor.braking,c.stopping?1.f:0.f,follow(12,dt));
    const float traction=motor.airborne?.04f:1.f;
    const float previous=c.speed;
    if(in.brake||counter){
        const float brakes=(14.9f+1.34f*sport)*(.8f+.2f*motor.braking)*std::abs(throttle);
        c.speed=approach(c.speed,0,(in.brake?9.6f:brakes)*dt*traction);
    } else if(power>.015f) {
        const float response=electric?1.f+.067f*(1-sat(speed/12.f)):.92f+.08f*motor.load;
        const float force=spec.power*response*(throttle<0?.61f:1.f)*(motor.shiftTimer>0?.35f:1.f);
        const float cap=throttle<0?13.5f:spec.topSpeed;
        c.speed+=throttle*force*sat(1-sq(speed/cap))*dt*traction;
    } else c.speed=approach(c.speed,0,dt*(.85f+2.14f*motor.regen+.00165f*speed*speed)*traction);
    if(speed>.8f||power>0)c.speed-=std::sin(c.pitch-c.dive)*6.3f*dt*traction;
    c.speed=clamp(c.speed,-14,spec.topSpeed);
    const float sensitivity=1/(1+.00198f*speed*speed);
    const float rack=clamp(in.steer,-1,1)*(.53f*sensitivity+.036f);
    // A self-centring rack limits the initial jolt on a keyboard tap. A small
    // counter-steer follows the slip angle when releasing the handbrake.
    const float returnRate=std::abs(in.steer)<.03f?3.24f:1.68f+.46f*sport;
    const float counterSteer=!in.brake&&c.speed>6?clamp(motor.slipAngle*.16f,-.045f,.045f):0.f;
    const float demand=rack+counterSteer;
    const float rate=clamp((demand-c.steer)*29.f,-returnRate,returnRate);
    motor.steerRate=mix(motor.steerRate,rate,follow(44,dt));
    c.steer=approach(c.steer,demand,dt*std::abs(motor.steerRate));
    const float drift=in.brake?sat(speed/8):0.f;
    float desired=c.speed/spec.base*std::tan(c.steer)*(1+.59f*drift);
    float limit=std::min(1.62f,(14.8f*spec.grip+16*drift)/std::max(3.f,speed));
    desired=clamp(desired,-limit,limit);
    const float response=(8.9f+sport*1.64f)*(1.f-.27f*drift)*(1-.45f*motor.impact);
    motor.turnRate=mix(motor.turnRate,desired,follow(response*traction,dt));
    const float change=motor.turnRate*dt;
    c.yaw=wrap(c.yaw+change);
    // Preserve lateral momentum before applying tire grip in the car's new frame.
    const float lateral=c.slip*std::cos(change)-c.speed*std::sin(change);
    if(speed>2)c.speed=c.speed*std::cos(change)+c.slip*std::sin(change);
    const float grip=spec.grip*(1-.27f*sat(motor.braking*speed/30));
    c.slip=lateral*std::exp(-(11.5f-10.2f*drift)*grip*dt*traction);
    c.slip=clamp(c.slip,-13.f,13.f);
    const float squeal=std::max({drift,sat((std::abs(c.slip)-.93f)*.9f),counter?sat((speed-14)/20):0.f});
    motor.skid=mix(motor.skid,squeal*traction,follow(13,dt));
    const V f=dir(c.yaw);
    V velocity=f*c.speed+f.right()*c.slip;
    c.p+=velocity*dt;
    carContacts(driving,velocity,dt);
    c.speed=velocity.dot(f);c.slip=velocity.dot(f.right());
    motor.slipAngle=mix(motor.slipAngle,std::atan2(c.slip,std::max(5.f,std::abs(c.speed))),follow(7,dt));
    // Four contact patches keep the chassis aligned to sloping bridge decks.
    const float halfBase=.5f*spec.base*c.scale;
    auto ground=[&](float x,float side) {
        V p=c.p+f*x+f.right()*side;
        return world.floor(p+up(.36f+std::sin(c.pitch-c.dive)*x));
    };
    float z=ground(0,0);
    float fl=ground(halfBase,-.72f),fr=ground(halfBase,.72f);
    float rl=ground(-halfBase,-.72f),rr=ground(-halfBase,.72f);
    float front=std::max(fl,fr),rear=std::max(rl,rr);
    if(z>0){
        if(front<z-.7f)front=z;
        if(rear<z-.7f)rear=z;
        z=std::max(z,(front+rear)*.5f);
    }
    motor.vertical-=19.62f*dt;
    c.p.z+=motor.vertical*dt;
    if(z>0&&c.p.z-z<(motor.airborne?.015f:.28f)){
        if(motor.airborne&&motor.vertical<-2.45f){
            const float force=sat(-motor.vertical/8);
            sound(Sfx::Suspension,.32f+.61f*force,1.15f-.32f*force);
            motor.springRate=-.94f*force;
            motor.impact=std::max(motor.impact,.44f*force);
        }
        c.p.z=z;motor.vertical=0;motor.airborne=false;
    } else motor.airborne=true;
    const float slope=clamp(std::atan2(front-rear,2*halfBase),-.28f,.28f);
    float roll=clamp((std::max(fr,rr)-std::max(fl,rl))/1.45f,-.094f,.094f);
    const float accel=clamp((c.speed-previous)/dt,-16,12);
    // Damped suspension moves the sprung body independently from the tyres.
    const float road=mix(c.pitch-c.dive,motor.airborne?-.08f:slope,follow(10,dt));
    auto spring=[dt](float& value,float& rate,float target,float frequency){
        rate+=dt*(sq(frequency)*(target-value)-1.47f*frequency*rate);
        value+=dt*rate;
    };
    const float springHz=11.4f+sport*3.75f;
    const float dive=motor.airborne?0.f:accel*(.0037f-sport*.00135f);
    spring(c.dive,motor.pitchRate,dive,springHz);
    spring(c.heave,motor.springRate,0.f,springHz*1.16f);
    c.dive=clamp(c.dive,-.121f,.108f);c.heave=clamp(c.heave,-.074f,.063f);
    c.pitch=road+c.dive;
    motor.groundRoll=mix(motor.groundRoll,roll,follow(12,dt));
    const float lean=clamp(motor.turnRate*c.speed*(.0063f-sport*.0021f),-.116f,.116f);
    spring(c.roll,motor.rollRate,motor.groundRoll-lean,springHz);
    c.roll=clamp(c.roll,-.214f,.214f);
    c.wheel=wrap(c.wheel+c.speed*dt/(spec.tyre*c.scale));
    motor.shiftTimer=std::max(0.f,motor.shiftTimer-dt);
    const float normalized=speed/spec.topSpeed;
    const int next=reverse?-1:electric?1:std::min(6,1+int(normalized*6));
    if(next!=motor.gear&&motor.shiftTimer==0&&
       (next>motor.gear||next<0||motor.gear<0||normalized<(motor.gear-1)/6.f-.035f)){
        const bool down=next>0&&motor.gear>next;
        motor.gear=next;
        if(down)sound(Sfx::Downshift,.44f);
        if(next>1){motor.shiftTimer=spec.shape==5?.081f:.13f;if(!down)sound(Sfx::Shift,.48f);}
    }
    const float rpm=electric?.67f*motor.load+.33f*normalized:reverse?.18f+speed*.048f:.135f+.34f*sat(speed/8)+.39f*sat(normalized*6-(motor.gear-1))+.12f*motor.load;
    motor.rpm=mix(motor.rpm,sat(rpm),follow(11,dt));
    carTime+=dt;
    profile.metres+=std::abs(c.speed)*dt;
    if(motor.skid>.34f&&!motor.airborne&&speed>4) {
        fxDelay-=dt;
        if(fxDelay<=0){
            fxDelay=.045f;
            for(float s:{-.78f,.78f}){
                const V pos=c.local(-halfBase,s,.054f)+up(-std::sin(c.pitch)*halfBase);
                marks.push_back({pos-velocity*.058f,pos,.01f});
                particles.push_back({pos,up(.5f+randomUnit())+dir(tau*randomUnit())*.34f,.67f,.67f,.24f,false});
            }
        }
    }
}
}
