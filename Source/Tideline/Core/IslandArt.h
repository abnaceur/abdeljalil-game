#pragma once
#include "Maryah.h"

// A compact, shared placement list. Both runtimes hide the corresponding
// original visible instances only after all replacement assets have loaded.
// The original gameplay collision, route graph and landmarks stay in place.
namespace td::maryah {
struct Placement {
    V origin;
    float yaw=0;
    V scale{1,1,1};
};
struct Design {
    std::string name,lod;
    float change=0,range=0;
    bool shadow=true;
    std::vector<Placement> instances;
};
struct Art {
    std::vector<std::string> swaps;
    std::vector<Design> designs;
    bool load(Reader input) {
        if(!input.tag("TMA1"))return false;
        Art next;
        const int n=input.count(64);
        for(int i=0;i<n;++i){
            auto name=input.name();
            if(name.find("SM_AM_")!=0||name.size()<7)return false;
            next.swaps.push_back(name);
        }
        next.designs.resize(input.count(512));
        if(next.designs.empty())return false;
        for(auto& d:next.designs){
            d.name=input.name();d.lod=input.name();
            d.change=input.get<float>();d.range=input.get<float>();
            d.shadow=input.count(1)!=0;
            const int count=input.count(100000);
            if(d.name.find("SM_AMI_")!=0||(!d.lod.empty()&&d.lod!=d.name+"_Far")||count<1||
               !(d.range>0&&d.range<3000&&d.change>=0&&d.change<d.range)||
               (d.change==0)!=d.lod.empty())return false;
            d.instances.resize(count);
            for(auto& instance:d.instances){
                instance.origin=input.vec();instance.yaw=input.get<float>();instance.scale=input.vec();
                auto s=instance.scale;
                if(!input.ok||!std::isfinite(instance.yaw)||instance.origin.len2()>sq(2500.f)||
                    std::min({s.x,s.y,s.z})<=0||std::max({s.x,s.y,s.z})>30)return false;
            }
        }
        if(!input.done())return false;
        *this=std::move(next);
        return true;
    }
    bool replaces(const std::string& name) const {
        return std::find(swaps.begin(),swaps.end(),name)!=swaps.end();
    }
    static bool onIsland(V p) {
        return p.x>=-192.f&&p.x<=560.f&&p.y>=-1371.f&&p.y<=1099.f&&inland(p)>0;
    }
};
}
