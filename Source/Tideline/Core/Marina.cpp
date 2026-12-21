#include "Marina.h"
#include "DriveGame.h"

namespace td {
namespace {
struct SurveyPoint {int at,x,y,z,left,right;};
#include "MarinaLine.inl"
constexpr int lapSize=int(circuitLength);
constexpr float bodyMargin=1.12f;
constexpr float stopRate=19.f;
constexpr float cornerGrip=18.8f;
float wrapLap(float distance){
    return distance-circuitLength*std::floor(distance/circuitLength);
}
struct Lap {
    std::array<CircuitPoint,lapSize> line;
    Lap(){
        // Work in local metres until we have tangents. Computing derivatives
        // 22 km from the origin would introduce noticeable steering noise.
        for(int i=0;i<lapSize;++i){
            const float station=wrapLap(i+finishStation)*1000;
            const auto* next=std::upper_bound(std::begin(survey),std::end(survey),station,
                [](float d,const SurveyPoint& s){return d<s.at;});
            const auto& a=next[-1];
            const bool last=next==std::end(survey);
            const auto& b=last?survey[0]:*next;
            const float f=(station-a.at)/((last?lapSize*1000:b.at)-a.at);
            auto sample=[f](int l,int r){return (l+(r-l)*f)*.001f;};
            auto& point=line[i];
            point.p={sample(a.x,b.x),sample(a.y,b.y),sample(a.z,b.z)};
            point.left=sample(a.left,b.left);
            point.right=sample(a.right,b.right);
        }
        for(int i=0;i<lapSize;++i){
            V tangent=line[(i+3)%lapSize].p-line[(i+lapSize-3)%lapSize].p;
            line[i].yaw=tangent.angle();
            line[i].pitch=std::atan2(tangent.z,tangent.xy().length());
        }
        for(int i=0;i<lapSize;++i){
            auto& point=line[i];
            point.bend=wrap(line[(i+3)%lapSize].yaw-line[(i+lapSize-3)%lapSize].yaw)/6;
            point.p+=marinaOrigin;
            point.pace=std::sqrt(cornerGrip/std::max(.001f,std::abs(point.bend)));
        }
        // Back-propagate corner speeds across the timing line. Each step
        // leaves a metre to brake, using v^2 = u^2 + 2as.
        for(int i=2*lapSize-1;i>=0;--i){
            auto& here=line[i%lapSize];
            here.pace=std::min(here.pace,std::sqrt(sq(line[(i+1)%lapSize].pace)+2*stopRate));
        }
    }
};
void placeRacer(Car& car,const Racer& racer,const CircuitPoint& point){
    car.p=point.offset(racer.offset);
    car.yaw=wrap(point.yaw+std::atan2(racer.lateral,std::max(13.f,car.speed)));
    car.pitch=point.pitch;
}
}
CircuitPoint marinaPoint(float metres){
    static const Lap route;
    const float s=wrapLap(metres);
    const int i=int(s)%lapSize;
    const float w=s-int(s);
    const auto& a=route.line[i];
    const auto& b=route.line[(i+1)%lapSize];
    return {mix(a.p,b.p,w),turn(a.yaw,b.yaw,w),mix(a.pitch,b.pitch,w),mix(a.bend,b.bend,w),
            mix(a.left,b.left,w),mix(a.right,b.right,w),mix(a.pace,b.pace,w)};
}
int marinaTurn(float metres,float& until){
    constexpr int stations[]={1106,1360,1540,1775,2144,3352,3425,3648,4444,4833,5061,5103,5217,43,346,538};
    const float progress=wrapLap(metres);
    for(int i=0;i<int(std::size(stations));++i){
        until=wrapLap(stations[i]-finishStation)-progress;
        // Keep the current instruction visible through the apex.
        if(until>=-16.f){until=std::max(0.f,until);return i+1;}
    }
    until=circuitLength+stations[0]-finishStation-progress;
    return 1;
}

bool Tournament::valid() const {
    if(choice<0||choice>=int(formulas.size())||round<0||round>int(rounds.size()))return false;
    if(!std::isfinite(bestLap)||bestLap<0||bestFinish<0||bestFinish>gridSize||titles<0||titles>1000000)return false;
    if((round>0&&bestLap<=0)||(round==int(rounds.size())&&!bestFinish)||(titles&&bestFinish!=1))return false;
    Grid sorted=order;
    std::sort(sorted.begin(),sorted.end());
    if(sorted!=driverIds)return false;
    int budget=0;
    for(int i:driverIds){
        if(points[i]<round*awards.back()||points[i]>round*awards.front())return false;
        budget+=round*awards[i]-points[i];
    }
    return budget==0;
}
Grid Tournament::standings() const {
    Grid sorted=order;
    std::stable_sort(sorted.begin(),sorted.end(),[this](int a,int b){return points[a]>points[b];});
    return sorted;
}

void DriveGame::openMissions(){
    showroom={camera,hero,cars[loaner],driving,available};
    menu(Page::Missions);
    driving=-1;available=loaner;hero.fade=0;
    previewFormula();
}
void DriveGame::closeMissions(){
    camera=showroom.camera;hero=showroom.avatar;cars[loaner]=showroom.vehicle;
    driving=showroom.driving;available=showroom.available;
    showPage(previousMenu,previousSelection);
}
void DriveGame::previewFormula(){
    const bool picking=page==Page::Formula;
    const int choice=picking?selected:std::max(0,profile.tournament.choice);
    auto& c=cars[loaner];
    c={};c.kind=firstFormula+choice;
    const auto point=marinaPoint(-31.25f);
    c.p=point.offset(-1.2f);c.yaw=point.yaw;c.pitch=point.pitch;
    hero.p=c.p;
    const float sweep=std::sin(uiTime*.225f);
    const float angle=(picking?-1.04f:-.68f)+sweep*.12f;
    const float radius=picking?9.75f:11.f;
    camera.eye=c.local(radius*std::cos(angle),radius*std::sin(angle),picking?1.84f:1.48f);
    const V delta=c.local(.1f,0,.48f)-camera.eye;
    camera.yaw=wrap(delta.angle()-(picking?.183f:.208f));
    camera.pitch=std::atan2(delta.z,delta.xy().length())+.015f;
    camera.fov=31;
}
void DriveGame::startGrandPrix(int choice){
    Tournament& cup=profile.tournament;
    if(choice< -1||choice>=int(formulas.size()))return;
    if(choice>=0){
        cup.choice=choice;cup.round=0;cup.order=driverIds;cup.points={};
    }
    if(!cup.pending())return;
    race={};job={};gps={};mapPreview={};mapPin=-1;toastTime=0;
    gp={};gp.round=cup.round;gp.laps=gp.round==2?2:1;
    gp.order={1,2,3,4,0,5,6,7};
    if(gp.round==1)std::reverse_copy(cup.order.begin(),cup.order.end(),gp.order.begin());
    else if(gp.round==2)gp.order=cup.standings();
    cars=savedCars;cars.resize(savedCars.size()+gridSize-1);
    driving=loaner;
    for(int slot:driverIds){
        const int id=gp.order[slot];
        auto& racer=gp.field[id];
        auto& vehicle=cars[gridIndex(id)];
        vehicle={};
        vehicle.kind=firstFormula+(id?int(formulas.size())+id-1:cup.choice);
        racer.metres=-15.21f-slot*8.021f;
        racer.offset=slot%2?3.595f:-3.235f;
        racer.target=racer.offset;
        racer.pace=id?.998f-.007f*id+.007f*std::sin(id*2.2f+gp.round):1.f;
        racer.reaction=id?.16f+.034f*((id*3+gp.round)%7):0;
        placeRacer(vehicle,racer,marinaPoint(racer.metres));
    }
    hero={};hero.p=car().p;hero.yaw=car().yaw;
    profile.visit(circuitPlace);profile.lastPlace=circuitPlace;
    dirty=true;showPage(Page::World);
    resetMotion();setView();radio.banner=0;
    sound(Sfx::Ignition,.91f,1.38f);sound(Sfx::Count,.74f);
}
void DriveGame::finishRound(){
    // Finish the other battles under the same rules. Keep the player's view
    // frozen at the stripe and advance only the remaining cars off screen.
    const auto snapshot=gp;
    std::array<Car,gridSize> atLine;
    for(int id:driverIds)atLine[id]=gridCar(id);
    constexpr float step=1.f/90;
    for(int i=0;i<360*90&&!gp.field[gp.order.back()].finishTime;++i)
        stepField(step,{});
    const auto result=gp;
    gp=snapshot;gp.order=result.order;
    for(int id:driverIds){
        cars[gridIndex(id)]=atLine[id];
        gp.field[id].finishTime=result.field[id].finishTime;
        gp.field[id].fastest=result.field[id].fastest;
    }
    auto& cup=profile.tournament;
    cup.order=gp.order;
    for(int rank:driverIds)cup.points[gp.order[rank]]+=awards[rank];
    ++cup.round;
    if(!cup.pending()){
        const auto order=cup.standings();
        const int position=int(std::find(order.begin(),order.end(),0)-order.begin())+1;
        if(!cup.bestFinish||position<cup.bestFinish)cup.bestFinish=position;
        if(position==1)cup.titles=std::min(1000000,cup.titles+1);
    }
    dirty=true;
    showPage(Page::Standings);
    sound(Sfx::Win,1,gp.rank()==1?1.f:.9f);
}
void DriveGame::recoverGrid(){
    if(gp.countdown>0||gp.reset>0)return;
    auto& pilot=gp.field[0];
    pilot.offset=0;pilot.lateral=0;pilot.steer=0;pilot.boosting=false;
    car().speed=0;car().roll=0;car().steer=0;car().dive=0;
    motor={};gp.reset=2.f;gp.brakeHint=0;
    placeRacer(car(),pilot,marinaPoint(pilot.metres));
    setView();sound(Sfx::Ignition,.7f,1.32f);
}


namespace {
float gapAhead(float a,float b){
    const float delta=b-a;
    if(std::abs(delta)<circuitLength*.5f)return delta;
    return std::remainder(delta,circuitLength);
}
float racingLine(const DriveGame& game,int id,const CircuitPoint& road){
    const auto& gp=game.gp;
    const auto& r=gp.field[id];
    const auto& c=game.gridCar(id);
    // Hold the two grid lanes on a clean launch, but let a trailing driver
    // leave the lane if somebody ahead has missed the start.
    if(r.metres<0&&(gp.seconds<.7||game.car().speed>5))return r.target;
    const auto ahead=marinaPoint(r.metres+c.speed*.50f+6.f);
    const auto entry=marinaPoint(r.metres+c.speed*.97f+24.f);
    const float lane=clamp((road.bend*65+ahead.bend*120-entry.bend*70),-2.1f,2.1f);
    const float left=-std::min(road.left,ahead.left)+1.55f;
    const float right=std::min(road.right,ahead.right)-1.55f;
    float best=r.target,lowest=1e9f;
    // Prefer the approaching apex unless another car has the line. Price the
    // entire lane change so cars alongside each other can finish a pass.
    for(int i=-5;i<=5;++i){
        float target=clamp(i*1.05f,left,right);
        float cost=.48f*std::abs(target-r.offset)+.56f*std::abs(target-r.target)+std::abs(target-lane);
        for(int other:driverIds){
            if(other==id||gp.cleared(other)||(!other&&(gp.reset>0||gp.field[0].finishTime)))continue;
            const auto& rival=gp.field[other];
            const float gap=gapAhead(r.metres,rival.metres);
            if(gap< -7.f||gap>56)continue;
            const float closing=c.speed-game.gridCar(other).speed;
            const float predicted=gap-std::max(0.f,closing)*.85f;
            if(predicted>31.f)continue;
            float separation=std::abs(target-rival.offset);
            if(gap<8&&(target-rival.offset)*(r.offset-rival.offset)<0)separation=0;
            const float margin=sat((3.45f-separation)*.87f);
            cost+=margin*(gap<8?50.f:15.f*sat((30.f-predicted)/18.f));
        }
        if(cost<lowest){lowest=cost;best=target;}
    }
    return best;
}
void shiftFormula(DriveGame& game,float dt,float input){
    auto& motor=game.motor;
    const auto& car=game.car();
    const float speed=car.speed;
    constexpr float gears[]={0,23,35,46,56,66,75,84,101};
    const int previous=motor.gear;
    motor.shiftTimer=std::max(0.f,motor.shiftTimer-dt);
    if(motor.shiftTimer<=0){
        if(motor.gear<8&&speed>gears[motor.gear])++motor.gear;
        if(motor.gear>1&&speed<gears[motor.gear-1]-2.5f)--motor.gear;
    }
    if(motor.gear!=previous){
        motor.shiftTimer=.095f;
        game.sound(motor.gear>previous?Sfx::Shift:Sfx::Downshift,.55f,1.26f);
    }
    float revs=speed/gears[motor.gear];
    if(motor.gear==1)revs=.19f+revs*.81f;
    if(speed<6)revs=std::max(revs,.18f+sat(input)*.48f);
    motor.rpm=mix(motor.rpm,clamp(revs,.18f,1.f),follow(15,dt));
}
}

void DriveGame::advanceGrid(float dt,const Input& in){
    if(gp.countdown>0){
        const int lit=gridLights(gp.countdown);
        gp.countdown=std::max(0.f,gp.countdown-dt);
        if(!gp.countdown)sound(Sfx::Go);
        else if(gridLights(gp.countdown)>lit)sound(Sfx::Count);
        shiftFormula(*this,dt,in.forward);
        return;
    }
    simTime+=dt;carTime+=dt;
    gp.reset=std::max(0.f,gp.reset-dt);
    gp.lapBanner=std::max(0.f,gp.lapBanner-dt);
    gp.wallTime=std::max(0.f,gp.wallTime-dt);
    motor.impact*=std::exp(-9*dt);motor.scrape*=std::exp(-10*dt);
    effects(dt);
    stepField(dt,in);
    shiftFormula(*this,dt,in.forward);
    if(gp.field[0].finishTime)finishRound();
}
void DriveGame::stepField(float dt,const Input& in){
    gp.seconds+=dt;
    const bool assist=profile.tournament.assist;
    auto& field=gp.field;
    const bool out=gp.reset>0||field[0].finishTime>0;
    std::array<float,gridSize> before{};
    auto bump=[this](float speed,float side){
        motor.impact=std::max(motor.impact,sat(speed*.083f));
        if(gp.wallTime>0||speed<1.45f)return;
        gp.wallTime=.35f;
        sound(Sfx::Bump,clamp(speed*.12f,.32f,1),1.1f,side*.46f);
        for(int i=0;i<6;++i){
            V pos=car().local(1.f,side,.16f);
            V velocity=dir(car().yaw)*(car().speed*.42f)+up(1+randomUnit()*3);
            velocity+=dir(car().yaw).right()*(side*randomUnit()*1.6f);
            particles.push_back({pos,velocity,.28f,.28f,.046f,true});
        }
    };
    for(int id:driverIds){
        auto& r=field[id];
        auto& c=cars[gridIndex(id)];
        const auto& spec=c.spec();
        before[id]=r.metres;
        if(gp.seconds<r.reaction||(!id&&out)||gp.cleared(id))continue;
        const auto point=marinaPoint(r.metres);
        float steering=clamp(in.steer,-1,1);
        if(id){
            r.planIn-=dt;
            if(r.planIn<=0){
                r.target=racingLine(*this,id,point);
                r.planIn=.131f+.009f*id;
            }
            steering=clamp(.43f*(r.target-r.offset),-1,1);
        }
        float throttle=id?1.f:sat(in.forward);
        float brake=id?0.f:in.brake?1.f:sat(-in.forward);
        // The same power, grip and brake envelope drive the player and the field.
        // Rivals leave a safety margin under braking; the human can dive inside.
        const float maxPace=point.pace*std::sqrt(spec.grip)*r.pace;
        float target=maxPace;
        float draft=0;
        for(int other:driverIds){
            if(id==other||gp.cleared(other)||(!other&&out))continue;
            const float gap=gapAhead(r.metres,field[other].metres);
            const float side=std::abs(field[other].offset-r.offset);
            if(gap<.1f||gap>43||side>3)continue;
            draft=std::max(draft,sat((43-gap)/32.f)*sat((3-side)*.6f));
            if(id&&side<2.27f){
                const float margin=gap-6.8f;
                const float pass=std::abs(steering)>.4f?2.5f:0.f;
                target=std::min(target,std::max(pass,gridCar(other).speed+margin*1.18f));
            }
        }
        if(r.finishTime>0)throttle=.76f;
        const float overspeed=c.speed-target;
        if(!id)gp.brakeHint=sat((c.speed-maxPace+4)*.25f);
        if(id||assist){
            brake=std::max(brake,sat((overspeed+.55f)*.82f));
            throttle*=sat(-overspeed*1.7f);
        }
        c.stopping=brake>.06f;
        if(brake>.01f)throttle=0;
        if(r.charging&&r.energy>.25f)r.charging=false;
        const bool deploy=id?(maxPace>c.speed+17&&c.speed>40&&r.pace>.968f):in.sprint;
        const bool boost=deploy&&throttle>.5f&&c.speed>6&&!r.charging&&r.energy>0;
        if(!id&&boost&&!r.boosting)sound(Sfx::Surge,.55f,1.23f);
        r.boosting=boost;
        r.energy=sat(r.energy+dt*(boost?-.127f:brake*.061f*sat(c.speed/30)));
        if(!r.energy)r.charging=true;
        const float power=spec.power*r.pace;
        float accel=power*throttle-power*sq(c.speed/(spec.topSpeed*r.pace));
        accel+=boost?5.8f:0.f;
        accel+=draft*2.2f*sat(c.speed/45);
        accel-=brake*28.f+(.84f*(1-throttle));
        c.speed=clamp(c.speed+accel*dt,0,spec.topSpeed+(boost?6.f:std::max(0.f,c.speed-spec.topSpeed)));
        // Integrate lateral velocity in the frame of the road. In manual mode
        // steering must supply the centripetal force or the car drifts wide.
        const float v=c.speed;
        const float grip=cornerGrip*spec.grip;
        const float curveAccel=point.bend*v*v;
        const float desired=steering*std::min(7.8f,(id?.40f:.28f)*v);
        const float correction=id?0:assist?(1-std::abs(steering))*.46f*r.offset:0;
        const float lateralForce=(desired-correction-r.lateral)*5.2f;
        const float compensation=(id||assist)?curveAccel:0;
        const float applied=clamp(lateralForce+compensation,-grip*1.25f,grip*1.25f);
        const float lateralAccel=clamp(applied-curveAccel,-40,40);
        const float maxLateral=v*(id?.42f:.31f);
        r.lateral=clamp(r.lateral+lateralAccel*dt,-maxLateral,maxLateral);
        r.offset+=r.lateral*dt;
        r.steer=mix(r.steer,steering,follow(9,dt));
        c.steer=clamp(std::atan(spec.base*point.bend)+r.steer*.12f,-.55f,.55f);
        c.roll=mix(c.roll,applied*.00085f,follow(9,dt));
        c.dive=mix(c.dive,accel*.0004f,follow(14,dt));
        const float longitudinal=std::sqrt(std::max(0.f,sq(v)-sq(r.lateral)));
        // Inside lines are shorter. Limit the correction in the tightest bends.
        const float ds=dt*longitudinal/clamp(1-point.bend*r.offset,.80f,1.25f);
        r.metres+=ds;
        c.wheel=wrap(c.wheel+v*dt/spec.tyre);
        if(!id){
            profile.metres+=v*dt;
            motor.braking=brake;motor.load=throttle;motor.turnRate=point.bend*v;
            motor.skid=mix(motor.skid,sat((std::abs(curveAccel)-grip)*.1f),follow(8,dt));
        }
    }
    // Resolve wheel-to-wheel contact, also when a backmarker is being lapped.
    // Keep progress monotonic at the stripe and never push a car over it.
    for(int i:driverIds)for(int j=i+1;j<gridSize;++j){
        if((!i&&out)||gp.cleared(i)||gp.cleared(j))continue;
        const float gap=gapAhead(field[i].metres,field[j].metres);
        const float lateral=field[j].offset-field[i].offset;
        const float along=std::abs(gap),across=std::abs(lateral);
        if(along>=5.4f||across>=2.04f)continue;
        const int front=gap>0?j:i,back=gap>0?i:j;
        auto& rear=cars[gridIndex(back)];
        auto& lead=cars[gridIndex(front)];
        const float relative=std::max(0.f,rear.speed-lead.speed);
        if(along>4.85f&&across<1.92f){
            field[back].metres=std::max(before[back],field[back].metres-(5.4f-along));
            rear.speed=std::max(0.f,rear.speed-relative*1.08f);
            if(!i)bump(relative,signum(lateral));
        }else{
            const float direction=signum(lateral);
            const float correction=direction*(2.04f-across)*.5f;
            field[i].offset-=correction;field[j].offset+=correction;
            float closing=std::max(0.f,(field[i].lateral-field[j].lateral)*direction);
            field[i].lateral-=direction*closing*.62f;
            field[j].lateral+=direction*closing*.62f;
            rear.speed=std::max(0.f,rear.speed-closing*.15f);
            if(!i)bump(closing,direction);
        }
    }
    for(int id:driverIds){
        auto& r=field[id];
        auto& c=cars[gridIndex(id)];
        if((!id&&out)||gp.cleared(id))continue;
        const auto point=marinaPoint(r.metres);
        const float legal=clamp(r.offset,bodyMargin-point.left,point.right-bodyMargin);
        if(r.offset!=legal){
            const float side=signum(r.offset);
            const float force=std::max(0.f,r.lateral*side);
            r.offset=legal;r.lateral-=side*force*1.12f;
            c.speed=std::max(0.f,c.speed-force*.42f-dt*std::max(0.f,c.speed-10)*.61f);
            if(!id){bump(force,side);motor.scrape=1;motor.scrapeSide=side;}
        }
        placeRacer(c,r,point);
        if(r.finishTime>0)continue;
        auto crossing=[&](float line){
            const float distance=r.metres-before[id];
            return float(gp.seconds)-dt*sat((r.metres-line)/std::max(.001f,distance));
        };
        if(before[id]<0&&r.metres>=0)r.lapStart=crossing(0);
        const float line=(r.laps+1)*circuitLength;
        if(r.metres<line)continue;
        const float finish=crossing(line);
        r.lastLap=finish-r.lapStart;r.lapStart=finish;
        if(!r.fastest||r.lastLap<r.fastest)r.fastest=r.lastLap;
        if(++r.laps==gp.laps)r.finishTime=finish;
        if(!id){
            auto& record=profile.tournament.bestLap;
            gp.best=!record||r.lastLap<record;
            if(gp.best){record=r.lastLap;dirty=true;}
            if(!r.finishTime){gp.lapBanner=2.5f;sound(Sfx::Gate);}
        }
    }
    std::sort(gp.order.begin(),gp.order.end(),[&field](int i,int j){
        const auto& a=field[i];
        const auto& b=field[j];
        if(a.finishTime&&b.finishTime)return a.finishTime<b.finishTime;
        if(a.finishTime||b.finishTime)return a.finishTime>0;
        return a.metres>b.metres;
    });
}
void DriveGame::formulaCamera(float dt,const Input& in,bool snap){
    const Car& c=car();
    const auto& r=gp.field[0];
    const float sens=.0011f+.00032f*profile.cfg.sensitivity;
    const float speed=sat(c.speed/90);
    const bool roof=cameraMode==2&&!in.lookBack;
    const bool far=cameraMode==1;
    const float bend=wrap(marinaPoint(r.metres+clamp(6+c.speed*.29f,6,24)).yaw-c.yaw);
    const float target=wrap(c.yaw+clamp(.34f*bend,-.31f,.31f));
    zoom=clamp(zoom-in.zoom*.42f,-1.8f,3.f);
    viewYaw=wrap(viewYaw+in.dx*sens);
    viewPitch=clamp(viewPitch-in.dy*sens*(profile.cfg.invert?-1:1),-1.1f,-.055f);
    if(std::abs(in.dx)+std::abs(in.dy)>1.f)turnIdle=0;
    else turnIdle+=dt;
    if(snap||in.pressed(Action::Recenter)){zoom=0;viewYaw=target;viewPitch=far?-.305f:-.218f;}
    if(turnIdle>.48f||roof){
        viewYaw=turn(viewYaw,target,follow(11,dt));
        viewPitch=mix(viewPitch,far?-.305f:-.218f,follow(6,dt));
    }
    const float yaw=in.lookBack?wrap(c.yaw+pi):viewYaw;
    const float range=(far?11.3f:8.25f)+zoom+speed*.7f;
    const float shock=motor.impact*std::sin(uiTime*87)*.028f;
    if(roof){
        camera.eye=c.local(-1.32f,0,1.48f+shock);
        camera.yaw=wrap(c.yaw+.12f*bend);
        camera.pitch=c.pitch-.092f+shock*.25f;
    }else{
        const V focus=c.p+up(.89f+shock);
        const V axis=dir(yaw,viewPitch);
        const float safe=range*world.cameraTrace(focus,focus-axis*range,.17f);
        // Pull in immediately at pit walls and ease back out on the exit.
        if(snap||viewDistance>safe)viewDistance=safe;
        else viewDistance=mix(viewDistance,safe,follow(8,dt));
        camera.eye=focus-axis*std::max(.35f,viewDistance);
        camera.yaw=yaw;camera.pitch=viewPitch*.76f+shock*.24f;
    }
    const float fov=(roof?57.f:far?47.f:43.f)+speed*8+(r.boosting?3.3f:0);
    camera.fov=mix(camera.fov,fov,snap?1.f:follow(6,dt));
}
}

