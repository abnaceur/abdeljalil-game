#include "Checks.h"
#include "DriveHUD.h"
#include <map>
#include <set>
using namespace test;
namespace {
using A=Action;
void crossBridge(DriveGame& game,const std::vector<V>& points,int id){
    REQUIRE_GAME(points.size()>10);
    game.startRoam(id);
    float maxSeparation=0;
    bool wentUp=false;
    int frames=0;
    for(auto goal:points){
        for(int attempt=0;(goal-game.hero.p).xy().length()>.28f&&attempt<120;++attempt){
            const float yaw=(goal-game.hero.p).angle()-game.camera.yaw;
            Input in;in.forward=std::cos(yaw);in.steer=std::sin(yaw);
            in.sprint=true;
            ticks(game,1,in);++frames;
            REQUIRE_GAME(game.showNora());
            maxSeparation=std::max(maxSeparation,distance(game.hero.p,game.nora.actor.p));
            if(game.hero.p.z>6)wentUp=true;
        }
        if(distance(goal,game.hero.p)>1.f){
            std::fprintf(stderr,"Crossing %d stopped after %d frames at %.3f %.3f %.3f, goal %.3f %.3f %.3f\n",
                id,frames,game.hero.p.x,game.hero.p.y,game.hero.p.z,goal.x,goal.y,goal.z);
            REQUIRE_GAME(false);
        }
    }
    ticks(game,120);
    std::printf("Bridge %d, %d frames, largest distance to Nora %.2f m\n",id,frames,maxSeparation);
    REQUIRE_GAME(wentUp&&game.hero.grounded&&game.showNora()&&maxSeparation<5);
    REQUIRE_GAME(distance(points.back(),game.hero.p)<1.5f&&distance(game.hero.p,game.nora.actor.p)<1.95f);
}
}
int main(){
    DriveGame game;Hud hud;
    REQUIRE_GAME(game.load(file("Islands"))&&game.loadWalks(Reader(file("Walks")))&&hud.load(Reader(file("Type"))));
    auto& w=game.world;
    REQUIRE_GAME(w.lots.size()==26640&&w.districtFaces()==1801672);
    std::ifstream input(".work/IslandRoutes.txt");
    V q;
    std::map<std::string,int> faults;
    std::set<std::string> paths;
    std::string kind,section,name;
    std::vector<V> stand,marina;
    int samples=0,missing=0,walls=0;
    while(input>>q.x>>q.y>>q.z>>kind>>section){
        std::getline(input,name);
        ++samples;paths.insert(section+name);
        if(section=="CircuitWalks")(name.find("stand")!=std::string::npos?stand:marina).push_back(q);
        V p=q;
        p.z=w.floor(q+up(.325f));
        auto hit=w.walkingObstacle(p,.32f,1.80f);
        if(std::abs(p.z-q.z)>.40f||hit){
            if(std::abs(p.z-q.z)>.40f)++missing;
            if(hit)++walls;
            ++faults[section+name];
            if(missing+walls<24)
                std::fprintf(stderr,"%.3f %.3f Z %.3f wanted %.3f group %d depth %.4f %s\n",
                        q.x,q.y,p.z,q.z,hit.group,hit.depth,name.c_str());
        }
    }
    for(const auto& f:faults)std::printf("%d %s\n",f.second,f.first.c_str());
    std::printf("%d samples, %zu route and stop names, %d missing floors and %d obstructions\n",samples,paths.size(),missing,walls);
    REQUIRE_GAME(samples==47650&&paths.size()==584);
    game.setCompanion(true);
    game.startRoam();
    for(int id=districtStart;id<placeCount;++id){
        game.pause();
        game.menu(Page::PinPoint,id);
        const auto& frame=hud.draw(game,1920,1080);
        REQUIRE_GAME(!frame.vertices.empty());
        const auto& pin=game.pinpoint;
        const V diff=(w.point(id)-pin.center).xy();
        REQUIRE_GAME(std::max(std::abs(diff.x),std::abs(diff.y))<pin.span*.48f);
        button(game,A::Accept);
        ticks(game,12);
        std::printf("Stop %d %s at %.3f %.3f %.3f. Ground %d, Nora %d, gap %.2f\n",id,game.mapName(id).c_str(),
                    game.center().x,game.center().y,game.center().z,game.hero.grounded,game.showNora(),
                    distance(game.center(),game.nora.actor.p));
        REQUIRE_GAME(game.live()&&game.hero.grounded&&game.profile.lastPlace==id&&game.currentPlace()==id);
        REQUIRE_GAME(game.profile.visited(id)&&distance(game.center(),w.point(id))<5);
        REQUIRE_GAME(game.showNora()&&distance(game.center(),game.nora.actor.p)<2.f);
        REQUIRE_GAME(!w.obstacle(game.hero.p,.32f,1.9f,.34f));
        REQUIRE_GAME(!w.obstacle(game.nora.actor.p,.2f,.92f,.34f));
        Profile copy;
        REQUIRE_GAME(copy.decode(game.profile.encode())&&copy.lastPlace==id&&copy.visited(id)&&copy.cfg.showCompanion);
    }
    REQUIRE_GAME(game.profile.discovered()>=districtCount);
    for(int id:{63,66,76,77}){
        game.menu(Page::PinPoint,id);
        button(game,A::Use);
        REQUIRE_GAME(game.pinpoint.valid);
        button(game,A::Accept);
        REQUIRE_GAME(game.live()&&game.showNora()&&distance(w.point(id),game.center())<4.f);
    }
    crossBridge(game,stand,68);crossBridge(game,marina,69);
    for(int id:{65,76,77}){
        game.startRoam(id);ticks(game,4);
        REQUIRE_GAME(game.available>=0);
        button(game,A::Use);ticks(game,215);
        REQUIRE_GAME(game.drivingNow()&&game.showNora()&&game.nora.seated);
        game.menu(Page::Map,5);
        REQUIRE_GAME(game.mapPreview.active()&&game.mapPreview.error<35.f);
        button(game,A::Use);
        REQUIRE_GAME(game.guided()&&game.mapPin==5&&game.nora.seated);
        game.menu(Page::PinPoint,id);
        button(game,A::Accept);ticks(game,15);
        REQUIRE_GAME(game.live()&&!game.drivingNow()&&!game.nora.seated&&game.showNora());
        REQUIRE_GAME(game.mapPin<0&&distance(game.nora.actor.p,game.hero.p)<2.f);
    }
    REQUIRE_GAME(missing==0&&walls==0);
    std::puts("Expanded district route and Pin Point checks passed.");
}
