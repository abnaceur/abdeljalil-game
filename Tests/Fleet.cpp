#include "DriveGame.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace td;

// Independent clearance test for a standing character, including tightly spaced rows.
static bool usable(const DriveGame& g,V pos,int target) {
    if(pos.z<=.2f||std::abs(pos.z-g.cars[target].p.z)>.63f||g.world.obstacle(pos,.34f,1.94f,.33f))return false;
    for(size_t i=0;i<g.cars.size();++i){
        const auto& c=g.cars[i];
        const V d=pos-c.p;
        if(std::abs(d.z)>1.72f||std::abs(d.x)>3.6f||std::abs(d.y)>3.6f||!g.visible(int(i)))continue;
        const V f=dir(c.yaw);
        float x=std::max(0.f,std::abs(d.dot(f))-c.spec().halfLength()*c.scale);
        float y=std::max(0.f,std::abs(d.dot(f.right()))-c.spec().halfWidth*c.scale);
        if(x*x+y*y<.34f*.34f)return false;
    }
    return true;
}
int main(){
    std::ifstream input("Content/DriveData/Islands.td",std::ios::binary);
    Bytes b{std::istreambuf_iterator<char>(input),{}};
    DriveGame g;if(!g.load(b))return 2;
    g.startRoam();
    auto initial=g.cars;
    std::array<int,models.size()> totals{};
    int errors=0,success=0,traffic=0;
    for(int id=0;id<int(initial.size());++id){
        g.profile.cfg.traffic=(id>=g.fleetStart());
        g.cars=initial;
        if(!g.visible(id))continue;
        g.warp(5);
        // Traffic can only be boarded at low speed. Stop this car at its authored route start.
        g.cars[id].speed=0;
        const Car original=g.cars[id];
        bool found=false;
        Pose start;
        for(float x:{.12f,-.66f,.83f,-1.55f,1.6f,-2.4f,2.4f,2.81f,-2.81f}){
            for(float gap:{1.46f,1.31f,1.38f,1.56f,1.91f,2.22f,2.65f,.88f,.25f}) {
                for(float side:{-1.f,1.f}){
                    V p=original.local(x,gap*side);
                    p.z=g.world.floor(p+up(.55f));
                    if(!usable(g,p,id)||g.nearby(p)!=id)continue;
                    start={p,original.yaw};found=true;break;
                }
                if(found)break;
            }
            if(found)break;
        }
        auto error=[&](const char* msg){
            ++errors;
            if(errors<=28)std::printf("Vehicle %d, %s at (%.2f, %.2f, %.2f), yaw %.3f, scale %.3f: %s\n",
                id,original.spec().name,original.p.x,original.p.y,original.p.z,original.yaw,original.scale,msg);
        };
        if(!found){error("no approach");continue;}
        g.hero.p=start.p;g.hero.yaw=start.yaw;g.hero.grounded=true;
        g.use();
        if(!g.interaction()){error("entry blocked");continue;}
        auto step=[&](float dt,const Input& in){g.tick(dt,in);g.sounds.clear();};
        step(.2f,{});step(.2f,{});
        if(g.cars[id].door<.5f)error("door did not open");
        step(.2f,{});step(.2f,{});step(.15f,{});
        if(g.driving!=id||g.car().door>.01f||g.car().path>=0){error("could not take over");continue;}
        bool moved=false;
        for(float sign:{1.f,-1.f}){
            Input move;move.forward=sign;
            step(.17f,move);step(.11f,move);
            moved=distance2(original.p,g.center())>.07f*.07f&&std::abs(g.car().speed)>.14f;
            Input stop;stop.brake=true;
            step(.2f,stop);step(.2f,stop);
            if(moved)break;
        }
        if(!moved){error("unable to drive");continue;}
        if(!g.center().finite()||g.center().z<.15f){error("lost support");continue;}
        // Return to the starting bay so this checks the door clearance in the authored layout.
        g.car().p=original.p;g.car().speed=0;g.car().slip=0;g.motor.airborne=false;
        g.use();
        if(!g.interaction()){error("exit blocked");continue;}
        for(int i=0;i<5;++i)step(.18f,{});
        if(g.drivingNow()||g.interaction()||!g.hero.grounded){error("could not exit");continue;}
        ++success;++totals[original.kind];traffic+=original.path>=0;
    }
    std::printf("Entered, moved and exited %d cars, including %d traffic cars. Failures %d\n",success,traffic,errors);
    for(int k:totals)std::printf("%d ",k);
    std::printf("\n");
    return errors!=0||success!=int(initial.size())-1||*std::min_element(totals.begin(),totals.end())==0;
}
