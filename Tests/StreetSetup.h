#pragma once
#include "Checks.h"

namespace test {
// Deterministic local encounters using accessible pavement and one of the
// island's route IDs. Only the starting positions are arranged by the test.
inline void pairUp(DriveGame& g,float metres=1.02f,unsigned style=213){
    g.startRoam();
    REQUIRE_GAME(g.profile.cfg.traffic&&!g.walkways.empty());
    const V forward=dir(g.hero.yaw);
    Pedestrian person{};
    if(!g.people.empty())person=g.people.front();
    else person.lane=0;
    person.style=style;person.size=1;person.pace=0;
    person.p=g.hero.p+forward*metres;
    person.floorZ=person.p.z=g.world.floor(person.p+up(.32f));
    person.yaw=wrap(g.hero.yaw+pi);
    person.greet=2.7f;
    REQUIRE_GAME(std::abs(person.floorZ-g.hero.p.z)<.33f);
    REQUIRE_GAME(!g.world.obstacle(person.p,.3f,1.79f,.3f));
    g.people.assign(1,person);
    g.toastTime=0;
}
inline void atWheel(DriveGame& g){
    g.startRoam();
    button(g,Action::Use);ticks(g,60);
    REQUIRE_GAME(g.drivingNow()&&!g.interaction());
}
inline void approachPerson(DriveGame& g,float speed){
    atWheel(g);
    Pedestrian person{};
    if(!g.people.empty())person=g.people.front();
    else person.lane=0;
    person.p=g.car().local(g.car().spec().halfLength()+.45f,.23f);
    person.p.z=person.floorZ=g.world.floor(person.p+up(.32f));
    person.yaw=wrap(g.car().yaw+pi);person.greet=1.7f;
    REQUIRE_GAME(std::abs(person.p.z-g.car().p.z)<.37f);
    g.people.assign(1,person);
    g.car().speed=speed;g.sounds.clear();
}
inline int approachCar(DriveGame& g,float speed,float angle,float side=0){
    atWheel(g);
    int index=g.driving==0?1:0;
    auto& struck=g.cars[index];
    struck={};struck.kind=1;
    const auto& c=g.car();
    struck.yaw=wrap(c.yaw+angle);
    const float extent=std::abs(std::cos(angle))*struck.spec().halfLength()+std::abs(std::sin(angle))*struck.spec().halfWidth;
    struck.p=c.local(c.spec().halfLength()+extent+.24f,side);
    struck.p.z=g.world.floor(struck.p+up(.4f));
    REQUIRE_GAME(std::abs(struck.p.z-c.p.z)<.42f);
    g.car().speed=speed;g.sounds.clear();
    return index;
}
}
