#include "Checks.h"
#include "Pilot.h"
#include "RoadFX.h"

using namespace test;
int main(){
    DriveGame g;REQUIRE_GAME(g.load(file("Islands"))&&g.loadWalks(Reader(file("Walks"))));
    float completed=0;
    int gates=0;
    for(int i=0;i<int(events.size());++i){
        g.startRace(i);
        REQUIRE_GAME(g.race.active()&&g.race.seconds==0&&g.race.next==0);
        auto start=g.center();
        int crashes=0,offRoad=0,turns=0;float maxError=0;
        for(int n=0;n<60*600&&g.live();++n){
            const auto in=pilot::followRoad(g);
            g.tick(1.f/60.f,in);
            if(n<180)REQUIRE_GAME(distance2(g.center(),start)<.01f);
            REQUIRE_GAME(g.center().finite()&&g.camera.eye.finite());
            for(auto& s:g.sounds){
                if(s.which==Sfx::Crash)++crashes;
                if(s.which==Sfx::Splash)++offRoad;
            }
            g.sounds.clear();
            maxError=std::max(maxError,g.race.error);
            if(n%25==0&&nextCorner(g).radians!=0)++turns;
        }
        const auto& run=g.race;
        std::printf("%-17s %7.1f m, %2d gates, time %6.2f s, gold %5.1f s, max error %.2f m, contacts %d\n",
            run.info().title,g.eventLength(i),run.next,run.seconds,run.info().gold,maxError,crashes);
        REQUIRE_GAME(g.page==Page::Finish&&run.next==int(run.gates.size()));
        REQUIRE_GAME(crashes==0&&offRoad==0&&run.seconds>1&&run.medal==3);
        if(g.drivingNow())REQUIRE_GAME(turns>0);
        REQUIRE_GAME(run.record&&g.profile.records[i]==run.seconds);
        completed+=g.eventLength(i);gates+=run.next;
        const float best=g.profile.records[i];
        button(g,Action::Accept);
        REQUIRE_GAME(g.live()&&g.race.countdown>2.9f&&g.race.id==i&&g.profile.records[i]==best);
        ticks(g,195);
        float time=g.race.seconds;
        button(g,Action::Recover);REQUIRE_GAME(g.race.seconds-time>=2);
        button(g,Action::Map);button(g,Action::Accept);
        REQUIRE_GAME(g.live()&&!g.race.active()&&!g.drivingNow());
        for(int k=0;k<g.fleetStart()-1;++k)REQUIRE_GAME(g.cars[k].p.z>0);
    }
    REQUIRE_GAME(g.profile.medals()==int(events.size()));
    Profile back;REQUIRE_GAME(back.decode(g.profile.encode())&&back.records==g.profile.records);
    std::printf("All %d checkpoints cleared on %.2f km of events. Records restored.\n",gates,completed/1000);
}
