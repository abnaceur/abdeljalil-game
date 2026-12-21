#include "DriveGame.h"
#include <queue>
#include <functional>

namespace td {
namespace {
// A ground-level promenade can pass directly beneath an upper road.
float approach(V p,V goal){
    return std::sqrt(distance2(p,goal)+sq(5.f*(p.z-goal.z)));
}
}
Guidance Islands::navigate(V position,int id,V direction) const {
    Guidance result;
    int nodes=int(roads.size());
    if(nodes<2||id<0||id>=placeCount||!position.finite())return result;
    const V goal=point(id);
    result.origin=position;result.goal=goal;result.cooldown=1.35f;
    if(approach(position,goal)<16)return result;
    // Keep local jobs and lane-to-lane directions on the more detailed
    // Waterfront survey. Use both networks when either end is regional.
    if(id<districtStart){
        for(int i=0;i<waterfrontNodes;++i){
            if(distance2(roads[i].p,position)<sq(70.f)){nodes=waterfrontNodes;break;}
        }
    }
    constexpr float never=1e9f;
    std::vector<float> cost(nodes,never);
    std::vector<int> next(nodes,-1);
    using Entry=std::pair<float,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> open;
    auto add=[&](int vertex,float value,int follow) {
        if(value>=cost[vertex])return;
        cost[vertex]=value;next[vertex]=follow;
        open.emplace(value,vertex);
    };
    if(isRoadStop(id)) {
        // The exported arrival lane can differ from the departure lane.
        for(int n:stops[id-travelCount].arrivals)add(n,0.f,-1);
    }else{
        // For a pedestrian destination find nearby places to leave the car.
        float close=never;
        for(int i=0;i<nodes;++i)if(!roads[i].incoming.empty())close=std::min(close,approach(roads[i].p,goal));
        for(int i=0;i<nodes;++i) {
            const float dist=approach(roads[i].p,goal);
            if(dist<close+8.f&&!roads[i].incoming.empty())add(i,dist*2,-1);
        }
    }
    // A reverse shortest path tree avoids snapping the player onto a street
    // from which no legal sequence of directed turns reaches the destination.
    while(!open.empty()){
        const auto [d,n]=open.top();open.pop();
        if(d>cost[n])continue;
        for(int i:roads[n].incoming)if(i<nodes)add(i,d+distance(roads[n].p,roads[i].p),n);
    }
    float best=never;
    int head=-1;
    V start;
    for(int i=0;i<nodes;++i){
        int j=next[i];
        if(j<0)continue;
        const V a=roads[i].p,b=roads[j].p,v=b-a;
        const float t=sat((position-a).dot(v)/std::max(v.len2(),.0001f));
        const V q=mix(a,b,t);
        const float gap=approach(position,q);
        if(gap>best)continue;
        const float opposition=sat(-v.unit().dot(direction));
        float score=gap+opposition*8.f+std::min(cost[j]*.0002f,1.5f);
        if(score<best){best=score;head=j;start=q;}
    }
    if(head<0||approach(position,goal)<best+6.f)return result;
    result.road.drive=true;
    result.road.add(start);
    for(int i=head;i>=0;i=next[i])result.road.add(roads[i].p);
    result.error=distance(position,start);
    return result;
}

void DriveGame::previewPin(){
    if(flying()){mapPreview={};return;}
    if(!assignment())mapPreview=world.navigate(center(),selected,drivingNow()?dir(heading()):V{});
}
void DriveGame::togglePin(){
    if(assignment()){sound(Sfx::Cancel);return;}
    mapPin=mapPin==selected?-1:selected;
    if(mapPin>=0){
        previewPin();
        gps=mapPreview;
        notify(std::string("GPS   /   ")+mapName(mapPin));
    }else{
        gps={};notify("Pin cleared");
    }
    resume();
}
void DriveGame::updatePin(){
    if(mapPin<0||assignment())return;
    const V p=center(),goal=world.point(mapPin);
    if(distance2(p,goal)<sq(19.f)&&std::abs(p.z-goal.z)<3.7f){
        mapPin=-1;gps={};notify("Destination reached");sound(Sfx::Discover);return;
    }
    if(!drivingNow()||flying())return;
    gps.cooldown=std::max(0.f,gps.cooldown-.1f);
    if(gps.active()){
        const float from=std::max(0.f,gps.progress-30.f);
        const float to=std::min(gps.road.length(),gps.progress+100.f);
        gps.progress=gps.road.nearest(p,from,to,&gps.error);
    }
    if(gps.cooldown>0||distance2(gps.origin,p)<sq(12.f))return;
    const bool missed=gps.active()&&gps.error>16.f;
    const bool reversed=gps.active()&&car().speed>4&&
        std::abs(wrap(heading()-gps.road.along(gps.progress,6).yaw))>2.5f;
    if(missed||reversed||(!gps.active()&&approach(goal,p)>30.f)){
        gps=world.navigate(p,mapPin,dir(heading()));
    }
}
}
