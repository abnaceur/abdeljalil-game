#pragma once
#include "DriveTypes.h"

namespace td::maryah {
struct Lamp {
    V position;
    float power=0, radius=0;
    bool stadium() const {return radius>=58.f&&power>1.5f;}
    V tint() const {
        return stadium()?V(.78f,.87f,1.f):radius>20.f?V(1.f,.797f,.58f):V(1.f,.643f,.351f);
    }
};

// All lights are in the static solve. Only a handful of the closest fixtures
// need to contribute view-dependent highlights. Fade out the last candidates
// as the camera passes between two lamp pools to avoid a visible cut.
constexpr int maxLights=12;
struct Selection {
    int count=0;
    std::array<Lamp,maxLights> lights{};
};
struct Lamps {
    std::vector<Lamp> all;
    bool load(Reader file){
        if(!file.tag("TML2"))return false;
        std::vector<Lamp> data(file.count(8192));
        for(auto& lamp:data){
            lamp.position=file.vec();lamp.power=file.get<float>();lamp.radius=file.get<float>();
            if(!file.ok||!lamp.position.finite()||lamp.position.len2()>sq(2400.f)||
                !(lamp.power>0&&lamp.power<=5&&lamp.radius>.1f&&lamp.radius<=200))return false;
        }
        if(!file.done()||data.empty())return false;
        all=std::move(data);
        return true;
    }
    Selection nearest(const Camera& camera,int limit)const{
        Selection result;
        if(limit<=0)return result;
        limit=std::min(limit,maxLights);
        struct Candidate{float rank=0;const Lamp* lamp=nullptr;};
        std::array<Candidate,maxLights+1> best{};
        const V front=dir(camera.yaw,camera.pitch);
        for(const auto& lamp:all){
            const V delta=lamp.position-camera.eye;
            const float d2=delta.len2();
            if(d2>sq(19.f+lamp.radius))continue;
            const float distance=std::sqrt(d2);
            const float facing=sat(.61f+delta.dot(front)*.54f/(.1f+distance));
            const float reach=lamp.radius+9.f+10.f*facing;
            const float coverage=sq(sat(1.f-d2/sq(reach)));
            float rank=lamp.power*coverage*(.74f+.26f*facing)/(.15f+d2/(49.f+sq(lamp.radius)));
            if(rank<=best[limit].rank)continue;
            int i=limit;
            while(i&&best[i-1].rank<rank){
                best[i]=best[i-1];--i;
            }
            best[i]={rank,&lamp};
        }
        for(int i=0;i<limit&&best[i].lamp;++i){
            Lamp l=*best[i].lamp;
            l.power*=smooth((best[i].rank-best[limit].rank)/(.028f+.38f*best[i].rank));
            if(l.power>.0001f)result.lights[result.count++]=l;
        }
        return result;
    }
};
}
