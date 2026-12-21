#pragma once
#include "DriveTypes.h"
#include "Entrances.h"
#include <unordered_map>

namespace td {
constexpr std::array<const char*,20> landmarks{{
    "ADGM Promenade","Water Garden","Upper Plaza","The Galleria","Active Park","Al Maryah Blvd",
    "Gate District","Shams Boutik","Mangrove Place","Central Park","Al Fay Park","Al Reem Street",
    "Marsa Mina","42 Abu Dhabi","42 Computer Hall","Mina Fish Market","Cruise Terminal",
    "421 Arts Campus","42 Auditorium","42 Cafe"
}};
constexpr int travelCount=int(landmarks.size());
constexpr int gpsCount=34;
constexpr int districtStart=travelCount+gpsCount;
constexpr int districtCount=36;
constexpr int placeCount=districtStart+districtCount;
constexpr int landmarkCount=travelCount+districtCount;
constexpr float walkStep=.34f;
// The first Marina Walk riser starts 41 cm above the verge. Only the new
// district surfaces need extra clearance. Keep the western furniture solid.
constexpr float stairAllowance=.08f;
constexpr bool isRoadStop(int id){return id>=travelCount&&id<districtStart;}
constexpr bool isLandmark(int id){return id>=0&&id<placeCount&&!isRoadStop(id);}
constexpr V chartOrigin{-3450,-4300};
constexpr float chartSpan=7800;
constexpr V regionOrigin{-4608,-12288};
constexpr float regionWidth=36864,regionHeight=20736;
struct ChartView {V center;float span;};
inline ChartView chartView(int id){
    if(id<districtStart)return {chartOrigin+V(chartSpan/2,chartSpan/2),chartSpan};
    if(id<districtStart+8)return {{1160,-3760},2550};
    if(id<districtStart+12)return {{4850,-5870},10100};
    if(id<districtStart+22)return {{22340,0},3680};
    if(id<districtStart+24)return {{27450,1960},6600};
    return {{22450,-1000},2880};
}

struct Route {
    bool drive=false,loop=false;
    std::vector<V> pts;
    std::vector<float> metres;
    float length() const {return metres.empty()?0:metres.back();}
    V at(float s) const;
    Pose along(float s,float extent=1.5f) const;
    float nearest(V p,float start,float end,float* error=nullptr) const;
    void add(V p);
};

struct Parking : Pose {
    int kind=0;
    float scale=1;
};
struct Contact {
    V normal;
    float depth=0;
    int group=0;
    int vehicle=-1;
    explicit operator bool() const {return depth>0;}
};
struct DistrictPlace : Pose {std::string name;};
struct Passage {V a,b;};
// Shared by the desktop and Unreal builds. The eastern districts use the
// authored triangle surfaces to preserve ramps and overlapping floors.
class DistrictGround {
    struct Face {V a,b,c;std::uint32_t flags;};
    struct Box {V low,high;int begin,end,next;};
    std::vector<Face> faces;
    std::vector<Box> boxes;
    int index(int begin,int end);
    template<class Visitor> void visit(V lo,V hi,Visitor action) const;
public:
    bool load(Reader& in);
    float floor(V p,bool travel,float best) const;
    Contact obstacle(V p,float radius,float height,float step,Contact hit) const;
    float cameraTrace(V a,V b,float radius,float limit) const;
    size_t size() const {return faces.size();}
};
struct RoadPoint {
    V p;
    std::vector<int> incoming;
};
struct Destination {
    std::string name;
    std::vector<int> arrivals;
};
struct Guidance {
    Route road;
    float progress=0,error=0,cooldown=0;
    V origin,goal;
    float remaining() const {return road.length()-progress;}
    bool active() const {return remaining()>8.f;}
};

class Islands {
    struct Plane {V n;float d;};
    struct Hull {
        V center,half;
        int first=0,sides=0,count=0,group=0;
    };
    struct Paving {V a,b,c;};
    struct Cell {std::vector<int> hulls,paving;};
    std::vector<Hull> hulls;
    std::vector<Plane> planes;
    std::vector<Paving> sidewalk;
    std::unordered_map<int,Cell> cells;
    DistrictGround ground;
    static int grid(float p) {return int(std::floor(p*(1.f/16.f)));}
    static int key(int x,int y) {return 8192*y+x;}
    const Cell& cell(V p) const;
    bool interval(const Hull& h,V p,float& bottom,float& top) const;
    bool onSidewalk(V p) const;
public:
    std::array<Entrance,entranceCount> entrances{};
    std::vector<Parking> lots;
    std::vector<Route> tracks;
    std::vector<Pose> starts;
    std::vector<RoadPoint> roads;
    int waterfrontNodes=0;
    std::vector<Destination> stops;
    std::vector<Passage> passages;
    std::array<DistrictPlace,districtCount> districts;
    size_t districtFaces() const {return ground.size();}
    Pose spawn(int id) const {
        if(id>=districtStart)return districts[id-districtStart];
        return starts[id];
    }
    V point(int id) const {
        if(id>=districtStart)return districts[id-districtStart].p;
        if(id<int(starts.size()))return starts[id].p;
        return roads[stops[id-starts.size()].arrivals.front()].p;
    }
    Guidance navigate(V position,int id,V direction={}) const;
    bool load(Reader in);
    // Highest surface below p.z. Returns deep water where no ground exists.
    float floor(V p,bool travelSurface=false,float extraRise=0) const;
    Contact obstacle(V foot,float radius,float height,float step,float extraRise=0) const;
    float walkingFloor(V foot) const {return floor(foot+up(walkStep),false,stairAllowance);}
    Contact walkingObstacle(V foot,float radius,float height) const {
        return obstacle(foot,radius,height,walkStep,stairAllowance);
    }
    float cameraTrace(V start,V end,float radius=.18f) const;
    size_t convexCount() const {return hulls.size();}
};
}
