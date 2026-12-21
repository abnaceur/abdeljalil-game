#include "Checks.h"
#include "StreetLife.h"
using namespace std;
using namespace test;
int main(){
    DriveGame game;
    REQUIRE_GAME(game.load(file("Islands")));
    StreetLife crowd;
    auto faces=file("Faces");
    REQUIRE_GAME(crowd.loadFaces(Reader(faces)));
    faces.pop_back();REQUIRE_GAME(!crowd.loadFaces(Reader(faces)));
    auto data=file("Walks");
    REQUIRE_GAME(game.loadWalks(Reader(data)));
    int hits=0,drops=0,active=0;
    float total=0;
    for(int i=0;i<int(game.walkways.size());++i){
        const auto& strip=game.walkways[i].path;
        total+=strip.length();
        for(float k=0;k<strip.length();k+=.23f){
            const auto p=strip.at(k);
            auto contact=game.world.obstacle(p,.34f,1.89f,.32f);
            float z=game.world.floor(p+up(.32f));
            if(contact&&hits++<4)std::printf("Hit at %.2f %.2f %.2f group %d\n",p.x,p.y,p.z,contact.group);
            if(std::abs(z-p.z)>.1f&&drops++<4)std::printf("Step at %.2f %.2f %.2f returned %.2f\n",p.x,p.y,p.z,z);
        }
    }
    std::printf("Surveyed %.2f km of paths with %d hits, %d height issues.\n",total/1000.f,hits,drops);
    REQUIRE_GAME(hits==0&&drops==0);
    for(int i=0;i<travelCount;++i){
        game.startRoam(i);
        for(int n=0;n<4;++n){
            ticks(game,31);
            crowd.gather(game);
            REQUIRE_GAME(crowd.triangles.size()%3==0);
            for(const auto& v:crowd.triangles){
                REQUIRE_GAME(v.position.finite()&&v.normal.finite()&&v.color.finite());
                REQUIRE_GAME(v.normal.len2()>.98f);
            }
            active+=int(crowd.walkers.size());
        }
    }
    REQUIRE_GAME(active>50);
    game.profile.cfg.traffic=0;
    crowd.gather(game);REQUIRE_GAME(crowd.triangles.empty()&&crowd.walkers.empty());
    for(int i=0;i<80;++i){
        crowd.triangles.clear();
        crowd.drawPerson({{},.35f,1.f,i/80.f,1,unsigned(i)},6);
        float minZ=100,maxZ=-100;
        for(const auto& v:crowd.triangles){
            minZ=std::min(minZ,v.position.z);maxZ=std::max(maxZ,v.position.z);
        }
        REQUIRE_GAME(minZ>.003f&&minZ<.03f&&maxZ>1.67f&&maxZ<1.92f);
    }
    // Force all eight head variants and the different clothing styles to
    // render at close range during a wave, a blink and a fall.
    for(unsigned i=0;i<56;++i)for(float fall:{0.f,.48f,1.f}){
        Pedestrian resident;
        resident.style=i;resident.fall=fall;
        resident.time=.17f*i;resident.pace=.8f;resident.wave=.8f;
        resident.flinch=i%2;resident.look=.51f;resident.phase=.382f;
        crowd.triangles.clear();crowd.drawPerson(resident,3);
        REQUIRE_GAME(crowd.triangles.size()>12000&&crowd.triangles.size()%3==0);
        for(const auto& v:crowd.triangles)REQUIRE_GAME(v.position.z>.003f&&
            v.position.finite()&&v.normal.finite()&&v.normal.len2()>.98f&&v.color.finite());
    }
    data.pop_back();REQUIRE_GAME(!game.loadWalks(Reader(data)));
    std::printf("Passed %d visible walkers, contact positions through the gait cycle, traffic toggle and truncated data.\n",active);
}
