#pragma once
#include "Islands.h"

namespace td::maryah {
inline int arrival(const std::string& name){
    for(int i=0;i<6;++i)if(name==landmarks[i])return i;
    return -1;
}
inline constexpr V shore[]={
#include "MaryahShore.inl"
};
// Metres, positive on land. The two decks, gardens and all five bridges use
// the same horizontal frame. Never switch abruptly halfway across the quay.
inline float inland(V pos){
    const V p=pos.xy();
    float d=1e20f;
    bool inside=false;
    V a=shore[std::size(shore)-1];
    for(const V b:shore){
        const V e=b-a;
        if((a.y>p.y)!=(b.y>p.y)&&p.x<a.x+e.x*(p.y-a.y)/e.y)inside=!inside;
        const float t=sat((p-a).dot(e)/std::max(.000001f,e.len2()));
        d=std::min(d,distance2(p,a+e*t));
        a=b;
    }
    return (inside?1.f:-1.f)*std::sqrt(d);
}
inline float weight(V p){
    const float extent=std::min(575.f,178.f+std::max(0.f,p.z-24.f)*2.8f);
    if(p.x < -192-extent||p.x > 560+extent||p.y < -1371-extent||p.y > 1099+extent)return 0;
    return smooth((inland(p)+extent)/(extent*.68f));
}
}

namespace td::maryah {
// A high camera just across the channel can frame the whole island. Evaluate
// the point in view as well, fading the extension out near pedestrian height.
inline float viewWeight(const Camera& view){
    const float here=weight(view.eye);
    if(here>=1.f||view.eye.z<18.f)return here;
    const float reach=std::min(1250.f,(view.eye.z-12.f)*7.7f);
    V front=dir(view.yaw,view.pitch).xy();
    const float vista=std::max(weight(view.eye+front*(reach*.52f)),weight(view.eye+front*reach));
    return std::max(here,vista*smooth((view.eye.z-18.f)/35.f));
}
}
