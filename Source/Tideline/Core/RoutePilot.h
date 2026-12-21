#pragma once
#include "DriveGame.h"

// Test driver. It can read the road ahead but can only move through player inputs.
namespace pilot {
inline td::Input followRoad(const td::DriveGame& game) {
    using namespace td;
    Input in;
    const auto& trial=game.race;
    const auto& path=game.course();
    float at=game.job.active()?game.job.progress:trial.progress;
    const float total=at+game.remainingRoute();
    if(!game.drivingNow()){
        // A short indoor course can turn immediately after a checkpoint.
        // Project from the runner's feet even if the next gate is already active.
        const bool compact=total<125.f;
        if(compact)at=path.nearest(game.center(),at-5,at+4);
        const float lead=compact?1.f:2.4f;
        const auto delta=path.at(std::min(total,at+lead))-game.center();
        const float target=wrap(delta.angle()-game.camera.yaw);
        in.forward=std::cos(target);in.steer=std::sin(target);
        in.sprint=true;
        in.dx=clamp(target,-.16f,.16f)*32;
        return in;
    }
    const auto& c=game.car();
    const float v=std::abs(c.speed);
    const float lookAhead=clamp(4.5f+v*.45f,4.5f,26);
    const V target=path.at(std::min(total,at+lookAhead));
    float error=wrap((target-game.center()).angle()-c.yaw);
    const float yawRate=clamp(error*std::max(2.5f,v*1.87f/lookAhead),-1.43f,1.43f);
    const float steer=std::atan(yawRate*c.spec().base/std::max(3.f,v));
    in.steer=clamp(steer/(.53f/(1+.00198f*v*v)+.036f),-1,1);
    float pace=47;
    const float limit=std::min(total,at+std::max(36.f,v*v*.074f+14));
    for(float d=at;d<limit;d+=3.5f){
        float curvature=std::abs(wrap(path.along(d+4,4).yaw-path.along(d-4,4).yaw))/8;
        float safe=std::sqrt(10.9f/std::max(.001f,curvature)+19.f*std::max(0.f,d-at-9.f));
        pace=std::min(pace,safe);
    }
    if(std::abs(error)>.68f)pace=std::min(pace,10.f);
    if(game.job.active()){
        pace=std::min(pace,std::sqrt(19.f*std::max(0.f,game.remainingRoute()-3.f)));
        for(int i=game.fleetStart();i<int(game.cars.size());++i){
            const auto& lead=game.cars[i];
            if(!game.visible(i)||game.driving==i||distance2(lead.p,c.p)>sq(112.f))continue;
            float lateral;
            const float ahead=path.nearest(lead.p,at-1.f,at+115.f,&lateral);
            if(ahead<=at+1||lateral>2.4f)continue;
            const float along=lead.speed*std::cos(lead.yaw-path.along(ahead).yaw);
            if(along<-.5f)continue;
            const float space=ahead-at-9.5f-v*.16f;
            pace=std::min(pace,std::sqrt(std::max(0.f,sq(along)+17.f*space)));
        }
    }
    in.forward=clamp((pace-v)*.42f,-1,1);
    return in;
}
}
