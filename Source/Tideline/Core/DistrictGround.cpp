#include "Islands.h"

namespace td {
namespace {
V smaller(V a,V b){return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
V bigger(V a,V b){return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
constexpr unsigned walkable=1,travelFloor=2,closedRoof=4;
}
bool DistrictGround::load(Reader& in){
    static_assert(sizeof(Face)==40);
    if(!in.tag("TDE1"))return false;
    const int n=in.count(4000000);
    if(!n||in.count(districtCount)!=districtCount||in.remaining()<sizeof(Face)*n)return false;
    faces.resize(n);
    if(!in.read(faces.data(),sizeof(Face)*n))return false;
    for(const auto& t:faces)
        if(!(t.a.len2()<sq(40000)&&t.b.len2()<sq(40000)&&t.c.len2()<sq(40000))||t.flags>7)return false;
    boxes.reserve(n/3);
    index(0,n);
    return true;
}

// The build tool writes faces sorted by size and Morton code. Each node points
// to the first node outside its subtree, so queries need neither stack nor heap.
int DistrictGround::index(int begin,int end){
    const int here=int(boxes.size());
    boxes.emplace_back();
    V lo,hi;
    if(end-begin<=12){
        lo=hi=faces[begin].a;
        for(int i=begin;i<end;++i){
            const auto& t=faces[i];
            lo=smaller(lo,smaller(t.a,smaller(t.b,t.c)));
            hi=bigger(hi,bigger(t.a,bigger(t.b,t.c)));
        }
    }else{
        const int mid=(begin+end)/2;
        const int a=index(begin,mid);
        const int b=index(mid,end);
        lo=smaller(boxes[a].low,boxes[b].low);
        hi=bigger(boxes[a].high,boxes[b].high);
        end=begin;
    }
    boxes[here]={lo,hi,begin,end,int(boxes.size())};
    return here;
}

template<class Visitor> void DistrictGround::visit(V lo,V hi,Visitor action) const {
    for(int id=0;id<int(boxes.size());){
        const auto& b=boxes[id];
        if(hi.x<b.low.x||lo.x>b.high.x||hi.y<b.low.y||lo.y>b.high.y||
           hi.z<b.low.z||lo.z>b.high.z){id=b.next;continue;}
        for(int i=b.begin;i<b.end;++i)action(faces[i]);
        ++id;
    }
}

float DistrictGround::floor(V p,bool travel,float best) const {
    bool enclosed=false;
    // Spot tests can fall between separately rounded tile edges. Snap only
    // within 3 mm of a real edge and use its interpolated height.
    constexpr float seam=.003f;
    const V pad(seam,seam,.002f);
    visit(V(p.x,p.y,best)-pad,p+pad+up(travel?200.f:0.f),[&](const Face& t){
        if(!(t.flags&walkable))return;
        if(travel&&!(t.flags&(travelFloor|closedRoof)))return;
        const V d=p-t.a,u=t.b-t.a,v=t.c-t.a;
        const float det=u.cross2(v);
        if(std::abs(det)<1.e-10f)return;
        const float s=d.cross2(v)/det,q=u.cross2(d)/det;
        float z=t.a.z+s*u.z+q*v.z;
        if(s<0||q<0||s+q>1){
            if(std::max({t.a.x,t.b.x,t.c.x})<p.x-seam||std::min({t.a.x,t.b.x,t.c.x})>p.x+seam||
               std::max({t.a.y,t.b.y,t.c.y})<p.y-seam||std::min({t.a.y,t.b.y,t.c.y})>p.y+seam)return;
            auto close=[&](V a,V b){
                const V edge=b-a,to=(p-a).xy();
                const float f=sat(to.dot(edge)/std::max(edge.xy().len2(),1.e-12f));
                if((to-edge.xy()*f).len2()>sq(seam))return false;
                z=a.z+edge.z*f;
                return true;
            };
            if(!close(t.a,t.b)&&!close(t.b,t.c)&&!close(t.c,t.a))return;
        }
        if(travel&&(t.flags&closedRoof)){enclosed=true;return;}
        if(z>best&&z<p.z+.002f)best=z;
    });
    return enclosed?-50.f:best;
}

namespace {
// Clip a wall to the occupied vertical interval before testing the footprint.
// This leaves the underside of a high deck and the steps below the feet free.
int clip(const V* in,int count,V* out,float level,float sign){
    int n=0;
    V a=in[count-1];
    bool inside=(a.z-level)*sign>=0;
    for(int i=0;i<count;++i){
        const V b=in[i];
        const bool next=(b.z-level)*sign>=0;
        if(next!=inside)out[n++]=mix(a,b,(level-a.z)/(b.z-a.z));
        if(next)out[n++]=b;
        a=b;inside=next;
    }
    return n;
}
}

Contact DistrictGround::obstacle(V p,float radius,float height,float step,Contact hit) const {
    const float low=p.z+step+.0002f,high=p.z+height-.0002f;
    visit({p.x-radius,p.y-radius,low},{p.x+radius,p.y+radius,high},[&](const Face& t){
        if(t.flags&walkable)return;
        if(std::max({t.a.z,t.b.z,t.c.z})<low||std::min({t.a.z,t.b.z,t.c.z})>high)return;
        if(std::max({t.a.x,t.b.x,t.c.x})<p.x-radius||std::min({t.a.x,t.b.x,t.c.x})>p.x+radius||
           std::max({t.a.y,t.b.y,t.c.y})<p.y-radius||std::min({t.a.y,t.b.y,t.c.y})>p.y+radius)return;
        V verts[6]{t.a,t.b,t.c},tmp[6];
        int count=clip(verts,3,tmp,low,1);
        if(!count)return;
        count=clip(tmp,count,verts,high,-1);
        if(!count)return;
        V nearest;
        float dist2=1.e15f;
        bool positive=false,negative=false;
        V a=(verts[count-1]-p).xy();
        for(int i=0;i<count;++i){
            const V b=(verts[i]-p).xy(),edge=b-a;
            const float cross=a.cross2(b);
            positive|=cross>1.e-6f;negative|=cross< -1.e-6f;
            const V toward=-a-edge*sat(-a.dot(edge)/std::max(edge.len2(),1.e-12f));
            if(toward.len2()<dist2){dist2=toward.len2();nearest=toward;}
            a=b;
        }
        // Only a non-degenerate projected polygon can enclose the query.
        const bool inside=positive!=negative;
        if(!inside&&dist2>=sq(radius))return;
        const float dist=std::sqrt(dist2);
        float depth=radius+(inside?dist:-dist);
        if(depth<=hit.depth)return;
        V normal=(inside?-nearest:nearest).unit();
        if(normal.len2()<.5f)normal=(t.c-t.a).cross(t.b-t.a).xy().unit();
        if(normal.len2()<.5f)normal=V(1,0);
        hit={normal,depth,41,-1};
    });
    return hit;
}

float DistrictGround::cameraTrace(V start,V end,float radius,float limit) const {
    const V d=end-start,margin(radius,radius,radius);
    visit(smaller(start,end)-margin,bigger(start,end)+margin,[&](const Face& f){
        const V u=f.b-f.a,v=f.c-f.a,n=u.cross(v);
        const float det=n.dot(d);
        if(std::abs(det)<1.e-8f)return;
        const V w=start-f.a;
        const float t=-n.dot(w)/det;
        if(t<=0||t>=limit+.2f)return;
        const V q=w.cross(d);
        const float a=-q.dot(v)/det,b=q.dot(u)/det;
        if(a<0||b<0||a+b>1)return;
        const float contact=t-radius*n.length()/std::abs(det);
        if(contact>0)limit=std::min(limit,contact);
    });
    return limit;
}
}
