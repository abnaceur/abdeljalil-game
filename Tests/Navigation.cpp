#include "Checks.h"
#include "DriveHUD.h"
#include "RoadFX.h"
using namespace td;
using namespace test;
using A=Action;

int main(){
    DriveGame g;
    REQUIRE_GAME(g.load(file("Islands")));
    auto& world=g.world;
    REQUIRE_GAME(world.stops.size()==34&&world.starts.size()==20);
    for(auto [stop,entry]:{std::pair{12,0},std::pair{13,1},std::pair{2,6},std::pair{26,7},
                           std::pair{28,9},std::pair{29,11},std::pair{30,12}}){
        int id=travelCount+stop;
        const auto& e=world.entrances[entry];
        const auto drop=world.point(id);
        const float metres=distance(e.p,drop);
        std::printf("%s GPS arrival %.1f m from the entrance.\n",g.mapName(id).c_str(),metres);
        // The new arcade extends to the back of a wide palm court.
        float limit=stop==13?33.f:(stop==28||stop==30)?30.f:25.f;
        REQUIRE_GAME(metres<limit&&e.local(drop).x>0);
    }
    int total=0,missing=0,badApproach=0;
    float miles=0,maxApproach=0;
    for(int i=travelCount;i<travelCount+gpsCount;++i)for(int j=travelCount;j<travelCount+gpsCount;++j){
        if(i==j)continue;
        const V p=world.point(i),q=world.point(j);
        Guidance nav=world.navigate(p,j);
        ++total;
        if(!nav.active()||distance(nav.road.pts.back(),q)>12){
            if(missing++<8)std::printf("No path %d-%d, length %.2f\n",i-travelCount+1,j-travelCount+1,nav.road.length());
            continue;
        }
        float gap=distance(p,nav.road.pts.front());
        if(gap>12&&badApproach++<8)std::printf("Approach %d-%d, gap %.2f m\n",i-travelCount+1,j-travelCount+1,gap);
        maxApproach=std::max(gap,maxApproach);
        REQUIRE_GAME(nav.road.length()+gap+10>distance(p,q));
        REQUIRE_GAME(nav.road.length()<30000);
        miles+=nav.road.length()*.001f;
    }
    std::printf("Routes %d/%d, total %.1f km. Longest connection to an approach lane %.2f m.\n",
                total-missing,total,miles,maxApproach);
    int blocked=0,grade=0,water=0,laneCount=0;
    float streetLength=0;
    for(auto& point:world.roads)for(int from:point.incoming){
        V a=world.roads[from].p,b=point.p;
        int samples=1+int(distance(a,b)/.66f);
        streetLength+=distance(a,b);
        ++laneCount;
        for(int k=1;k<=samples;++k){
            V v=mix(a,b,float(k)/samples);
            float z=world.floor(v+up(.36f));
            if(std::abs(z-v.z)>.32f&&grade++<4)std::printf("Grade %.1f %.1f %.2f vs %.2f\n",v.x,v.y,v.z,z);
            if(z<.05f)++water;
            auto impact=world.obstacle(v,.83f,1.65f,.35f);
            if(impact&&blocked++<4)std::printf("Blocked %.1f %.1f %.2f by %d\n",v.x,v.y,v.z,impact.group);
        }
    }
    std::printf("Checked %d directed lane segments (%.2f km). %d obstructions, %d grade mismatches, %d water.\n",
                laneCount,streetLength/1000,blocked,grade,water);
    REQUIRE_GAME(missing==0&&badApproach==0&&water==0&&blocked==0&&grade==0);
    REQUIRE_GAME(world.waterfrontNodes==17972&&world.roads.size()==183471&&laneCount==276931);
    // The final few metres of museum, park and lounge trips are on foot.
    // Both approaches must use the playable roads all the way to the district.
    for(int i=districtStart;i<placeCount;++i){
        const int from=travelCount+13;
        const auto a=world.navigate(world.point(from),i),b=world.navigate(world.point(i),from);
        REQUIRE_GAME(a.active()&&b.active()&&a.error<12&&b.error<235);
        REQUIRE_GAME(distance(a.road.pts.back(),a.goal)<235&&distance(b.road.pts.back(),b.goal)<12);
        REQUIRE_GAME(a.road.length()<65000&&b.road.length()<65000);
    }
    std::puts("Round trips between Shams Boutik and all 36 expanded destinations passed.");
    g.startRoam();button(g,A::Use);ticks(g,76);REQUIRE_GAME(g.drivingNow());
    button(g,A::Map);button(g,A::Right);REQUIRE_GAME(g.mapTab()==1&&g.selected==12);
    button(g,A::Right);REQUIRE_GAME(g.mapTab()==2&&g.selected==travelCount);
    for(int i=0;i<8;++i)button(g,A::Down);
    REQUIRE_GAME(g.mapPreview.active()&&g.selected==travelCount+8);
    button(g,A::Accept);REQUIRE_GAME(g.guided()&&g.mapPin==travelCount+8);
    const V first=g.gps.origin;
    RoadFX fx;fx.gather(g);REQUIRE_GAME(!fx.triangles.empty());
    Input in;in.forward=1;
    ticks(g,126,in);
    REQUIRE_GAME(g.guided());
    // Simulate a substantial off-route detour, then allow the normal GPS tick to reroute.
    g.car().p=world.point(travelCount+18);g.car().speed=0;
    ticks(g,20);
    REQUIRE_GAME(distance(first,g.gps.origin)>500&&g.gps.error<25&&g.guided());
    button(g,A::Map);REQUIRE_GAME(g.selected==travelCount+8);button(g,A::Right);
    REQUIRE_GAME(g.mapTab()==3&&g.selected==travelCount+13);
    button(g,A::Use);REQUIRE_GAME(g.mapPin==travelCount+13&&g.guided());
    g.car().p=world.point(travelCount+13);g.car().speed=0;ticks(g,16);
    REQUIRE_GAME(g.mapPin<0&&!g.guided());
    button(g,A::Map);button(g,A::Right);button(g,A::Use);
    button(g,A::Map);button(g,A::Use);REQUIRE_GAME(g.mapPin<0);
    g.startRace(0);button(g,A::Map);REQUIRE_GAME(g.rows()==travelCount);
    button(g,A::Use);REQUIRE_GAME(g.page==Page::Map&&g.race.active());
    button(g,A::Right);REQUIRE_GAME(g.selected==12&&g.mapEnd()==travelCount);
    button(g,A::Down);button(g,A::Accept);
    REQUIRE_GAME(g.currentPlace()==13&&!g.assignment());
    button(g,A::Map);button(g,A::Left);button(g,A::Left);
    for(int tab:{7,6,5}){
        REQUIRE_GAME(g.mapTab()==tab&&isLandmark(g.selected)&&g.mapEnd()-g.mapFirst()==12);
        button(g,A::Left);
    }
    REQUIRE_GAME(g.mapTab()==4&&g.selected==travelCount+26);
    button(g,A::Down);REQUIRE_GAME(g.mapPreview.active());
    button(g,A::Accept);REQUIRE_GAME(g.mapPin==travelCount+27);
    std::puts("GPS map, route preview, road overlays, reroute, pin change, arrival and clear passed.");
}
