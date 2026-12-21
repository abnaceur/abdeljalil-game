#include "Boulevard.h"
#include "Checks.h"
#include "StreetContact.h"
#include <set>

using namespace test;
namespace {
void geometry(){
    std::ifstream stream("Linux/Data/Boulevard.td",std::ios::binary|std::ios::ate);
    REQUIRE_GAME(stream);
    Bytes bytes(size_t(stream.tellg()));stream.seekg(0);
    REQUIRE_GAME(stream.read(reinterpret_cast<char*>(bytes.data()),bytes.size()));
    Reader r(bytes);
    REQUIRE_GAME(r.tag("TMB1"));
    const int batches=r.count(50);
    REQUIRE_GAME(batches==4*boulevard::sections);
    std::set<std::string> expected;
    for(const char* kind:{"Deck","Arcade","Garden","Detail"})for(int i=0;i<boulevard::sections;++i)
        expected.insert("SM_MB_"+std::string(kind)+"_"+std::to_string(i));
    int triangles=0;
    for(int k=0;k<batches;++k){
        const auto name=r.name();
        REQUIRE_GAME(expected.erase(name)==1);
        const V origin=r.vec(),low=r.vec(),high=r.vec();
        REQUIRE_GAME(origin.x==136&&origin.z==10&&origin.y==49.f+40.f*(name.back()-'0'));
        REQUIRE_GAME(r.get<float>()>=100);
        const bool casts=r.count(1);
        REQUIRE_GAME(casts==(name.find("_Deck_")==std::string::npos));
        const int parts=r.count(16);
        REQUIRE_GAME(parts>0);
        for(int i=0;i<parts;++i){
            r.count(11);
            int n=r.count(500000),indices=r.count(1500000);
            REQUIRE_GAME(n>0&&indices>0&&indices%3==0);
            for(int j=0;j<n;++j){
                const V p=r.vec(),q=origin+p;
                REQUIRE_GAME(p.x>=low.x&&p.x<=high.x&&p.y>=low.y&&p.y<=high.y&&p.z>=low.z&&p.z<=high.z);
                REQUIRE_GAME(q.x>=boulevard::west-.01f&&q.x<=boulevard::east+.01f&&q.z>9.97f&&q.z<26);
                REQUIRE_GAME(q.y>=boulevard::start-.01f&&q.y<=boulevard::end+.01f);
                const auto normal=r.get<std::array<int8_t,4>>();
                V axis{float(normal[0]),float(normal[1]),float(normal[2])};
                REQUIRE_GAME(axis.len2()>sq(124)&&axis.len2()<sq(130));
                REQUIRE_GAME(std::isfinite(r.get<float>())&&std::isfinite(r.get<float>()));
            }
            for(int j=0;j<indices;++j)r.count(n-1);
            Bytes finish(n*8);
            REQUIRE_GAME(r.read(finish.data(),finish.size()));
            triangles+=indices/3;
        }
    }
    REQUIRE_GAME(expected.empty()&&r.done());
    std::printf("Al Maryah upper street, %d bounded sections, %d indexed triangles.\n",batches,triangles);
}

void clearances(DriveGame& g){
    auto& w=g.world;
    for(float y=30;y<229;y+=.4f){
        for(float x:{130.f,133.4f,138.4f,142.f}){
            const V p{x,y,9.997f};
            REQUIRE_GAME(std::abs(w.floor(p+up(.26f))-p.z)<.01f);
            REQUIRE_GAME(!w.obstacle(p,1.08f,2.72f,.3f));
        }
    }
    int steps=0;
    for(const auto& lane:g.walkways){
        if(lane.center.x+lane.radius<115||lane.center.x-lane.radius>164||
           lane.center.y+lane.radius<29||lane.center.y-lane.radius>229)continue;
        for(float t=0;t<lane.path.length();t+=.21f){
            const V p=lane.path.at(t);
            if(boulevard::weight(p)<=0)continue;
            ++steps;
            const auto hit=w.obstacle(p,.29f,1.83f,.3f);
            REQUIRE_GAME(!hit||hit.group!=27);
        }
    }
    REQUIRE_GAME(steps>1000);
    REQUIRE_GAME(w.obstacle({160.87f,180,10.14f},.28f,1.8f,.34f));
    REQUIRE_GAME(w.obstacle({119.20f,197,10.14f},.28f,1.8f,.34f));
    REQUIRE_GAME(!w.obstacle({159.8f,180,10.14f},.28f,1.8f,.34f));
    REQUIRE_GAME(!w.obstacle({119.8f,197,10.14f},.28f,1.8f,.34f));
    for(auto p:boulevard::bins)REQUIRE_GAME(w.obstacle(p+up(10.14f),.18f,1.8f,.34f));
    for(auto p:boulevard::directories)REQUIRE_GAME(w.obstacle(p+up(10.14f),.18f,1.8f,.34f));
    REQUIRE_GAME(w.obstacle(boulevard::cycleRack+up(10.14f),.18f,1.8f,.34f));
    const float trace=w.cameraTrace({157,180,11.6f},{162.8f,180,11.6f},.17f);
    REQUIRE_GAME(trace>.60f&&trace<.69f);
    REQUIRE_GAME(w.cameraTrace({138,148,12},{138,148,19},.17f)<.8f);
    std::printf("Four travel lanes, %d pavement samples, two storefronts and bridge clearance passed.\n",steps);
}

void presentation(DriveGame& g){
    for(const V p:std::array<V,6>{{{136,28,10},{136,230,10},{115,151,10},{164,151,10},{136,151,2},{136,151,23}}})
        REQUIRE_GAME(boulevard::weight(p)==0);
    REQUIRE_GAME(boulevard::weight({136,152,11})==1);
    REQUIRE_GAME(std::abs(boulevard::weight({136,36.5f,10})-.5f)<.001f);
    REQUIRE_GAME(boulevard::replacedShrub({151.08f,228.15f,10.56f}));
    REQUIRE_GAME(!boulevard::replacedShrub({151.08f,230.f,10.56f}));
    REQUIRE_GAME(!boulevard::replacedShrub({151.08f,228.15f,2.56f}));
    REQUIRE_GAME(boulevard::replacedPalm({151.08f,211.86f,10.61f}));
    REQUIRE_GAME(!boulevard::replacedPalm({151.08f,251.86f,10.61f}));
    g.startRoam(5);
    ticks(g,30);
    REQUIRE_GAME(g.available>=0&&g.cars[g.available].kind==5);
    REQUIRE_GAME(std::abs(g.camera.fov-46.5f)<.1f&&boulevard::weight(g.camera.eye)==1);
    REQUIRE_GAME(g.camera.eye.z>11.6f&&g.camera.eye.z<11.95f);
    button(g,Action::Use);ticks(g,90);
    REQUIRE_GAME(g.drivingNow()&&!g.interaction()&&g.camera.fov>=52.f);
    Input go;go.forward=1;ticks(g,200,go);
    REQUIRE_GAME(g.car().speed>15&&g.car().p.y<164&&g.car().p.y>116);
    Input stop;stop.brake=true;ticks(g,224,stop);
    button(g,Action::Use);ticks(g,90);
    REQUIRE_GAME(!g.drivingNow()&&!g.interaction()&&g.hero.grounded);
    g.warp(1);ticks(g,30);
    REQUIRE_GAME(boulevard::weight(g.center())==0&&std::abs(g.camera.fov-53.f)<.02f);
}
void arrivals(DriveGame& g){
    g.pause();
    g.menu(Page::PinPoint,5);
    REQUIRE_GAME(g.mapTab()==0&&g.mapName(g.selected)=="Al Maryah Blvd");
    button(g,Action::Accept);ticks(g,20);
    // The GT stays where the player left it earlier in this session.
    REQUIRE_GAME(g.live()&&g.currentPlace()==5&&g.hero.grounded);
    REQUIRE_GAME(boulevard::weight(g.camera.eye)==1);
    REQUIRE_GAME(distance(g.hero.p,V(140.06f,188.62f,10.f))<.1f);
    REQUIRE_GAME(boulevard::focusDepth(g.camera,g.hero.p)>1.f);
    Camera away=g.camera;
    away.yaw+=pi;
    REQUIRE_GAME(boulevard::focusDepth(away,g.hero.p)==0);
    // Click on the pavement and on the footprints of the new furniture.
    // A safe landing must leave standing room for both characters.
    g.profile.cfg.traffic=0;
    g.setCompanion(true);
    int accepted=0;
    auto click=[&](V spot){
        const auto before=g.hero.p;
        g.menu(Page::PinPoint);
        g.pinpoint.center=spot.xy();
        g.pinpoint.span=96;
        g.targets={{0,0,1,1,PinPoint::chart}};
        Input tap;tap.cursorX=tap.cursorY=.5f;tap.mouseMoved=true;tap.press(Action::Click);
        ticks(g,1,tap);
        if(!g.pinpoint.valid){
            REQUIRE_GAME(!g.live()&&distance(g.hero.p,before)==0);
            g.resume();
            return;
        }
        ticks(g,2);
        REQUIRE_GAME(g.live()&&g.hero.grounded&&g.showNora());
        REQUIRE_GAME(!g.world.walkingObstacle(g.hero.p,.34f,1.94f));
        REQUIRE_GAME(!g.world.walkingObstacle(g.nora.actor.p,.2f,.92f));
        ++accepted;
    };
    for(float x:{120.f,125.f,147.5f,155.f})
        for(float y=31;y<229;y+=3.f)click({x,y});
    for(auto p:boulevard::bins)click(p);
    for(auto p:boulevard::directories)click(p);
    click(boulevard::cycleRack);
    REQUIRE_GAME(accepted>=250);
    std::printf("Pin Point reached Al Maryah Blvd. %d custom landings with Nora passed.\n",accepted);
}
}
int main(){
    geometry();
    DriveGame game;
    REQUIRE_GAME(game.load(file("Islands"))&&game.loadWalks(Reader(file("Walks"))));
    clearances(game);
    presentation(game);
    std::puts("Al Maryah camera, enter, drive, exit and return to the Water Garden passed.");
    arrivals(game);
}
