#include "Islands.h"
#include "Boulevard.h"

namespace td {
void Route::add(V p) {
    if(!pts.empty() && distance(p,pts.back())<.0005f) return;
    metres.push_back(pts.empty()?0:length()+distance(pts.back(),p));
    pts.push_back(p);
}

V Route::at(float s) const {
    const float total=length();
    if(total<=0) return {};
    if(loop) {s=std::fmod(s,total);if(s<0)s+=total;}
    if(s<=0)return pts.front();
    if(s>=total)return pts.back();
    const size_t i=std::upper_bound(metres.begin(),metres.end(),s)-metres.begin();
    return mix(pts[i-1],pts[i],(s-metres[i-1])/(metres[i]-metres[i-1]));
}
Pose Route::along(float s,float extent) const {
    return {at(s),(at(s+extent)-at(s-extent)).angle()};
}
float Route::nearest(V p,float start,float end,float* error) const {
    float best=1e12f,station=start;
    size_t i=std::max<size_t>(1,std::lower_bound(metres.begin(),metres.end(),start)-metres.begin());
    for(;i<pts.size()&&metres[i-1]<=end;++i){
        const V a=pts[i-1],v=pts[i]-a;
        const float t=sat((p-a).dot(v)/v.len2());
        const float d=distance2(a+v*t,p);
        if(d<best) {best=d;station=mix(metres[i-1],metres[i],t);}
    }
    if(error)*error=std::sqrt(best);
    return clamp(station,start,end);
}

const Islands::Cell& Islands::cell(V p) const {
    static const Cell empty;
    auto it=cells.find(key(grid(p.x),grid(p.y)));
    return it==cells.end()?empty:it->second;
}

bool Islands::load(Reader in) {
    *this=Islands{};
    if(!in.tag("TDI6"))return false;
    const int count=in.count(200000),carCount=in.count(50000);
    const int routes=in.count(30),spawns=in.count(100);
    if(routes!=11||spawns!=travelCount||carCount<1)return false;
    hulls.reserve(count);
    planes.reserve(count*8);
    auto addHull=[&](const Hull& h){
        const int i=int(hulls.size());
        hulls.push_back(h);
        // Cell queries for ground and moving discs need no allocation or de-duplication.
        const V margin=h.half+V(1.5f,1.5f);
        for(int y=grid(h.center.y-margin.y);y<=grid(h.center.y+margin.y);++y)
            for(int x=grid(h.center.x-margin.x);x<=grid(h.center.x+margin.x);++x)
                cells[key(x,y)].hulls.push_back(i);
    };
    for(int i=0;i<count&&in.ok;++i) {
        Hull h;
        h.center=in.vec();h.half=in.vec();
        h.sides=in.count(1024);h.count=h.sides+in.count(1024);
        h.group=in.count(64);h.first=int(planes.size());
        if(!in.ok||h.sides<3||h.count<=h.sides||h.center.length()>40000||h.half.length()>6000)return false;
        for(int k=0;k<h.count;++k) {
            Plane plane;
            plane.n.x=in.get<float>();plane.n.y=in.get<float>();
            if(k>=h.sides)plane.n.z=in.get<float>();
            plane.d=in.get<float>();
            if(!in.ok||!plane.n.finite()||!std::isfinite(plane.d))return false;
            planes.push_back(plane);
        }
        addHull(h);
    }
    for(int i=0;i<carCount&&in.ok;++i) {
        Parking p;
        p.kind=in.count(4);p.p=in.vec();p.yaw=in.get<float>();p.scale=in.get<float>();
        if(!in.ok||p.p.length()>40000||!std::isfinite(p.yaw)||!(p.scale>.3f&&p.scale<3.f))return false;
        lots.push_back(p);
    }
    for(int i=0;i<routes&&in.ok;++i) {
        Route r;
        const int n=in.count(50000);
        r.drive=in.count(1)!=0;
        r.loop=in.count(1)!=0;
        for(int j=0;j<n&&in.ok;++j)r.add(in.vec());
        if(!in.ok||r.length()<20)return false;
        if(r.loop)r.add(r.pts.front());
        tracks.push_back(std::move(r));
    }
    for(int i=0;i<spawns&&in.ok;++i) {
        Pose p{in.vec(),in.get<float>()};
        starts.push_back(p);
    }
    const int n=in.count(200000);
    auto point=[&in]() {return V{in.get<float>(),in.get<float>()};};
    for(int i=0;i<n&&in.ok;++i) {
        Paving s{point(),point(),point()};
        if(!in.ok||!(s.a.length()<10000&&s.b.length()<10000&&s.c.length()<10000))return false;
        sidewalk.push_back(s);
        for(int y=grid(std::min({s.a.y,s.b.y,s.c.y}));y<=grid(std::max({s.a.y,s.b.y,s.c.y}));++y)
            for(int x=grid(std::min({s.a.x,s.b.x,s.c.x}));x<=grid(std::max({s.a.x,s.b.x,s.c.x}));++x)
                cells[key(x,y)].paving.push_back(i);
    }
    const int vertices=in.count(100000),edges=in.count(200000),destinations=in.count(64);
    if(!in.ok||vertices<2||edges<1||destinations!=gpsCount)return false;
    roads.resize(vertices);
    for(auto& r:roads){
        r.p=in.vec();
        if(!in.ok||r.p.length()>10000)return false;
    }
    for(int i=0;i<edges;++i){
        int a=in.count(vertices-1),b=in.count(vertices-1);
        if(!in.ok||a==b||distance2(roads[a].p,roads[b].p)>sq(40.f))return false;
        roads[b].incoming.push_back(a);
    }
    stops.resize(destinations);
    for(auto& d:stops){
        d.name=in.name();
        int arrivals=in.count(16);
        if(!in.ok||!arrivals||d.name.empty())return false;
        for(int j=0;j<arrivals;++j)d.arrivals.push_back(in.count(vertices-1));
    }
    if(in.count(entranceCount)!=int(entranceCount))return false;
    for(auto& gate:entrances){
        gate.p=in.vec();gate.yaw=in.get<float>();
        gate.halfWidth=in.get<float>();gate.height=in.get<float>();
        if(!std::isfinite(gate.yaw)||!(gate.halfWidth>.7f&&gate.halfWidth<3.f&&gate.height>2&&gate.height<5))return false;
        for(auto& panel:gate.leaves){
            panel.mesh=in.name();panel.closed=in.vec();panel.open=in.vec();
            if(panel.mesh.empty()||distance(gate.p,panel.open)>5||distance(gate.p,panel.closed)>2)return false;
        }
    }
    if(!ground.load(in))return false;
    for(auto& place:districts){
        place.name=in.name();
        place.p=in.vec();
        place.yaw=in.get<float>();
        if(!in.ok||place.name.empty()||place.p.length()>40000||!std::isfinite(place.yaw))return false;
        float z=floor(place.p+up(.35f));
        if(std::abs(z-place.p.z)>.4f)return false;
        place.p.z=z;
    }
    for(Pose& s:starts){
        float z=floor(s.p);
        if(z<0||std::abs(z-s.p.z+1.f)>.4f)return false;
        s.p.z=z;
    }
    // The new map already contains all fixed walls, counters and floors.
    // Aim the original landmark shortcuts at their new pedestrian approaches.
    auto entryStart=[&](int id,int gate,float offset){
        const auto& e=entrances[gate];
        V p=e.position(offset);
        p.z=floor(p+up(.38f));
        starts[id]={p,wrap(e.yaw+pi)};
    };
    entryStart(3,5,5.3f);
    entryStart(7,1,6.4f);
    entryStart(8,0,8.9f);
    // The supplied road destinations mark the whole development. Keep the
    // road network intact and finish at a through lane facing the public doors.
    std::vector<bool> outgoing(roads.size());
    for(const auto& road:roads)for(int from:road.incoming)outgoing[from]=true;
    for(auto& stop:stops){
        if(stop.name!="Mangrove Place"&&stop.name!="Shams Boutik")continue;
        const auto& gate=entrances[stop.name=="Mangrove Place"?0:1];
        float closest=distance2(gate.p,roads[stop.arrivals.front()].p);
        int lane=-1;
        for(size_t i=0;i<roads.size();++i){
            const auto& rd=roads[i];
            const float gap=distance2(gate.p,rd.p);
            if(!outgoing[i]||rd.incoming.empty()||gap>=closest)continue;
            const auto local=gate.local(rd.p);
            if(local.x<3.f||std::abs(local.z)>1.f)continue;
            closest=gap;lane=int(i);
        }
        if(lane>=0)stop.arrivals.assign(1,lane);
    }
    // Preserve arrival IDs from the original lane survey. District edges
    // can join them at either end, including through the Mina overlap.
    if(!in.tag("TDN1")||in.count(vertices)!=vertices)return false;
    waterfrontNodes=vertices;
    const int extra=in.count(500000),links=in.count(1000000);
    if(!in.ok||extra<1||links<1||in.remaining()<extra*sizeof(V)+links*8u)return false;
    const int total=vertices+extra;
    roads.resize(total);
    for(int i=vertices;i<total;++i){
        roads[i].p=in.vec();
        if(!in.ok||roads[i].p.length()>40000)return false;
    }
    for(int i=0;i<links;++i){
        const int a=in.count(total-1),b=in.count(total-1);
        if(!in.ok||a==b||(a<vertices&&b<vertices))return false;
        float d=distance2(roads[a].p,roads[b].p);
        if(d<sq(.0005f)||d>sq(32.f))return false;
        roads[b].incoming.push_back(a);
    }
    if(!in.tag("TDP1"))return false;
    const int segments=in.count(50000);
    if(!segments||in.remaining()!=segments*2*sizeof(V))return false;
    passages.resize(segments);
    for(auto& edge:passages){
        edge.a=in.vec();edge.b=in.vec();
        if(!in.ok||edge.a.length()>40000||edge.b.length()>40000)return false;
    }
    if(!in.done())return false;
    // Solid faces of the Al Maryah shop windows, awning, garage screens
    // and bridge soffit. Keep the original street and upper walkway floors.
    auto enclosure=[&](V low,V high){
        const V d=(high-low)*.5f;
        addHull({low+d,d,int(planes.size()),4,6,27});
        planes.insert(planes.end(),{
            {{1,0,0},d.x},{{-1,0,0},d.x},{{0,1,0},d.y},{{0,-1,0},d.y},
            {{0,0,1},d.z},{{0,0,-1},d.z}});
    };
    enclosure({160.96f,32.81f,10.14f},{163.1f,229.f,16.62f});
    enclosure({160.07f,32.81f,15.09f},{161.1f,229.f,16.62f});
    enclosure({115.5f,130.61f,10.14f},{117.87f,221.21f,23.5f});
    enclosure({118.27f,189.9f,10.14f},{119.18f,204.1f,15.5f});
    enclosure({115.65f,141.41f,17.63f},{162.35f,154.6f,18.08f});
    for(const auto& p:boulevard::bins)
        enclosure(p+V(-.274f,-.455f,10.14f),p+V(.274f,.455f,11.19f));
    for(const auto& p:boulevard::directories)
        enclosure(p+V(-.455f,-.14f,10.14f),p+V(.455f,.14f,12.66f));
    for(int i=-1;i<=1;++i){
        const V p=boulevard::cycleRack+V(.122f,i*1.65f);
        enclosure(p+V(-.04f,-.414f,10.14f),p+V(.04f,.414f,11.024f));
    }
    enclosure(boulevard::cycleRack+V(-.39f,-.94f,10.14f),boulevard::cycleRack+V(.151f,.94f,11.3f));
    for(Parking& s:lots) {
        const float z=floor(s.p+up(.3f));
        if(z>0&&std::abs(z-s.p.z)<.35f)s.p.z=std::max(z,s.p.z);
    }
    return true;
}

bool Islands::interval(const Hull& h,V p,float& bottom,float& top) const {
    const V q=(p-h.center).xy();
    bottom=h.center.z-h.half.z;top=h.center.z+h.half.z;
    for(int i=h.first+h.sides;i<h.first+h.count;++i){
        const Plane& s=planes[i];
        float z=h.center.z+(s.d-s.n.dot(q))/s.n.z;
        if(s.n.z>0)top=std::min(z,top);
        else bottom=std::max(z,bottom);
    }
    return bottom<=top+.0005f;
}

bool Islands::onSidewalk(V p) const {
    for(int i:cell(p).paving){
        const Paving& t=sidewalk[i];
        const float a=(t.b-t.a).cross2(p-t.a),b=(t.c-t.b).cross2(p-t.b),c=(t.a-t.c).cross2(p-t.c);
        if((a>=0&&b>=0&&c>=0)||(a<=0&&b<=0&&c<=0))return true;
    }
    return false;
}
float Islands::floor(V p,bool travelSurface,float extraRise) const {
    float best=-50;
    int layer=0;
    for(int index:cell(p).hulls) {
        const Hull& h=hulls[index];
        const V q=p-h.center;
        if(std::abs(q.x)>h.half.x+.001f||std::abs(q.y)>h.half.y+.001f||
           q.z< -h.half.z||h.center.z+h.half.z<=best)continue;
        bool inside=true;
        for(int i=h.first;i<h.first+h.sides;++i) {
            if(planes[i].n.dot(q)>planes[i].d+.001f){inside=false;break;}
        }
        float bottom,top;
        if(inside&&interval(h,p,bottom,top)&&top<=p.z+.0001f&&top>best){
            // A map click has no altitude. Choose the upper street, bridge or
            // promenade here, never a roof, tree, parked prop or boat.
            if(travelSurface){
                if(h.group>=11&&h.group<=17)continue;
                const bool elevated=h.group==1||h.group==9||h.group==21||h.group==30;
                // Group 40 is the sloped ground of the eastern gardens.
                if(h.group!=40&&top>(elevated?11.2f:3.25f))continue;
            }
            best=top;layer=h.group;
        }
    }
    if((layer==20||layer==32)&&std::abs(best-2.465f)<.003f&&p.z>=2.56f&&onSidewalk(p))best=2.56f;
    return ground.floor(p+up(extraRise),travelSurface,best);
}

Contact Islands::obstacle(V foot,float radius,float height,float step,float extraRise) const {
    Contact hit;
    for(int index:cell(foot).hulls) {
        const Hull& h=hulls[index];
        V q=foot-h.center;
        if(std::abs(q.x)>h.half.x+radius||std::abs(q.y)>h.half.y+radius||
           q.z+step>=h.half.z||q.z+height<=-h.half.z)continue;
        float minDepth=1.e6f;
        V normal;
        for(int i=h.first;i<h.first+h.sides;++i) {
            const Plane& plane=planes[i];
            const float depth=radius+plane.d-plane.n.dot(q);
            if(depth<minDepth){minDepth=depth;normal=plane.n;if(depth<=hit.depth)break;}
        }
        if(minDepth<=hit.depth)continue;
        float low,high;
        if(!interval(h,foot,low,high)||high<=foot.z+step||low>=foot.z+height)continue;
        hit={normal,minDepth,h.group,-1};
    }
    return ground.obstacle(foot,radius,height,step+extraRise,hit);
}

// Trim the camera spring against the expanded convex solids, including overhangs.
float Islands::cameraTrace(V start,V end,float radius) const {
    const V ray=end-start;
    float limit=1;
    const int steps=1+int(ray.length()/1.f);
    int last=-100000000;
    for(int k=0;k<=steps;++k) {
        const V p=start+ray*(float(k)/steps);
        const int id=key(grid(p.x),grid(p.y));
        if(id==last)continue;
        last=id;
        for(int index:cell(p).hulls) {
            const Hull& h=hulls[index];
            const V local=start-h.center;
            float a=0,b=limit;
            for(int i=h.first;i<h.first+h.count;++i) {
                const Plane& plane=planes[i];
                const float d=plane.d+radius-plane.n.dot(local);
                const float speed=plane.n.dot(ray);
                if(std::abs(speed)<.000001f){if(d<0){b=-1;break;}}
                else if(speed<0)a=std::max(a,d/speed);
                else b=std::min(b,d/speed);
                if(a>b)break;
            }
            if(a>0&&a<=b)limit=std::min(limit,a);
        }
    }
    return ground.cameraTrace(start,end,radius,limit);
}
}
