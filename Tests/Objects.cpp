#include "StreetSetup.h"
using namespace test;

namespace {
// Find a driveable approach to an actual mapped hull. Isolate that object
// from other cars to make the acoustic and velocity assertions unambiguous.
bool approach(DriveGame& g,int group,Sfx expected,bool glancing){
    g.profile.cfg.traffic=0;
    atWheel(g);
    for(int i=0;i<int(g.cars.size());++i)if(i!=g.driving)g.cars[i].p.z=-250;
    auto& car=g.car();
    const float r=car.spec().halfWidth;
    for(const auto& bay:g.world.lots){
        for(int i=0;i<12;++i){
            const V heading=dir(bay.yaw+i*tau/12.f);
            for(float t=2.94f;t<10.5f;t+=.29f){
                const V p=bay.p+heading*t;
                const auto hit=g.world.obstacle(p,r,car.spec().height,.335f);
                if(!hit)continue;
                if(hit.group!=group||hit.depth>.34f)break;
                V f=glancing?(hit.normal.right()-hit.normal*.25f).unit():-hit.normal;
                const V start=p+hit.normal*(hit.depth+.18f)-f*1.37f;
                bool space=true;
                for(float d:{-1.37f,0.f,1.37f}){
                    V probe=start+f*d;
                    if(std::abs(g.world.floor(probe+up(.36f))-start.z)>.27f||
                       g.world.obstacle(probe,r,car.spec().height,.335f))space=false;
                }
                if(!space)break;
                car.p=start;car.yaw=f.angle();car.speed=14.f;car.slip=car.roll=car.pitch=0;g.motor={};
                g.sounds.clear();
                bool sliding=false;
                for(int k=0;k<12;++k){
                    ticks(g,1);
                    sliding|=g.motor.scrape>.3f;
                    if(g.motor.impact>.01f&&heard(g,expected)&&(!glancing||sliding)){
                        REQUIRE_GAME(car.speed<(glancing?14.f:8.f));
                        REQUIRE_GAME(g.center().finite()&&car.p.z>0);
                        REQUIRE_GAME(glancing||heard(g,Sfx::Crash));
                        std::printf("Group %d at %.1f %.1f, speed %.2f, impact %.2f, slide %.2f\n",group,
                            start.x,start.y,car.speed,g.motor.impact,g.motor.scrape);
                        return true;
                    }
                }
                // Leave time for the previous event's release and cooldown.
                Input brake;brake.brake=true;
                ticks(g,30,brake);
                break;
            }
        }
    }
    return false;
}
}
int main(){
    DriveGame g;REQUIRE_GAME(g.load(file("Islands")));
    REQUIRE_GAME(approach(g,11,Sfx::Wood,false));
    REQUIRE_GAME(approach(g,14,Sfx::Rail,false));
    REQUIRE_GAME(approach(g,27,Sfx::Concrete,false));
    REQUIRE_GAME(approach(g,27,Sfx::Concrete,true));
    std::puts("Live tree, street lamp, wall and glancing scrape passed.");
}
