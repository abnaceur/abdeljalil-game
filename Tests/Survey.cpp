#include "Islands.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <cassert>
using namespace td;
int main() {
    std::ifstream in("Content/DriveData/Islands.td",std::ios::binary);
    const Bytes bytes{std::istreambuf_iterator<char>(in),{}};
    Islands w;
    assert(w.load(Reader(bytes)));
    std::printf("World has %zu hulls, %zu parking spaces, %zu starts\n",w.convexCount(),w.lots.size(),w.starts.size());
    int issues=0;
    for(auto& s:w.starts){
        auto hit=w.obstacle(s.p,.4,1.95,.32);
        std::printf("Start %.3f %.3f %.3f, group %d\n",s.p.x,s.p.y,s.p.z,hit.group);
        if(hit)++issues;
    }
    for(const auto& r:w.tracks) {
        int drop=0,hit=0,grade=0;
        float worst=0;
        for(float s=0;s<r.length();s+=.25f) {
            const auto q=r.along(s);
            const auto body=w.obstacle(q.p,r.drive?.9f:.34f,r.drive?1.7f:1.92f,.34f);
            float z=w.floor(q.p+up(.34f));
            worst=std::max(worst,std::abs(z-q.p.z));
            if(body&&hit++<5)std::printf("  at %.2fm obstacle group %d depth %.2f\n",s,body.group,body.depth);
            if(z<q.p.z-.29f&&drop++<5)std::printf("  drop at %.2fm z %.2f wanted %.2f\n",s,z,q.p.z);
            if(std::abs(z-q.p.z)>.28f)grade++;
        }
        std::printf("%.2f m, %d obstacles, %d drops, %d grade errors, max %.3f m\n",r.length(),hit,drop,grade,worst);
        issues+=hit+drop;
    }
    int blocked=0,unsupported=0;
    for(const auto& l:w.lots) {
        bool bad=false;
        for(float t:{-1.42f,0.f,1.42f}) {
            V p=l.p+dir(l.yaw)*t;
            if(w.obstacle(p,.88f,1.48f,.325f))bad=true;
        }
        blocked+=bad;
        if(w.floor(l.p+up(.4f))<0)++unsupported;
    }
    std::printf("Original parking spaces requiring adjustment %d. Missing ground %d\n",blocked,unsupported);
    return issues>0||unsupported!=0;
}
