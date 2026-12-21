// Bake connected, walkable strips on the actual island collision and sidewalk data.
#include "Islands.h"
#include <fstream>
#include <cstdio>
#include <unordered_map>
#include <iterator>
using namespace td;

namespace {
Islands world;
struct Space {
    std::unordered_map<int,std::vector<V>> buckets;
    int key(V p) const {return int(std::floor(p.x*.125f))+8192*int(std::floor(p.y*.125f));}
    void add(V p){buckets[key(p)].push_back(p);}
    bool near(V p,float width) const {
        const int k=key(p);
        for(int y=-1;y<2;++y)for(int x=-1;x<2;++x){
            auto it=buckets.find(k+x+y*8192);
            if(it==buckets.end())continue;
            for(V other:it->second)if(distance2(other,p)<sq(width))return true;
        }
        return false;
    }
} parking,covered,lanes;
std::vector<Route> paths;

void keep(Route& chunk){
    if(chunk.length()>15){
        const int n=std::max(1,int(chunk.length()/34.f+.5f));
        for(int i=0;i<n;++i){
            const float a=float(i)/n*chunk.length()+.3f;
            const float b=float(i+1)/n*chunk.length()-.65f;
            Route out;
            for(float at=a;at<b;at+=1.3f)out.add(chunk.at(at));
            out.add(chunk.at(b));
            // Interpolating a bend can shorten a corner near a tree trunk.
            // Check the exact polyline the game follows, including both ends.
            bool clear=out.length()>13;
            int steps=int(out.length()/.11f)+1;
            for(int k=0;clear&&k<=steps;++k){
                V p=out.at(out.length()*k/steps);
                clear=!world.obstacle(p,.49f,1.94f,.29f)&&
                      std::abs(world.floor(p+up(.33f))-p.z)<.08f&&
                      !parking.near(p,1.74f)&&!lanes.near(p,2.16f);
            }
            if(clear){
                for(V p:out.pts)covered.add(p);
                paths.push_back(std::move(out));
            }
        }
    }
    chunk={};
}
bool usable(V& p,float streetHeight,bool sidewalk){
    p.z=world.floor(p+up(.39f));
    if(p.z<.35f||std::abs(p.z-streetHeight)>.29f)return false;
    if(sidewalk&&(p.z-streetHeight<.067f||p.z-streetHeight>.18f))return false;
    if(covered.near(p,3.7f)||parking.near(p,1.88f)||lanes.near(p,2.4f))return false;
    if(world.obstacle(p,.81f,1.94f,.28f))return false;
    for(V d:{V(.57f,0),V(-.57f,0),V(0,.57f),V(0,-.57f)}){
        if(std::abs(world.floor(p+up(.15f)+d)-p.z)>.051f)return false;
    }
    return true;
}
void inspect(const Route& r,float offset,bool sidewalk,bool level=false) {
    Route chunk;
    for(float d=0;d<r.length();d+=.8f){
        const auto q=r.along(d,2.5f);
        V p=q.p+dir(q.yaw).right()*offset;
        const bool valid=usable(p,q.p.z,sidewalk)&&(!level||std::abs(p.z-q.p.z)<.051f);
        if(!valid||(!chunk.pts.empty()&&(distance(chunk.pts.back(),p)>1.3f||
           std::abs(p.z-chunk.pts.back().z)>.06f)))keep(chunk);
        if(!valid)continue;
        if(!chunk.pts.empty()&&distance(chunk.pts.back(),p)<.35f)continue;
        chunk.add(p);
    }
    keep(chunk);
}
void promenade(V a,V b){
    Route r;r.add(a);r.add(b);inspect(r,0,false,true);
}
}
int main(){
    std::ifstream in("Content/DriveData/Islands.td",std::ios::binary);
    Bytes bytes{std::istreambuf_iterator<char>(in),{}};
    if(!world.load(Reader(bytes)))return 1;
    for(const auto& node:world.roads)for(int i:node.incoming){
        V a=world.roads[i].p;
        int n=1+int(distance(a,node.p)/1.52f);
        for(int k=0;k<n;++k)lanes.add(mix(a,node.p,float(k)/n));
    }
    for(const auto& c:world.lots)for(float d:{-1.68f,0.f,1.68f})parking.add(c.p+dir(c.yaw)*d);
    // Raised boulevards, squares and the waterfront promenades.
    for(float x:{148.3f,124.1f,151.5f,119.8f})promenade({x,-191,10.14f},{x,277,10.14f});
    for(float x:{-107.f,-101.f,-82.f,-67.f})promenade({x,-189,2.4f},{x,236,2.4f});
    for(float y:{-15.f,15.f,-24.f,24.f})promenade({-102,y,2.4f},{-36,y,2.4f});
    for(float y:{-46.f,-38.f,26.f,42.f})promenade({-58,y,10.14f},{209,y,10.14f});
    for(int i:{3,4,5})for(float lateral:{1.35f,-1.35f,0.f})inspect(world.tracks[i],lateral,false);
    const int parks=int(paths.size());
    for(int i:{0,1,2,6,7})for(float x:{8.5f,6.25f,10.8f,13.5f,4.25f,16.f,18.f})
        for(float sign:{1.f,-1.f})inspect(world.tracks[i],x*sign,true);
    const int boulevards=int(paths.size())-parks;
    for(const auto& stop:world.stops)for(int id:stop.arrivals){
        const auto& node=world.roads[id];
        if(node.incoming.empty())continue;
        V dirn=(node.p-world.roads[node.incoming[0]].p).xy().unit();
        Route near;near.add(node.p-dirn*100);near.add(node.p+dirn*100);
        for(float x:{7.f,10.5f,4.25f,14.f,17.f})for(float sign:{1.f,-1.f})inspect(near,x*sign,true);
    }
    // Spread people along the port promenades and public forecourts. Keep
    // the original route order stable for residents in the existing districts.
    for(int i:{9,10})for(float lateral:{1.35f,-1.35f,0.f})inspect(world.tracks[i],lateral,false);
    for(const auto& gate:world.entrances){
        for(float away:{4.4f,7.8f,12.f}){
            Route front;
            front.add(gate.position(away,-28));front.add(gate.position(away,28));
            inspect(front,0,false);
        }
    }
    std::ofstream out(".work/Walks.td",std::ios::binary);
    auto write=[&](unsigned n){out.write(reinterpret_cast<const char*>(&n),4);};
    out.write("TDW1",4);write(unsigned(paths.size()));float total=0;
    for(auto& path:paths){
        write(unsigned(path.pts.size()));
        out.write(reinterpret_cast<const char*>(path.pts.data()),path.pts.size()*sizeof(V));
        total+=path.length();
    }
    std::printf("%zu walkway sections, %.2f km. %d in parks and on plazas, %d on boulevards.\n",
                paths.size(),total/1000,parks,boulevards);
    for(auto& place:world.starts){
        int close=0;
        for(auto& path:paths)if(distance(place.p,path.at(path.length()*.5f))<90)++close;
        std::printf("At %.0f %.0f %.1f, %d within 90 m.\n",place.p.x,place.p.y,place.p.z,close);
    }
    return !out.good()||paths.size()<12;
}
