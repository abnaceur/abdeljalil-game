#include "Checks.h"
#include <random>

using namespace test;

// Exercise the click handler over ground, sea, buildings, stairs and decks.
// Use the actual cursor transform with no named markers intercepting clicks.
int main(){
    DriveGame game;
    REQUIRE_GAME(game.load(file("Islands")));
    game.startRoam();
    game.setCompanion(true);
    game.profile.cfg.traffic=0;
    std::mt19937 random(28488);
    std::uniform_real_distribution<float> sample(0,1);
    struct Region {const char* name; float x,y,width,height;};
    const Region regions[]{
        {"Waterfront",-3450,-4300,7800,7800},{"Saadiyat",0,-9750,7800,7800},
        {"Channels",7300,-8800,13400,13300},{"Yas and airport",19400,-5600,12000,11000},
        {"Parks and circuit",21000,-1800,3000,3500}};
    int total=0;
    for(const auto& r:regions){
        int passed=0;
        for(int i=0;i<10000;++i){
            const V before=game.hero.p;
            game.hero.yaw=tau*sample(random);
            game.menu(Page::PinPoint);
            auto& pin=game.pinpoint;
            pin.center={r.x+r.width*.5f,r.y+r.height*.5f};
            pin.span=std::max(r.width,r.height);
            game.targets={{0,0,1,1,PinPoint::chart}};
            Input click;
            click.cursorX=.5f+(sample(random)-.5f)*r.width/pin.span;
            click.cursorY=.5f+(sample(random)-.5f)*r.height/pin.span;
            click.mouseMoved=true;
            click.press(Action::Click);
            ticks(game,1,click);
            if(!pin.valid){
                REQUIRE_GAME(game.page==Page::PinPoint&&distance(game.hero.p,before)==0);
                game.resume();
                continue;
            }
            if(!game.showNora()||!game.live())
                std::fprintf(stderr,"Arrival %.3f %.3f %.3f, yaw %.3f\n",pin.landing.x,pin.landing.y,pin.landing.z,game.hero.yaw);
            REQUIRE_GAME(game.live()&&distance(game.hero.p,pin.landing)<.05f);
            REQUIRE_GAME(game.showNora()&&!game.nora.seated);
            REQUIRE_GAME(!game.world.walkingObstacle(game.hero.p,.34f,1.94f));
            REQUIRE_GAME(!game.world.walkingObstacle(game.nora.actor.p,.20f,.92f));
            REQUIRE_GAME(distance(game.hero.p,game.nora.actor.p)<1.5f);
            ticks(game,2);
            REQUIRE_GAME(game.hero.grounded&&std::abs(game.hero.p.z-pin.landing.z)<.4f);
            REQUIRE_GAME(game.showNora()&&std::abs(game.world.walkingFloor(game.nora.actor.p)-game.nora.actor.p.z)<.4f);
            ++passed;
        }
        REQUIRE_GAME(passed>100&&passed<10000);
        std::printf("%s, %d safe landings, %d rejected\n",r.name,passed,10000-passed);
        total+=passed;
    }
    std::printf("50,000 clicks tested. Landed with Nora at all %d accepted points.\n",total);
}
