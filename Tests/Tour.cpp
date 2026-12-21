#include "Checks.h"
#include "Tour.h"
#include "Presentation.h"
#include "DriveHUD.h"
#include "StreetContact.h"
using namespace td;
int main(){
    DriveGame sim;Hud hud;Tour tour;
    REQUIRE_GAME(sim.load(test::file("Islands")));
    REQUIRE_GAME(sim.loadWalks(Reader(test::file("Walks"))));
    REQUIRE_GAME(hud.load(Reader(test::file("Type"))));
    RoadFX contact;
    while(tour.advance(sim)){
        const auto hero=HeroDraw(sim);
        REQUIRE_GAME(hero.base.origin.finite());
        contact.triangles.clear();
        StreetContact(sim,contact).gather(hero);
        REQUIRE_GAME(contact.triangles.size()%3==0);
        for(const auto& p:contact.triangles){
            REQUIRE_GAME(p.p.finite()&&p.color.finite()&&p.alpha>=0&&p.alpha<=1);
        }
        if(tour.index==0||tour.index==1||tour.index==3||tour.index==10){
            // The featured car has a chassis patch and four wheel contacts.
            REQUIRE_GAME(contact.triangles.size()>=5*16*9);
        }
        const auto& ui=hud.draw(sim,1280,720);
        REQUIRE_GAME(!ui.vertices.empty()||sim.page==Page::Photo);
    }
    if(tour.error)std::fprintf(stderr,"Failed on %s (%s)\n",tour.name(),tour.error);
    REQUIRE_GAME(tour.finished()&&!tour.error);
    std::printf("All %d Unreal capture scenes reached.\n",tour.index);
}
