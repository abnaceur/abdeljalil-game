#include "DriveGame.h"

namespace td {
static unsigned digest(const std::uint8_t* ptr,size_t n) {
    unsigned h=2166136261u;
    for(size_t i=0;i<n;++i)h=(h^ptr[i])*16777619u;
    return h;
}
// Each version appends to the previous payload, ahead of the checksum.
static constexpr size_t originalTrials=7;
Bytes Profile::encode() const {
    Bytes b{'T','D','S',std::uint8_t(tournament.choice>=0?'7':'6')};
    auto write=[&b](auto x){
        const size_t offset=b.size();b.resize(offset+sizeof(x));
        std::memcpy(b.data()+offset,&x,sizeof(x));
    };
    for(int v:{cfg.sound,cfg.music,cfg.sensitivity,cfg.quality,cfg.light,cfg.traffic,cfg.units,cfg.invert})write(v);
    for(size_t i=0;i<originalTrials;++i)write(records[i]);
    write(places);write(garage);write(metres);write(lastPlace);
    for(float t:deliveries)write(t);
    write(clean);
    for(size_t i=originalTrials;i<records.size();++i)write(records[i]);
    write(int(cfg.showCompanion));
    write(islands);
    if(tournament.choice>=0){
        const auto& cup=tournament;
        write(cup.choice);write(cup.round);
        for(int v:cup.points)write(v);
        for(int v:cup.order)write(v);
        write(cup.bestLap);write(cup.bestFinish);write(cup.titles);write(int(cup.assist));
    }
    write(digest(b.data(),b.size()));
    return b;
}
bool Profile::decode(const Bytes& b) {
    if(b.size()<8)return false;
    const int version=b[3]-'0';
    if(version<2||version>7||std::memcmp(b.data(),"TDS",3)!=0)return false;
    Reader r(b.data()+4,b.size()-4);
    Profile next;
    next.cfg={r.count(10),r.count(10),r.count(10),r.count(2),r.count(int(daylight.size())-1),r.count(1),r.count(1),r.count(1)};
    for(size_t i=0;i<originalTrials;++i)next.records[i]=r.get<float>();
    next.places=r.count((1<<travelCount)-1);next.garage=r.count(garageMask);next.metres=r.get<float>();
    next.lastPlace=r.count((version>=6?placeCount:travelCount)-1);
    if(!isLandmark(next.lastPlace))return false;
    if(version>=3){
        for(float& t:next.deliveries){t=r.get<float>();if(!std::isfinite(t)||t<0)return false;}
        next.clean=r.count((1<<jobs.size())-1);
    }
    if(version>=4)
        for(size_t i=originalTrials;i<next.records.size();++i)next.records[i]=r.get<float>();
    if(version>=5)next.cfg.showCompanion=r.count(1)!=0;
    if(version>=6){
        next.islands=r.get<std::uint64_t>();
        if(next.islands>>districtCount)return false;
    }
    if(version>=7){
        auto& cup=next.tournament;
        cup.choice=r.count(int(formulas.size())-1);cup.round=r.count(int(rounds.size()));
        for(auto& v:cup.points)v=r.count(awards.front()*cup.round);
        for(auto& v:cup.order)v=r.count(gridSize-1);
        cup.bestLap=r.get<float>();cup.bestFinish=r.count(gridSize);
        cup.titles=r.count(1000000);cup.assist=r.count(1)!=0;
        if(!cup.valid())return false;
    }
    for(float t:next.records)if(!std::isfinite(t)||t<0)return false;
    const auto hash=r.get<unsigned>();
    if(!r.done()||!std::isfinite(next.metres)||next.metres<0||hash!=digest(b.data(),b.size()-4))return false;
    *this=next;
    return true;
}
int Profile::discovered() const {
    int total=0;
    for(unsigned n=places;n;n>>=1)total+=int(n&1u);
    for(auto n=islands;n;n>>=1)total+=int(n&1u);
    return total;
}
int Profile::medals() const {
    int total=0;for(float t:records)total+=t>0;return total;
}

float DriveGame::randomUnit() {
    rng=1664525u*rng+1013904223u;
    return float(rng>>8)/16777216.f;
}
bool DriveGame::load(const Bytes& data,const Bytes& save,const Bytes& backup) {
    if(!world.load(Reader(data)))return false;
    profile=Profile{};
    recovered=!profile.decode(save)&&profile.decode(backup);
    dirty=recovered;
    placeCars();prepareJobs();
    if(loaner<=int(world.lots.size())||cars[world.lots.size()].kind!=5)return false;
    showTitle();
    return true;
}
void DriveGame::showTitle(){
    gp={};
    race={};job={};driving=-1;available=-1;mapPin=-1;toastTime=0;
    cars=savedCars;
    const Pose start=world.starts[1];
    Car& featured=cars[world.lots.size()];
    featured.p=start.p;featured.yaw=start.yaw+1.98f;settle(featured);
    hero={};hero.p=featured.local(.38f,-1.57f);
    hero.p.z=world.floor(hero.p+up(.5f));hero.yaw=featured.yaw-.74f;
    showPage(Page::Title);
    resetMotion();updateCamera(0,{},true);
}
void DriveGame::sound(Sfx fx,float vol,float rate,float pan) {
    if(sounds.size()<96)sounds.push_back({fx,vol,rate,pan});
}
void DriveGame::notify(std::string msg,float duration) {
    toast=std::move(msg);toastTime=duration;
}
int DriveGame::nearestPlace(V p) const {
    float d=1e12f;
    int best=0;
    for(int i=0;i<placeCount;++i){
        if(isRoadStop(i))continue;
        const float d2=distance2(world.point(i),p);
        if(d2<d){best=i;d=d2;}
    }
    return best;
}
V DriveGame::destination() const {
    if(race.active()){
        const int n=std::min(int(race.gates.size())-1,race.next);
        return track().at(race.gates[n]);
    }
    if(job.active()){
        if(job.stage==ParcelStage::Pickup)return job.pickup;
        if(job.stage==ParcelStage::OnFoot)return job.drop;
        if(!drivingNow())return cars[job.vehicle>=0?job.vehicle:loaner].p;
        const auto& path=runs[job.id];
        if(job.progress+69.f<path.length()&&distance2(center(),job.park)>sq(75))
            return path.at(job.progress+clamp(std::abs(car().speed)*2.3f+25.f,38.f,95.f));
        return job.park;
    }
    return mapPin>=0?world.point(mapPin):V();
}
void DriveGame::startRoam(int place) {
    cars=savedCars;
    if(!isLandmark(place))place=5;
    mapPin=-1;freeTime=0;carTime=0;
    warp(place);
}
void DriveGame::warp(int index) {
    if(!isLandmark(index))return;
    Pose start=world.spawn(index);
    if(index==5)start.p={140.06f,188.62f,10};
    V spot;
    if(!landingSpot(start.p,spot,false)){notify("No clear ground at this location");return;}
    arrive({spot,start.yaw},index,mapName(index));
}
void DriveGame::arrive(Pose start,int place,const std::string& label){
    if(assignment()||(page==Page::PinPoint&&previousMenu==Page::Title))cars=savedCars;
    else {
        returnAircraft();
        if(drivingNow())car().speed=car().slip=car().steer=0;
    }
    race={};job={};gp={};driving=-1;available=-1;
    for(auto& c:cars){c.door=0;c.passengerDoor=false;if(c.path<0)c.stopping=false;}
    mapPin=-1;gps={};mapPreview={};freeTime=carTime=0;
    hero=ActorState{};hero.p=start.p;hero.yaw=start.yaw;
    const int index=place>=0?place:nearestPlace(hero.p);
    profile.lastPlace=index;
    if(place>=0||distance2(hero.p,world.point(index))<sq(23.f))profile.visit(index);
    dirty=true;
    showPage(Page::World);
    resetMotion();setView();
    if(place==5){viewYaw+=.26f;viewPitch=-.125f;updateCamera(0,{},true);}
    available=nearby(hero.p);
    if(recovered){
        notify("Progress restored from backup",4);
        recovered=false;
    }else notify(label);
}
void DriveGame::startRace(int index) {
    if(index<0||index>=int(events.size()))return;
    race={};job={};gp={};race.id=index;race.countdown=3.05f;
    cars=savedCars;
    mapPin=-1;toastTime=0;
    const auto& route=track();
    const float length=eventLength(index);
    const int count=std::max(3,int(std::ceil(length/(route.drive?113.f:length<125.f?8.f:36.f))));
    for(int i=1;i<=count;++i)race.gates.push_back(length*i/count);
    const Pose p=route.along(0);
    driving=-1;
    if(route.drive){
        driving=loaner;
        Car& c=car();c={};c.kind=race.info().vehicle;c.p=p.p;c.yaw=p.yaw;
        c.lamps=profile.cfg.light==2;settle(c);
    } else {
        hero={};hero.p=p.p;hero.yaw=p.yaw;
    }
    // A closed course removes any overlapping free-roam vehicles along its driving line.
    for(int i=0;i<loaner;++i){
        Car& c=cars[i];float error=0;
        if(std::abs(c.p.x-p.p.x)>length+10||std::abs(c.p.y-p.p.y)>length+10)continue;
        route.nearest(c.p,0,length,&error);
        if(error<(route.drive?4.5f:2.6f))c.p.z=-120;
    }
    showPage(Page::World);
    resetMotion();setView();
}
void DriveGame::recover() {
    if(gp.active()){recoverGrid();return;}
    if(interaction())return;
    Pose p{safePosition,safeYaw};
    if(job.active()){
        const auto& run=runs[job.id];
        if(drivingNow()){
            p=run.along(job.progress);
            for(float d:{0.f,-7.f,7.f,-15.f,15.f}){
                const Pose q=run.along(job.progress+d);
                Car test=car();test.p=q.p;test.yaw=q.yaw;
                if(clear(test,driving)){p=q;break;}
            }
        }else if(job.stage==ParcelStage::Pickup)p={job.pickup,run.along(0).yaw};
        else if(job.stage==ParcelStage::OnFoot)p={entryTo.p,(job.drop-entryTo.p).angle()};
        else {
            const Car& dispatch=cars[loaner];
            if(!exitSpot(dispatch,loaner,p,-1))exitSpot(dispatch,loaner,p,1);
        }
        job.seconds+=2;job.clean=false;
        notify("Job resumed   +2 s",1.9f);
    } else if(race.active()){
        const float at=race.next>0?race.gates[race.next-1]:0;
        p=track().along(at);
        race.progress=at;
        if(race.countdown<=0)race.seconds+=2;
        notify("Checkpoint restored   +2 s",1.9f);
    } else if(drivingNow()){
        // Prefer a mapped carriageway after leaving the road. Stay local on distant side roads.
        float best=240;
        for(const Route& r:world.tracks){
            if(!r.drive)continue;
            float error=0;
            float s=r.nearest(center(),0,r.length(),&error);
            if(error>=best)continue;
            for(float d:{0.f,-8.f,8.f,-17.f,17.f}){
                Pose q=r.along(s+d);
                Car test=car();test.p=q.p;test.yaw=q.yaw;
                if(clear(test,driving)){p=q;best=error;break;}
            }
        }
        notify("Back on the road",1.6f);
    } else {
        p=world.spawn(nearestPlace(center()));
        if(hitCars(p.p,.37f,1.95f,-1)){warp(nearestPlace(center()));return;}
        notify("Back on foot",1.6f);
    }
    if(drivingNow()){
        Car& c=car();c.deploy=0;c.p=p.p;c.yaw=p.yaw;c.speed=0;c.slip=0;c.steer=0;
        c.stopping=false;c.spin=c.loose=c.dive=c.heave=0;settle(c);
    }else {hero.p=p.p;hero.yaw=p.yaw;}
    resetMotion();setView();sound(Sfx::Confirm,.66f);
}
void DriveGame::finish() {
    float& best=profile.records[race.id];
    race.record=best==0||race.seconds<best;
    race.delta=best?race.seconds-best:0;
    if(race.record)best=race.seconds;
    race.medal=race.seconds<=race.info().gold?3:race.seconds<=race.info().silver?2:1;
    profile.lastPlace=nearestPlace(center());
    dirty=true;
    showPage(Page::Finish);sound(Sfx::Win);
}

void DriveGame::updateRace(float dt) {
    if(!race.active())return;
    race.seconds+=dt;
    const Route& r=track();
    float error=0;
    const float target=race.gates[race.next];
    const float prev=race.next?race.gates[race.next-1]:0;
    const float projection=r.nearest(center(),std::max(0.f,prev-15),target+8,&error);
    race.progress=clamp(projection,prev,target);
    race.error=error;
    const bool close=distance2(center(),r.at(target))<sq(r.drive?8.5f:3.5f);
    if(close||(projection>=target&&error<(r.drive?14.f:5.f))){
        race.lastSplit=race.seconds;
        if(++race.next==int(race.gates.size()))finish();
        else sound(Sfx::Gate,.86f,1+.04f*(race.next%4));
    }
}
void DriveGame::discover() {
    if(race.active())return;
    updatePin();
    const V p=center();
    const int index=nearestPlace(p);
    const float d=distance2(world.point(index),p);
    if(d<sq(23.f)){
        if(!profile.visited(index)) {
            profile.visit(index);dirty=true;
            notify(std::string("Discovered   /   ")+mapName(index),3);
            sound(Sfx::Discover);
        }
        profile.lastPlace=index;
    }
    if(distance2(p,safePosition)>sq(25.f)&&(!drivingNow()?hero.grounded:!motor.airborne)){
        safeTime+=.1f;
        if(safeTime>.5f&&world.floor(p+up(.18f))>.25f){
            safePosition=p;safeYaw=heading();safeTime=0;
        }
    }
}
void DriveGame::effects(float dt) {
    for(auto& fx:particles){
        fx.p+=fx.velocity*dt;fx.life-=dt;
        if(fx.spark)fx.velocity.z-=12*dt;else fx.size+=.59f*dt;
    }
    particles.erase(std::remove_if(particles.begin(),particles.end(),[](const Fx& f){return f.life<=0;}),particles.end());
    for(auto& m:marks)m.age+=dt;
    marks.erase(std::remove_if(marks.begin(),marks.end(),[](const Mark& m){return m.age>8;}),marks.end());
}
void DriveGame::simulate(float dt,const Input& input) {
    worldClock+=dt;
    if(gp.active()){
        advanceGrid(dt,input);
        return;
    }
    if(race.active()&&race.countdown>0){
        const int before=int(std::ceil(race.countdown));
        race.countdown=std::max(0.f,race.countdown-dt);
        const int after=int(std::ceil(race.countdown));
        if(before!=after)sound(after==0?Sfx::Go:Sfx::Count);
        if(!drivingNow())hero.animate(Motion::Idle,std::fmod(worldClock,4.f),dt);
        updateCompanion(dt);
        return;
    }
    float prevTime=simTime;
    simTime+=dt;
    if(!race.active())freeTime+=dt;
    if(int(simTime/12)!=int(prevTime/12))dirty=true;
    impactCooldown=std::max(0.f,impactCooldown-dt);
    motor.impact*=std::exp(-7*dt);
    motor.scrape*=std::exp(-11*dt);
    if(!looseCars.empty())simulateLoose(dt);
    traffic(dt);
    updateDoors(dt);
    if(interaction())animateRide(dt);
    else if(flying())fly(dt,input);
    else if(drivingNow())drive(dt,input);
    else walk(dt,input);
    updateCompanion(dt);
    updatePeople(dt);
    effects(dt);
    if(center().z<.12f||!center().finite()){
        if(resetDelay==0)sound(Sfx::Splash);
        resetDelay+=dt;
        if(resetDelay>.38f)recover();
    } else resetDelay=0;
    if(int(simTime*10)!=int(prevTime*10))discover();
    updateRace(dt);
    if(job.active())updateJob(dt);
}

void DriveGame::tick(float elapsed,const Input& in) {
    const float dt=clamp(elapsed,0,.20f);
    pageTime+=dt;uiTime+=dt;photoTime=std::max(0.f,photoTime-dt);
    usingPad=in.pad;
    if(in.pressed(Action::FullScreen))fullscreen=true;
    if(in.travel>=0&&in.travel<travelCount&&(page==Page::Title||(live()&&!assignment()&&!interaction()))){
        if(page==Page::Title)startRoam(in.travel);else warp(in.travel);
        sound(Sfx::Confirm);
        return;
    }
    if(!live()){
        if(page==Page::Title) {
            hero.animate(Motion::Idle,std::fmod(uiTime,4.f),dt);
            hero.blink=1-sat(std::abs(std::remainder(uiTime+.28f,3.63f))/.086f);
            if(showNora()){
                nora.actor.animate(Motion::Idle,std::fmod(uiTime+.9f,4.f),dt);
                nora.actor.blink=1-sat(std::abs(std::remainder(uiTime+1.44f,3.15f))/.085f);
            }
            updateCamera(dt,in);
        } else if(page==Page::Photo)updateCamera(dt,in);
        menuInput(dt,in);
        if(page==Page::Garage)garageView();
        if(gridPreview())previewFormula();
        return;
    }
    toastTime=std::max(0.f,toastTime-dt);
    if(in.pressed(Action::Pause)||in.pressed(Action::Back)){pause();return;}
    if(gp.active()){
        if(in.pressed(Action::Map)){gp.fullMap=!gp.fullMap;sound(Sfx::Select);return;}
        if(in.pressed(Action::Events)||in.pressed(Action::Jobs)||in.pressed(Action::Garage)){
            notify("Pause to leave the round",1.6f);return;
        }
    }
    if(in.pressed(Action::Jobs)&&!interaction()){menu(Page::Jobs,job.active()?job.id:suggestedJob());return;}
    if(in.pressed(Action::Events)&&!interaction()){menu(Page::Events,race.active()?race.id:0);return;}
    if(in.pressed(Action::Map)&&!interaction()){menu(Page::Map,mapPin>=0?mapPin:currentPlace());return;}
    if(in.pressed(Action::Garage)&&!interaction()){
        if(assignment())notify("Garage is available in free roam");
        else openGarage();
        return;
    }
    if(in.pressed(Action::Photo)&&!interaction()){menu(Page::Photo);return;}
    if(in.pressed(Action::Use)&&gp.active()){
        auto& assist=profile.tournament.assist;
        assist=!assist;dirty=true;
        notify(assist?"Race assist on":"Manual steering and braking",1.6f);
        sound(Sfx::Select);
    }else if(in.pressed(Action::Use)&&fight.lock<=0){
        use();
        if(interaction()){fight={};attack=Motion::Idle;}
    }
    if(in.pressed(Action::Recover)&&race.countdown<=0)recover();
    if(in.pressed(Action::Time)){
        cycleLighting(1);
        notify(daylight[profile.cfg.light],1.6f);sound(Sfx::Click,.65f);
    }
    radio.banner=std::max(0.f,radio.banner-dt);
    if(in.pressed(Action::Radio)){
        music=!music;sound(Sfx::Click);
        if(music&&drivingNow()&&profile.cfg.music)radio.banner=5.5f;
        else notify(!music?"Radio off":!profile.cfg.music?"Music muted in Settings":"Radio on",1.5f);
    }
    if(!gp.active()&&drivingNow()&&(in.pressed(Action::Prev)||in.pressed(Action::Next))){
        music=true;radio.skip(in.pressed(Action::Next)?1:-1);sound(Sfx::Click,.42f);
        if(!profile.cfg.music)notify("Music muted in Settings",1.5f);
    }
    if(in.pressed(Action::Camera)) {cameraMode=(cameraMode+1)%3;sound(Sfx::Click,.6f);}
    if(drivingNow()){
        if(in.pressed(Action::Flight)&&!interaction())toggleFlight();
        if(!gp.active()&&in.pressed(Action::Lights)){car().lamps=!car().lamps;sound(Sfx::Click);}
        if(!gp.active()&&in.pressed(Action::Horn))sound(car().spec().electric()?Sfx::ElectricHorn:Sfx::Horn,.8f,car().spec().tallRoof()?.83f:1.f);
    } else if(!interaction()){
        if(in.pressed(Action::Jump)&&race.countdown<=0&&fight.lock<=0)jumpBuffer=.145f;
        if(in.pressed(Action::Wave)&&hero.grounded&&fight.lock<=0){waveTime=2.8f;greet();}
        if(in.pressed(Action::Strike)||in.pressed(Action::Kick))beginStrike(in.pressed(Action::Kick));
    }
    // Keep horizontal motion under half a metre per substep.
    const float hz=drivingNow()&&car().kind>=8?180.f:128.f;
    int steps=std::max(1,int(std::ceil(dt*hz)));
    if(!gp.active())gatherCars();
    for(int i=0;dt>0&&i<steps&&live();++i)simulate(dt/steps,in);
    if(live())updateCamera(dt,in);
    localCars.clear();
}
}
