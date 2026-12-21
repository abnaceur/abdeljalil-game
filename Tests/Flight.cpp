#include "Checks.h"
#include "DriveHUD.h"
#include "Mixer.h"
#include "Presentation.h"
#include "RoadFX.h"
using namespace test;
using A=Action;
void visit(DriveGame& g,int kind){
    button(g,A::Garage);
    for(size_t j=0;j<models.size()&&g.selected!=kind;++j)button(g,A::Down);
    REQUIRE_GAME(g.selected==kind);
    button(g,A::Accept);
    if(!g.drivingNow()){
        REQUIRE_GAME(g.available>=0&&g.cars[g.available].kind==kind);
        button(g,A::Use);ticks(g,62);
    }
    REQUIRE_GAME(g.drivingNow()&&g.car().kind==kind);
}
int main(){
    DriveGame g;REQUIRE_GAME(g.load(file("Islands")));
    g.startRoam();g.profile.cfg.traffic=0;
    int passingEV=0,parkedEV=0;
    for(const auto& c:g.cars)if(c.spec().electric()&&!c.spec().canFly()){
        if(c.path>=0)++passingEV;else ++parkedEV;
    }
    REQUIRE_GAME(passingEV>0&&parkedEV>2);
    const auto start=g.world.starts[0];
    for(int id=0;id<int(g.world.entrances.size());++id){
        const auto& e=g.world.entrances[id];
        // Place the start on each entrance's actual outside approach.
        g.world.starts[0]={e.position(4),wrap(e.yaw+pi)};
        g.warp(0);
        Input walk;walk.forward=1;walk.sprint=true;
        g.sounds.clear();
        for(int i=0;i<160&&e.local(g.hero.p).x>-1;++i)ticks(g,1,walk);
        ticks(g,16);
        const V q=e.local(g.hero.p);
        std::printf("%s %.2f %.2f %.2f door %.2f\n",e.leaves[0].mesh.c_str(),q.x,q.y,q.z,g.doors[id].open);
        REQUIRE_GAME(q.x<-.75f&&q.x>-2.5f&&std::abs(q.y)<1.3f&&g.doors[id].open>.98f);
        REQUIRE_GAME(heard(g,Sfx::Slide)&&heard(g,Sfx::Chime)&&g.insideLobby()>.8f);
        g.sounds.clear();ticks(g,124);
        REQUIRE_GAME(g.doors[id].open==1&&!heard(g,Sfx::Chime)&&!heard(g,Sfx::Slide));
        walk.forward=-1;for(int i=0;i<180&&e.local(g.hero.p).x<4.15f;++i)ticks(g,1,walk);ticks(g,146);
        REQUIRE_GAME(e.local(g.hero.p).x>4&&g.doors[id].open==0&&heard(g,Sfx::Slide));
        // Adjacent fixed glass is solid and stays outside the sensor.
        g.hero.p=e.position(.94f,2.89f);walk.forward=1;ticks(g,58,walk);
        REQUIRE_GAME(e.local(g.hero.p).x>.31f&&g.doors[id].open==0);
    }
    g.world.starts[0]=start;
    for(int kind:{10,11,12,13}){
        g.startRoam();g.sounds.clear();
        visit(g,kind);
        REQUIRE_GAME(g.car().spec().electric()&&heard(g,Sfx::Ready)&&!heard(g,Sfx::Ignition));
        button(g,A::Flight);
        if(kind<12){
            REQUIRE_GAME(!g.flying());
            visit(g,kind);Input f;f.forward=1;
            ticks(g,124,f);
            REQUIRE_GAME(g.motor.gear==1&&!heard(g,Sfx::Shift)&&g.car().speed>17);
            const float before=g.car().speed;
            ticks(g,40);
            REQUIRE_GAME(before-g.car().speed>1&&g.motor.regen>.45f);
            continue;
        }
        REQUIRE_GAME(g.flying());
        const auto original=g.car().p;
        ticks(g,166);
        std::printf("%s %.1fm mode %d\n",g.car().spec().name,g.motor.clearance,int(g.motor.mode));
        REQUIRE_GAME(g.motor.mode==AirMode::Cruise&&g.car().deploy>.96f&&g.motor.clearance>7.8f);
        REQUIRE_GAME(CarDraw(g.car(),true).count==11);
        const float h=g.center().z;ticks(g,35);
        REQUIRE_GAME(std::abs(g.center().z-h)<.1f);
        Input rise;rise.sprint=true;ticks(g,135,rise);ticks(g,40);
        REQUIRE_GAME(g.center().z>h+25.f&&std::abs(g.motor.vertical)<.01f);
        Input sink;sink.descend=true;ticks(g,64,sink);ticks(g,30);
        REQUIRE_GAME(g.center().z<h+31.f&&g.flying());
        button(g,A::Use);REQUIRE_GAME(g.drivingNow()&&!g.interaction());
        button(g,A::Garage);button(g,A::Back);REQUIRE_GAME(g.flying());
        button(g,A::Flight);ticks(g,23);
        REQUIRE_GAME(g.motor.mode==AirMode::Landing&&g.motor.vertical<0);
        button(g,A::Flight);ticks(g,34);
        REQUIRE_GAME(g.motor.mode==AirMode::Cruise&&std::abs(g.motor.vertical)<.01f);
        button(g,A::Flight);ticks(g,327);
        REQUIRE_GAME(!g.flying()&&!g.motor.airborne&&distance(g.center(),original)<.32f);
        REQUIRE_GAME(heard(g,Sfx::Touchdown)&&g.car().deploy==0);
        button(g,A::Flight);ticks(g,80);
        REQUIRE_GAME(g.flying());
        g.car().p={-650,2440,13};
        REQUIRE_GAME(g.world.floor(g.center())<0);
        button(g,A::Flight);ticks(g,240);
        REQUIRE_GAME(g.flying()&&g.center().z>1.3f&&g.motor.mode==AirMode::Cruise);
        Input move;move.steer=.6f;move.forward=1;
        ticks(g,125,move);
        REQUIRE_GAME(std::abs(g.car().roll)>.08f&&g.car().speed>21&&g.flying());
        g.car().p.z=342.f;ticks(g,161,rise);
        REQUIRE_GAME(g.center().z>349.f&&g.center().z<=350.f&&g.flying());
        button(g,A::Recover);
        REQUIRE_GAME(!g.flying()&&g.car().deploy==0&&g.center().z>1);
        REQUIRE_GAME(g.world.floor(g.center()+up(.1f))>0);
        visit(g,kind);button(g,A::Flight);ticks(g,147);
        REQUIRE_GAME(g.flying());
        g.car().p={133,10,20};g.car().yaw=0;
        move.steer=0;ticks(g,180,move);
        REQUIRE_GAME(g.center().x<156.7f&&!g.world.obstacle(g.center(),.9f,1.37f,.32f));
        g.warp(7);
        REQUIRE_GAME(!g.drivingNow());
        for(const auto& parked:g.cars)REQUIRE_GAME(parked.deploy==0);
    }
    std::puts("Electric drive, lobby sensors, lift, bank, cruise, land, collision, overwater protection and recovery passed.");
}
