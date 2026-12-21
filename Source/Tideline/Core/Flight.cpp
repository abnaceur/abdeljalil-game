#include "DriveGame.h"

namespace td {
namespace {
constexpr float cruiseHeight=8.5f,ceiling=350.f;
constexpr float span=1.48f;
}

void DriveGame::returnAircraft(){
    // Fast travelling or visiting a different model must not leave an
    // inaccessible parked car floating over the bay.
    if(flying()&&driving<int(savedCars.size()))cars[driving]=savedCars[driving];
}

void DriveGame::toggleFlight(){
    if(!drivingNow()||interaction()||assignment())return;
    const Car& c=car();
    if(!c.spec().canFly()){
        notify("Choose Falak Aero or Saqr Air in the garage",2.5f);return;
    }
    if(flying()){
        if(motor.mode==AirMode::Landing){
            motor.mode=AirMode::Cruise;motor.vertical=0;
            notify("Hover engaged",1.4f);sound(Sfx::Ready,.42f);return;
        }
        motor.mode=AirMode::Landing;
        notify("Auto landing",1.6f);sound(Sfx::Click,.63f);
        return;
    }
    if(motor.airborne||std::abs(c.speed)>24){
        notify("Slow down on clear ground to lift off");return;
    }
    for(float x:{-1.41f,0.f,1.41f}){
        V p=c.local(x,0);
        if(world.obstacle(p,span,c.spec().height+cruiseHeight+.4f,.36f)||
           hitCars(p,span,c.spec().height+.32f,driving)){
            notify("Move into open space for takeoff");return;
        }
    }
    safePosition=c.p;safeYaw=c.yaw;
    motor={};motor.mode=AirMode::Launch;motor.airborne=true;
    motor.hoverTarget=c.p.z+cruiseHeight;
    carTime=0;turnIdle=2;gps={};
    sound(Sfx::Lift,.86f,c.kind==12?1.08f:.91f);
    notify("Lift fans engaged",1.8f);
}

void DriveGame::fly(float dt,const Input& in){
    Car& c=car();
    const auto& spec=c.spec();
    auto& m=motor;
    const float throttle=clamp(in.forward,-1,1);
    const float steer=clamp(in.steer,-1,1);
    const float lift=float(in.sprint)-float(in.descend);
    if(m.mode==AirMode::Landing&&lift>0){
        m.mode=AirMode::Cruise;notify("Landing cancelled",1.4f);
    }
    const bool landing=m.mode==AirMode::Landing;
    const float speed=std::abs(c.speed);
    const bool reverse=c.speed*throttle<-.05f;
    const bool slowing=landing||in.brake||reverse;
    const float power=slowing?0:std::abs(throttle);
    m.load=mix(m.load,power,follow(6,dt));
    m.braking=mix(m.braking,slowing?1.f:0.f,follow(8,dt));
    c.stopping=slowing;
    if(slowing)c.speed=approach(c.speed,0,dt*(landing?24.f:27.f));
    else if(power>.02f){
        const float limit=throttle>0?spec.flightSpeed:18.f;
        c.speed+=throttle*spec.power*1.38f*sat(1-sq(speed/limit))*dt;
    }else c.speed=approach(c.speed,0,dt*(2.75f+.0015f*speed*speed));
    c.speed=clamp(c.speed,-18.f,spec.flightSpeed);
    m.gear=c.speed<-.35f?-1:1;
    const float yawRate=landing?0:steer*1.68f/(1+speed*.021f);
    m.turnRate=mix(m.turnRate,yawRate,follow(6.4f,dt));
    const float yaw0=c.yaw;
    const float change=m.turnRate*dt;
    c.yaw=wrap(c.yaw+change);
    c.steer=approach(c.steer,0,dt*2.7f);
    const V f=dir(c.yaw);
    c.slip=clamp((c.slip*std::cos(change)-c.speed*std::sin(change))*std::exp(-dt*4.4f),-10,10);
    V v=f*c.speed+f.right()*c.slip;

    // Three horizontal discs cover the extended fans, with vertical movement
    // handled separately. Reject rotation at a wall instead of rotating through it.
    auto blocked=[&](float bottom,float step){
        Contact best;
        for(float x:{-1.4f,0.f,1.4f}){
            V q=c.local(x,0);q.z=bottom;
            Contact hit=world.obstacle(q,span,spec.height+.18f,step);
            const auto other=hitCars(q,span,spec.height+.18f,driving);
            if(other.depth>hit.depth)hit=other;
            if(hit.depth>best.depth)best=hit;
        }
        return best;
    };
    const V previous=c.p;
    c.p+=v*dt;
    c.p.x=clamp(c.p.x,regionOrigin.x+100,regionOrigin.x+regionWidth-100);
    c.p.y=clamp(c.p.y,regionOrigin.y+100,regionOrigin.y+regionHeight-100);
    float impact=0;
    Contact touched;
    for(int k=0;k<4;++k){
        const auto hit=blocked(c.p.z,.32f);
        if(!hit)break;
        touched=hit;
        if(hit.depth>.73f){
            c.p=previous;c.yaw=yaw0;m.turnRate=0;
            impact=std::max(impact,v.length());v={};break;
        }
        c.p+=hit.normal*(hit.depth+.002f);
        const float closing=std::max(0.f,-v.dot(hit.normal));
        impact=std::max(impact,closing);
        v+=hit.normal*(closing*1.11f);
    }
    if(blocked(c.p.z,.32f)){c.p=previous;c.yaw=yaw0;v={};m.turnRate=0;}
    c.speed=v.dot(dir(c.yaw));c.slip=v.dot(dir(c.yaw).right());
    if(impact>2.5f&&touched)crash(touched,c.p-touched.normal*span,impact);

    // Check the full footprint before allowing a landing, including both
    // ends of each axle. A pier edge, water or a roof keeps the vehicle hovering.
    float high=-50.f,low=1e4f;
    for(float x:{-1.49f,0.f,1.49f})for(float y:{-.87f,0.f,.87f}){
        const float z=world.floor(c.local(x,y,.34f));
        high=std::max(high,z);low=std::min(low,z);
    }
    const bool landable=low>.22f&&high-low<.36f&&high<18.f;
    const float base=std::max(0.f,high);
    m.clearance=std::max(0.f,c.p.z-base);
    float vertical=0;
    if(m.mode==AirMode::Launch){
        const float gap=m.hoverTarget-c.p.z;
        vertical=clamp(gap*2.51f,0,8.4f);
        if(gap<.27f||lift!=0)m.mode=AirMode::Cruise;
    }
    if(m.mode==AirMode::Cruise)vertical=lift*(lift>0?17.5f:13.7f);
    if(landing&&speed<2.5f)vertical=-clamp(m.clearance*1.65f,.65f,15.f);
    const float guard=landable&&landing?.0f:landable?.94f:2.34f;
    if(!landing||!landable||speed>2.5f){
        const float floorGap=m.clearance-guard;
        vertical=std::max(vertical,clamp(-floorGap*2.61f,-17.f,8.f));
    }
    vertical=std::min(vertical,(ceiling-c.p.z)*2.4f);
    m.vertical=approach(m.vertical,vertical,dt*31.f);
    const float next=clamp(c.p.z+m.vertical*dt,.4f,ceiling);
    if(blocked(next,.32f)){
        if(m.vertical>0&&m.mode==AirMode::Launch){m.mode=AirMode::Cruise;notify("Overhead obstruction",1.5f);}
        if(m.vertical<=0&&landing){m.mode=AirMode::Cruise;notify("Landing blocked   /   Move to clear ground");}
        m.vertical=0;
    }else c.p.z=next;
    if(c.p.z<base){c.p.z=base;m.vertical=std::max(0.f,m.vertical);}
    if(!landable&&c.p.z<base+1.4f){c.p.z=base+1.4f;m.vertical=std::max(0.f,m.vertical);}
    m.clearance=c.p.z-base;
    if(landing&&!landable&&m.clearance<2.63f){
        notify("No landing surface   /   Find a clear road");
        m.mode=AirMode::Cruise;
    }
    const float raised=smooth((m.clearance-.07f)/1.66f);
    c.deploy=approach(c.deploy,raised,dt*2.85f);
    c.roll=mix(c.roll,-clamp(m.turnRate*(.067f+speed*.009f),-.40f,.40f)*raised,follow(5.f,dt));
    c.pitch=mix(c.pitch,clamp(m.vertical*.011f-.083f*throttle+.104f*m.braking,-.18f,.19f)*raised,follow(5.f,dt));
    c.wheel=wrap(c.wheel+dt*(8.f+20.f*c.deploy+11.f*m.load));
    m.rpm=mix(m.rpm,.19f+.45f*sat(speed/spec.flightSpeed)+.21f*m.load+.15f*sat(std::abs(m.vertical)/13),follow(6,dt));
    carTime+=dt;profile.metres+=distance(previous,c.p);
    if(m.mode==AirMode::Landing&&landable&&m.clearance<.06f&&speed<.72f){
        c.p.z=base;c.speed=c.slip=c.deploy=c.pitch=c.roll=0;c.stopping=false;
        settle(c);m={};m.rpm=0;carTime=0;
        safePosition=c.p;safeYaw=c.yaw;
        if(mapPin>=0)gps=world.navigate(c.p,mapPin,dir(c.yaw));
        sound(Sfx::Touchdown,.65f);sound(Sfx::Fold,.56f);
        notify("Landed   /   Road mode",1.8f);
    }
}
}
