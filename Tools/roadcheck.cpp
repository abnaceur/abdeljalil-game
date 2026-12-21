// Offline test of candidate GPS links against the actual Tideline simulation.
#include "Islands.h"
#include <cstdio>
#include <fstream>
#include <thread>
#include <unordered_map>
using namespace td;
namespace {
int key(V p){return int(std::floor(p.x/12.f))+8192*int(std::floor(p.y/12.f));}
struct Survey{
    Islands world;
    std::unordered_map<int,std::vector<int>> near;
    bool init(){
        std::ifstream file("Content/DriveData/Islands.td",std::ios::binary|std::ios::ate);
        if(!file)return false;
        Bytes input(file.tellg());file.seekg(0);
        if(!file.read(reinterpret_cast<char*>(input.data()),input.size())||!world.load(Reader(input)))return false;
        for(int i=0;i<int(world.lots.size());++i){
            const int origin=key(world.lots[i].p);
            for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)near[origin+8192*y+x].push_back(i);
        }
        return true;
    }
    bool parked(V p) const {
        const auto found=near.find(key(p));
        if(found==near.end())return false;
        for(int id:found->second){
            const auto& car=world.lots[id];
            const V d=p-car.p;
            if(std::abs(d.z)>1.72f||d.xy().len2()>sq(3.8f))continue;
            const V f=dir(car.yaw);
            if(std::abs(f.dot(d))<2.30f*car.scale+.94f&&std::abs(f.right().dot(d))<.91f*car.scale+.94f)return true;
        }
        return false;
    }
    unsigned char test(V a,V b) const {
        const float len=distance(a,b);
        if(len<.0005f||len>32.f||std::abs(a.z-b.z)>len*.22f)return 1;
        const int count=1+int(len/.66f);
        for(int i=0;i<=count;++i){
            const V p=mix(a,b,float(i)/count);
            const float z=world.floor(p+up(.36f));
            if(z<.16f)return 2;
            if(std::abs(p.z-z)>.28f)return 3;
            if(world.obstacle(p,.95f,1.85f,.31f))return 4;
            if(parked(p))return 5;
        }
        return 0;
    }
};
}
int main(){
    Survey survey;
    if(!survey.init())return 2;
    std::ifstream in(".work/Links.bin",std::ios::binary);
    std::uint32_t n=0,m=0;
    in.read((char*)&n,4);in.read((char*)&m,4);
    if(!n||!m||n>1000000||m>3000000)return 2;
    std::vector<V> points(n);
    std::vector<std::array<unsigned,2>> edges(m);
    in.read((char*)points.data(),sizeof(V)*n);in.read((char*)edges.data(),8*m);
    if(!in)return 2;
    for(auto& e:edges)if(e[0]>=n||e[1]>=n)return 2;
    std::vector<unsigned char> status(m);
    std::vector<std::thread> threads;
    constexpr int workers=6;
    for(int k=0;k<workers;++k)threads.emplace_back([&,k](){
        for(unsigned i=k;i<m;i+=workers){
            const auto& e=edges[i];
            status[i]=survey.test(points[e[0]],points[e[1]]);
        }
    });
    for(auto& worker:threads)worker.join();
    std::ofstream out(".work/Passable.bin",std::ios::binary);
    out.write((char*)status.data(),status.size());
    return out?0:2;
}
