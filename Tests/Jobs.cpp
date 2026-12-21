#include "Checks.h"
#include "Pilot.h"
#include "DriveHUD.h"
#include "RoadFX.h"

using namespace test;
using A=td::Action;

static void walkTo(DriveGame& game,V goal,float radius,float limit){
    for(int n=0;n<int(limit*60)&&game.live()&&distance2(goal,game.center())>sq(radius);++n){
        Input in;
        float relative=wrap((goal-game.center()).angle()-game.camera.yaw);
        in.forward=std::cos(relative);in.steer=std::sin(relative);
        in.sprint=distance2(goal,game.center())>sq(1.25f);
        game.tick(1/60.f,in);
    }
}
static void migrate(){
    Profile source;
    source.garage=231;source.cfg.units=1;source.records[4]=63.f;source.metres=14293.75f;
    source.deliveries[1]=54.2f;source.clean=2;source.places=275;source.lastPlace=8;
    for(bool courier:{false,true}){
        auto old=source.encode();
        const size_t payload=courier?104:80;
        old.resize(payload);
        old[3]=courier?'3':'2';
        std::uint32_t digest=2166136261u;
        for(auto b:old)digest=(digest^b)*16777619u;
        old.resize(payload+4);std::memcpy(old.data()+payload,&digest,4);
        Profile profile;
        REQUIRE_GAME(profile.decode(old));
        REQUIRE_GAME(profile.garage==231&&profile.cfg.units==1&&profile.metres==14293.75f);
        REQUIRE_GAME(profile.records==source.records&&profile.completedJobs()==int(courier));
        REQUIRE_GAME(profile.places==275&&profile.lastPlace==8);
        if(courier)REQUIRE_GAME(profile.deliveries==source.deliveries&&profile.clean==2);
        profile.records.back()=19.25f;
        profile.places|=1u<<(travelCount-1);profile.lastPlace=travelCount-1;
        auto renewed=profile.encode();
        REQUIRE_GAME(renewed.size()==140&&renewed[3]=='6');
        Profile copy;
        REQUIRE_GAME(copy.decode(renewed)&&copy.encode()==renewed);
        renewed.back()^=1;
        REQUIRE_GAME(!copy.decode(renewed)&&copy.encode()==profile.encode());
    }
}
int main(int argc,char**){
    migrate();
    DriveGame g;REQUIRE_GAME(g.load(file("Islands")));
    Hud hud;REQUIRE_GAME(hud.load(Reader(file("Type"))));
    RoadFX fx;
    const bool busy=argc>1;
    if(busy)REQUIRE_GAME(g.loadWalks(Reader(file("Walks"))));
    g.profile.cfg.traffic=busy;
    for(int j=0;j<3;++j)button(g,A::Down);
    button(g,A::Accept);
    REQUIRE_GAME(g.page==Page::Jobs&&g.selected==0);
    for(int i=0;i<int(jobs.size());++i){
        REQUIRE_GAME(g.page==Page::Jobs&&g.selected==i);
        REQUIRE_GAME(!hud.draw(g,1280,720).vertices.empty());
        button(g,A::Accept);
        REQUIRE_GAME(g.job.active()&&g.job.id==i&&g.live()&&!g.drivingNow());
        const auto task=g.job.info();
        std::printf("Job %d %s, spawn %.1f %.1f %.1f, pickup %.1f %.1f %.1f, delivery %.1f %.1f %.1f\n",i,
            task.title,g.center().x,g.center().y,g.center().z,g.job.pickup.x,g.job.pickup.y,g.job.pickup.z,
            g.job.drop.x,g.job.drop.y,g.job.drop.z);
        std::fflush(stdout);
        auto frame=[&](){
            REQUIRE_GAME(!hud.draw(g,1280,720).vertices.empty());
            fx.gather(g);for(const auto& v:fx.triangles)REQUIRE_GAME(v.p.finite());
        };
        frame();REQUIRE_GAME(!fx.triangles.empty());
        float seconds=g.job.seconds;
        button(g,A::Map);ticks(g,4);frame();button(g,A::Map);
        REQUIRE_GAME(g.live()&&g.job.seconds==seconds);
        const auto& vehicle=g.cars[g.dispatchCar()];
        walkTo(g,g.job.pickup,.35f,4);
        REQUIRE_GAME(g.job.stage==ParcelStage::Transit);
        walkTo(g,vehicle.local(0,1.75f),.9f,6);ticks(g,12);
        REQUIRE_GAME(g.available==g.dispatchCar());
        button(g,A::Use);ticks(g,60);
        REQUIRE_GAME(g.driving==g.dispatchCar()&&g.car().kind==task.vehicle);
        frame();
        for(int f=0;f<60*int(task.express*1.6f)&&!g.job.parked;++f){
            auto input=pilot::followRoad(g);
            g.tick(1/60.f,input);
            if(f%60==0)frame();
            g.sounds.clear();
        }
        std::printf("   parking gap %.1f m, remaining %.1f m, elapsed %.2f s, speed %.1f, clean %d\n",
            distance(g.center(),g.job.park),g.remainingRoute(),g.job.seconds,g.car().speed,int(g.job.clean));
        REQUIRE_GAME(g.job.parked);
        if(!busy)REQUIRE_GAME(g.job.clean);
        button(g,A::Use);ticks(g,54);
        REQUIRE_GAME(g.job.stage==ParcelStage::OnFoot&&!g.drivingNow());
        frame();
        const auto p=g.job.drop;
        walkTo(g,p,.5f,16);
        std::printf("   delivery gap %.2f m, total time %.2f s, express %.2f s\n",distance(g.center(),p),g.job.seconds,task.express);
        REQUIRE_GAME(g.page==Page::Delivered);
        if(!busy)REQUIRE_GAME(g.job.seconds<task.express);
        frame();
        REQUIRE_GAME(g.profile.deliveries[i]>1&&g.profile.completedJobs()==i+1);
        Profile saved;
        REQUIRE_GAME(saved.decode(g.profile.encode())&&saved.deliveries==g.profile.deliveries);
        button(g,A::Accept);
    }
    if(!busy)REQUIRE_GAME(g.profile.clean==(1u<<jobs.size())-1);
    g.startRoam();button(g,A::Jobs);button(g,A::Accept);
    button(g,A::Pause);button(g,A::Down);button(g,A::Down);button(g,A::Down);button(g,A::Accept);
    REQUIRE_GAME(!g.assignment()&&g.live());
    std::puts("Collection, entry, drive, park, exit, delivery, result, save upgrade and quit jobs passed.");
}
