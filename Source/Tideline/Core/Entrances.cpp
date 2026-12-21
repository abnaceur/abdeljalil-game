#include "Entrances.h"
#include "DriveGame.h"

namespace td {
void DriveGame::updateDoors(float dt){
    const V listener=center();
    for(size_t i=0;i<doors.size();++i){
        const Entrance& e=world.entrances[i];
        DoorState& d=doors[i];
        const V delta=e.p-listener;
        if(delta.len2()>sq(16)){d={};continue;}
        const V q=e.local(listener);
        const bool walking=!drivingNow()&&std::abs(q.z)<2.55f;
        const bool sensor=walking&&q.x<3.55f&&q.x>-3.55f&&std::abs(q.y)<e.halfWidth+.72f;
        const bool inside=walking&&q.x<-.19f&&q.x>-4.2f&&std::abs(q.y)<e.halfWidth+.72f;
        const V companion=showNora()&&!nora.seated?e.local(nora.actor.p):V(99,99);
        const bool following=std::abs(companion.x)<3.55f&&std::abs(companion.y)<e.halfWidth+.52f&&std::abs(companion.z)<1.5f;
        if(sensor||inside||following)d.hold=1.15f;
        else d.hold=std::max(0.f,d.hold-dt);
        const bool approaching=d.hold>0;
        const float pan=.68f*delta.unit().dot(dir(camera.yaw).right());
        if(approaching!=d.approached){
            if(approaching||d.open>.05f)sound(Sfx::Slide,approaching?.51f:.33f,approaching?1.08f:.92f,pan);
            d.approached=approaching;
        }
        d.open=approach(d.open,approaching?1.f:0.f,dt*(approaching?1.64f:1.23f));
        if(inside&&!d.inside){
            sound(Sfx::Chime,.34f,1.f+float(i%3)*.1f,pan);
            d.inside=true;
        }
        if(q.x>.84f)d.inside=false;
    }
}
float DriveGame::insideLobby() const {
    if(drivingNow())return 0;
    for(const auto& e:world.entrances){
        if(distance2(hero.p,e.p)>sq(10))continue;
        const auto q=e.local(hero.p);
        if(q.z<2.6f&&q.z>-.6f&&q.x>=-8.f&&std::abs(q.y)<e.halfWidth+2.5f)
            return smooth((1.35f-q.x)/2.15f);
    }
    return 0;
}
Contact DriveGame::hitDoors(V p,float radius,float height) const {
    for(size_t i=0;i<world.entrances.size();++i){
        const auto& e=world.entrances[i];
        if(distance2(p,e.p)>sq(6))continue;
        V q=e.local(p);
        float gap=e.halfWidth*smooth(doors[i].open);
        if(q.z>e.height||q.z+height<.03f||std::abs(q.x)>radius+.05f||std::abs(q.y)>e.halfWidth+radius)continue;
        float dx=radius+.05f-std::abs(q.x),dy=radius+std::abs(q.y)-gap;
        if(dy<=0)continue;
        if(dy<dx&&gap>radius)return {e.outward().right()*-signum(q.y),dy,31};
        return {e.outward()*signum(q.x),dx,31};
    }
    return {};
}
}
