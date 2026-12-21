#include "Checks.h"
#include "DriveHUD.h"
#include "Presentation.h"
#include "RoadFX.h"
#include "StreetLife.h"
#include "Mixer.h"
#include <random>

using namespace td;
using namespace test;
using A=Action;

void traffic(const Bytes& data) {
    DriveGame g;REQUIRE_GAME(g.load(data));
    int tested=0;
    for(int n=g.fleetStart();n<int(g.cars.size());++n) {
        g.startRoam();
        const auto& c=g.cars[n];
        if(c.path<0)continue;
        const auto& lane=g.world.tracks[c.path];
        const auto pose=lane.along(c.travel+18);
        if(std::abs(wrap(c.yaw-pose.yaw))>.055f||std::abs(c.p.z-pose.p.z)>.30f)continue;
        if(g.world.obstacle(pose.p,.36f,1.93f,.33f))continue;
        g.hero.p=pose.p;g.hero.yaw=wrap(c.yaw+pi);
        float before=c.travel;
        for(int k=0;k<78;++k){
            g.tick(1/12.f,{});
            REQUIRE_GAME(distance(g.hero.p,c.p)>2.45f);
        }
        REQUIRE_GAME(c.travel!=before);
        REQUIRE_GAME(c.stopping&&c.speed<.27f);
        REQUIRE_GAME(distance(g.hero.p,c.p)<5.1f);
        // Close the last metre to a door, just as an approaching pedestrian would.
        g.hero.yaw=(c.local(.1f,-1.32f)-g.hero.p).angle();
        button(g,A::Recenter);
        Input approach;approach.forward=1;
        for(int k=0;k<84&&g.available!=n;++k) {
            g.tick(1/60.f,approach);
        }
        if(g.nearby(g.hero.p)!=n)
            std::fprintf(stderr,"Traffic car %d speed %.2f gap %.2f at %.1f,%.1f nearest %d\n",n,c.speed,distance(g.hero.p,c.p),c.p.x,c.p.y,g.nearby(g.hero.p));
        REQUIRE_GAME(g.nearby(g.hero.p)==n);
        button(g,A::Use);
        ticks(g,68);
        REQUIRE_GAME(g.driving==n&&g.car().path==-1);
        ticks(g,55,approach);REQUIRE_GAME(g.car().speed>1.5f);
        ++tested;
        if(tested>=12)break;
    }
    REQUIRE_GAME(tested>=6);
    std::printf("Approached and drove %d cars after traffic stopped for a pedestrian.\n",tested);
}

void stress(const Bytes& data,int cycles) {
    DriveGame g;REQUIRE_GAME(g.load(data));
    Hud hud;REQUIRE_GAME(hud.load(Reader(file("Type"))));
    Mixer mixer;REQUIRE_GAME(mixer.load(Reader(file("Sound"))));
    RoadFX fx;
    StreetLife street;
    REQUIRE_GAME(street.loadFaces(Reader(file("Faces")))&&g.loadWalks(Reader(file("Walks"))));
    std::mt19937 rng(147712);
    std::uniform_real_distribution<float> unit(-1,1);
    std::array<int16_t,1024> pcm{};
    std::array<int,int(Page::Standings)+1> visits{};
    size_t peak=0;double total=0;
    for(int i=0;i<cycles;++i){
        if(i%1319==0){
            const int round=i/1319;
            g.startRoam(round%2?districtStart+(round*7)%districtCount:(round/2)%travelCount);
        }
        if(i%1337==144)g.startRace((i/1337)%int(events.size()));
        if(i%2674==910)g.startGrandPrix((i/2674)%int(formulas.size()));
        if(g.quit){g.quit=false;g.startRoam();}
        Input in;
        in.forward=unit(rng);in.steer=unit(rng);
        in.dx=unit(rng)*255;in.dy=unit(rng)*77;
        in.pad=rng()%2!=0;in.sprint=rng()%5!=0;
        in.focus=rng()%7==0;in.holdJump=rng()%2==0;in.brake=rng()%20==0;
        in.lookBack=rng()%31==0;in.zoom=unit(rng)*3;
        in.mouseMoved=rng()%4==0;in.cursorX=.5f+.5f*unit(rng);in.cursorY=.5f+.5f*unit(rng);
        auto key=[&](){return static_cast<A>(rng()%static_cast<unsigned>(A::Count));};
        if(rng()%5==0)in.press(key());
        if(rng()%29==0)in.press(key());
        if(g.paused()&&rng()%7==0)in.press(rng()%2?A::Accept:A::Back);
        if(g.paused()&&rng()%3==0)in.press(rng()%2?A::Up:A::Down);
        const float dtValues[]={.01666667f,.0083333f,.001f,.2f,.045f,.032f,.0f,.30f};
        const float dt=dtValues[rng()%8];total+=dt;
        g.tick(dt,in);
        REQUIRE_GAME(g.center().finite()&&g.camera.eye.finite()&&std::isfinite(g.camera.yaw)&&std::isfinite(g.camera.pitch));
        REQUIRE_GAME(g.camera.fov>0&&g.camera.fov<150);
        REQUIRE_GAME(!g.rows()||(g.selected>=0&&g.selected<g.rows()));
        REQUIRE_GAME(g.driving<int(g.cars.size())&&g.available<int(g.cars.size()));
        if(g.drivingNow()){
            REQUIRE_GAME(std::isfinite(g.car().speed)&&std::abs(g.car().speed)<(g.gp.active()?103:100));
            REQUIRE_GAME(std::isfinite(g.car().wheel)&&std::isfinite(g.car().pitch));
        }
        if(g.race.active()){
            REQUIRE_GAME(!g.race.gates.empty());
            REQUIRE_GAME(g.race.next>=0&&g.race.next<=int(g.race.gates.size()));
        }
        ++visits.at(size_t(g.page));
        REQUIRE_GAME(HeroDraw(g).base.origin.finite());
        if(g.showNora())REQUIRE_GAME(NoraDraw(g).base.origin.finite()&&g.nora.actor.velocity.finite());
        if(i%2==0){
            const auto& frame=hud.draw(g,int(640+rng()%3200),int(360+rng()%1800));
            size_t count=0;
            for(const auto& layer:frame.layers) {
                REQUIRE_GAME(layer.texture>=0&&layer.texture<3&&layer.count%3==0&&layer.first==int(count));
                count+=layer.count;
            }
            REQUIRE_GAME(frame.vertices.size()==count);
            peak=std::max(peak,count);
            for(const auto& v:frame.vertices)
                REQUIRE_GAME(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.u)&&std::isfinite(v.v));
        }
        if(i%4==0){
            fx.gather(g);
            for(const auto& v:fx.triangles)REQUIRE_GAME(v.p.finite());
        }
        if(i%19==0){
            street.gather(g);
            REQUIRE_GAME(street.triangles.size()%3==0);
            if(!g.profile.cfg.traffic) REQUIRE_GAME(street.walkers.empty());
            for(const auto& v:street.triangles)
                REQUIRE_GAME(v.position.finite()&&v.normal.finite()&&v.color.finite());
        }
        mixer.update(g);
        mixer.render(pcm.data(),int(pcm.size()/2));
        if(i%37==0){Profile decoded;REQUIRE_GAME(decoded.decode(g.profile.encode()));}
    }
    std::printf("Stress run passed for %d frames and %.0f s of inputs. Peak HUD vertices %zu. Page visits",cycles,total,peak);
    for(auto count:visits)std::printf(" %d",count);
    std::puts("");
}
int main(int argc,char** argv){
    const auto data=file("Islands");
    traffic(data);stress(data,argc>1?std::atoi(argv[1]):16000);
    return 0;
}
