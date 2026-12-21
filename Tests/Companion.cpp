#include "Checks.h"
#include "DriveHUD.h"
#include "Presentation.h"

using namespace test;
using A=Action;
namespace {
void checkFoot(const DriveGame& g){
    const auto& n=g.nora;
    const float gap=distance(n.actor.p,g.hero.p);
    if(!g.showNora()||n.seated||gap<.48f||gap>1.95f)
        std::fprintf(stderr,"Companion at %s: visible %d, seated %d, gap %.2f\n",g.mapName(g.currentPlace()).c_str(),g.showNora(),n.seated,gap);
    REQUIRE_GAME(g.showNora()&&!n.seated&&gap>=.48f&&gap<=1.95f);
    REQUIRE_GAME(n.actor.p.z>.1f&&std::abs(g.world.floor(n.actor.p+up(.18f))-n.actor.p.z)<.03f);
    REQUIRE_GAME(!g.world.obstacle(n.actor.p,.2f,.91f,.34f));
}
void checkSeat(const DriveGame& g){
    const auto n=NoraDraw(g);
    const auto h=HeroDraw(g);
    REQUIRE_GAME(g.showNora()&&n.seated&&n.pose.motion==Motion::Drive&&h.seated);
    REQUIRE_GAME(distance(n.base.origin,NoraDraw::seat(g.car()))<.001f);
    REQUIRE_GAME((n.base.origin-h.base.origin).dot(n.base.right)>.55f);
    REQUIRE_GAME(n.base.front.dot(h.base.front)>.999f&&n.base.top.dot(h.base.top)>.999f);
    const CarDraw pair(g.car(),true,true),solo(g.car(),true);
    REQUIRE_GAME(pair.count==solo.count+1&&pair.count<=int(pair.parts.size()));
    int seats=0;
    for(int i=0;i<pair.count;++i)if(pair.parts[i].mesh==seatMesh){
        ++seats;REQUIRE_GAME(distance(pair.parts[i].frame.origin,n.base.origin)<.001f);
    }
    REQUIRE_GAME(seats==1);
    for(int i=0;i<solo.count;++i)REQUIRE_GAME(solo.parts[i].mesh!=seatMesh);
}
void menus(DriveGame& g){
    Hud hud;REQUIRE_GAME(hud.load(Reader(file("Type"))));
    auto hit=[&](int row,float x=.5f,float y=.5f){
        hud.draw(g,1920,1080);
        Input in;
        bool found=false;
        for(const auto& area:g.targets)if(area.row==row){
            in.cursorX=mix(area.left,area.right,x);in.cursorY=mix(area.top,area.bottom,y);
            found=true;break;
        }
        REQUIRE_GAME(found);
        in.press(A::Click);in.mouseMoved=true;
        g.tick(1/60.f,in);
    };
    REQUIRE_GAME(g.page==Page::Title&&!g.showNora());
    hit(7);REQUIRE_GAME(g.showNora()&&g.dirty);
    Profile back;REQUIRE_GAME(back.decode(g.profile.encode())&&back.cfg.showCompanion);
    for(int version:{4,5}){
        auto old=g.profile.encode();
        const size_t size=version==4?124:128;
        old[3]='0'+version;old.resize(size);
        unsigned digest=2166136261u;
        for(auto b:old)digest=(digest^b)*16777619u;
        old.resize(size+4);std::memcpy(old.data()+size,&digest,4);
        REQUIRE_GAME(back.decode(old)&&back.cfg.showCompanion==(version==5)&&back.islands==0);
    }
    hit(6);REQUIRE_GAME(g.page==Page::PinPoint&&g.rows()==placeCount);
    // Scroll over a named marker. The map should zoom around the pointer.
    hud.draw(g,1920,1080);
    Input wheel;
    for(const auto& area:g.targets)if(area.row==g.selected){
        wheel.cursorX=(area.left+area.right)/2;wheel.cursorY=(area.top+area.bottom)/2;
    }
    wheel.mouseMoved=true;wheel.press(A::Prev);g.tick(1/60.f,wheel);
    REQUIRE_GAME(g.pinpoint.custom&&g.pinpoint.span==chartSpan/2);
    REQUIRE_GAME(distance(g.pinpoint.cursor,g.world.point(g.selected).xy())<.01f);
    button(g,A::Use);
    hit(-13);hit(14);REQUIRE_GAME(g.live()&&g.currentPlace()==14);
    checkFoot(g);
    button(g,A::Pause);hit(7);REQUIRE_GAME(!g.showNora()&&!g.profile.cfg.showCompanion);
    button(g,A::Right);REQUIRE_GAME(g.showNora());hit(6);
    button(g,A::Back);REQUIRE_GAME(g.page==Page::Pause&&g.selected==6);
    hit(6);
    const V before=g.center();
    const auto chartClick=[&](V p){
        auto& pin=g.pinpoint;
        hit(PinPoint::chart,.5f+(p.x-pin.center.x)/pin.span,.5f+(p.y-pin.center.y)/pin.span);
    };
    chartClick({-650,2440});REQUIRE_GAME(g.page==Page::PinPoint&&!g.pinpoint.valid&&distance(g.center(),before)==0);
    button(g,A::Accept);REQUIRE_GAME(g.page==Page::PinPoint);
    hit(PinPoint::aim);REQUIRE_GAME(!g.pinpoint.custom);
    hit(PinPoint::closer);REQUIRE_GAME(g.pinpoint.custom&&g.pinpoint.span==chartSpan/2);
    hit(PinPoint::closer);hit(PinPoint::closer);hit(PinPoint::closer);
    const V cursor=g.pinpoint.cursor;
    button(g,A::Right);REQUIRE_GAME(g.pinpoint.cursor.x>cursor.x);
    const auto target=g.world.entrances[7].position(3.f,.35f);
    chartClick(target);
    REQUIRE_GAME(g.live()&&!g.drivingNow()&&distance(g.center(),target)<.5f);
    checkFoot(g);
    for(int i=0;i<travelCount+gpsCount;++i){
        g.menu(Page::PinPoint,i);
        button(g,A::Use);
        REQUIRE_GAME(g.pinpoint.valid&&std::abs(g.pinpoint.landing.z-g.world.point(i).z)<.5f);
        button(g,A::Use);
        button(g,A::Accept);
        REQUIRE_GAME(g.live()&&g.mapPin==-1&&!g.assignment()&&!g.interaction());
        REQUIRE_GAME(distance(g.hero.p,g.world.point(i))<5.f);
        checkFoot(g);
    }
    button(g,A::Map);button(g,A::Use);
    REQUIRE_GAME(g.mapPin>=0);
    button(g,A::Pause);hit(6);button(g,A::Accept);
    REQUIRE_GAME(g.live()&&g.mapPin<0&&!g.gps.active());
    g.startRace(0);checkSeat(g);button(g,A::Pause);hit(6);
    chartClick({-650,2440});REQUIRE_GAME(g.race.active()&&g.page==Page::PinPoint);
    hit(-14);hit(travelCount+2);REQUIRE_GAME(g.live()&&!g.assignment());checkFoot(g);
    g.startJob(0);checkFoot(g);button(g,A::Pause);hit(6);hit(-12);hit(5);checkFoot(g);
    REQUIRE_GAME(g.live()&&!g.assignment()&&g.currentPlace()==5);
    std::puts("Title, pause, migration, 54 locations, zoom, free pin, water rejection and activity exits passed.");
}
void walk(DriveGame& g){
    g.profile.cfg.traffic=0;g.startRoam();
    checkFoot(g);const V origin=g.nora.actor.p;
    Input move;move.forward=1;
    ticks(g,85,move);
    REQUIRE_GAME(distance(g.nora.actor.p,origin)>1&&g.nora.actor.velocity.length()>.7f);
    checkFoot(g);
    move.sprint=true;ticks(g,85,move);
    REQUIRE_GAME(g.nora.actor.motion==Motion::Run);checkFoot(g);
    move.holdJump=true;button(g,A::Jump);ticks(g,64,move);ticks(g,85);
    checkFoot(g);REQUIRE_GAME(g.nora.actor.motion==Motion::Idle);
    button(g,A::Wave);ticks(g,8);REQUIRE_GAME(g.nora.actor.motion==Motion::Wave);
    button(g,A::Pause);const V paused=g.nora.actor.p;
    ticks(g,100,move);REQUIRE_GAME(!distance(g.nora.actor.p,paused));
    button(g,A::Back);button(g,A::Recover);checkFoot(g);
    const Pose original=g.world.starts[0];
    for(const auto& e:g.world.entrances){
        g.world.starts[0]={e.position(4),wrap(e.yaw+pi)};
        g.warp(0);checkFoot(g);
        for(int i=0;i<180&&e.local(g.hero.p).x>-1.45f;++i)ticks(g,1,move);
        ticks(g,92);checkFoot(g);
        REQUIRE_GAME(e.local(g.nora.actor.p).x<-.14f);
    }
    g.world.starts[0]=original;
    std::puts("Traffic off, walking, running, jumping, waving, pause, recovery and 13 automatic entrances passed.");
}
void detours(DriveGame& g){
    g.profile.cfg.traffic=1;
    for(int id:{0,8,13,14,18}){
        g.startRoam(id);
        // Turn back on the waterfront and weave through the desks at 42.
        // Nora must walk the path continuously, even around a tight corner.
        for(int i=0;i<60*22;++i){
            Input in;in.forward=1;in.sprint=(i/232)%2;
            if(i>196)in.dx=std::sin(i*.012f)*6.4f;
            const V prior=g.nora.actor.p;
            ticks(g,1,in);
            REQUIRE_GAME(g.showNora()&&(g.nora.actor.p-prior).xy().length()<.10f);
            REQUIRE_GAME(!g.world.obstacle(g.nora.actor.p,.2f,.92f,.34f));
        }
        ticks(g,240);checkFoot(g);
    }
    // Fall from the quay. She waits on the dry side for player recovery.
    g.startRoam();
    const V shore=g.nora.actor.p;
    g.hero.p={-650,2440,-2};g.hero.grounded=false;
    ticks(g,12);
    REQUIRE_GAME(g.showNora()&&distance(g.nora.actor.p,shore)<2.f);
    ticks(g,26);checkFoot(g);
    g.profile.cfg.traffic=0;
    std::puts("Waterfront railings, desk detours, speed on sharp turns and water recovery passed.");
}
void parking(DriveGame& g){
    const Pose original=g.world.starts[0];
    int tested=0;
    for(int id=0;id<int(g.world.lots.size());id+=97)for(float side:{-1.f,1.f}){
        const Car c=g.cars[id];
        g.world.starts[0]={c.local(-.79f,1.52f*side),wrap(c.yaw+side*pi*.42f)};
        g.startRoam(0);
        if(g.available!=id)continue;
        V last=g.nora.actor.p;
        button(g,A::Use);
        if(!g.interaction())continue;
        auto step=[&](){
            ticks(g,1);
            REQUIRE_GAME(g.showNora()&&distance(last,g.nora.actor.p)<.28f);
            last=g.nora.actor.p;
        };
        for(int i=0;i<260&&g.interaction();++i)step();
        checkSeat(g);
        button(g,A::Use);
        for(int i=0;i<245;++i)step();
        checkFoot(g);
        ++tested;
    }
    REQUIRE_GAME(tested>35);
    g.world.starts[0]=original;
    std::printf("Smooth boarding and returning on foot in %d parking positions.\n",tested);
}
void toggleDuringRide(DriveGame& g){
    auto toggle=[&](){
        REQUIRE_GAME(g.interaction()&&g.showNora());
        button(g,A::Pause);g.selected=7;
        button(g,A::Accept);REQUIRE_GAME(!g.showNora()&&!g.cars[g.ride()].passengerDoor);
        button(g,A::Accept);REQUIRE_GAME(g.showNora());
        REQUIRE_GAME(distance(g.nora.actor.p,g.cars[g.ride()].p)<4.f);
        button(g,A::Back);REQUIRE_GAME(g.live()&&g.interaction());
    };
    for(float phase:{.1f,.53f,.84f}){
        g.startRoam();button(g,A::Use);
        for(int i=0;i<240&&g.interaction()&&g.entryPhase<phase;++i)ticks(g,1);
        toggle();ticks(g,85);checkSeat(g);
        button(g,A::Use);
        for(int i=0;i<53&&g.interaction()&&g.entryPhase<phase;++i)ticks(g,1);
        toggle();ticks(g,210);checkFoot(g);
    }
    std::puts("Companion switched off and on during six stages of entry and exit.");
}
void cars(DriveGame& g){
    for(int i=0;i<int(models.size());++i){
        g.startRoam();
        const int id=g.available;
        g.cars[id].kind=i;
        button(g,A::Use);
        REQUIRE_GAME(g.interaction());
        bool opened=false;
        for(int n=0;n<210&&g.interaction();++n){
            ticks(g,1);
            opened|=g.cars[id].passengerDoor&&g.cars[id].door>.88f;
        }
        REQUIRE_GAME(g.drivingNow()&&opened);checkSeat(g);
        Input gas;gas.forward=1;ticks(g,55,gas);checkSeat(g);
        button(g,A::Recover);checkSeat(g);
        g.setCompanion(false);REQUIRE_GAME(!g.showNora()&&g.drivingNow());
        g.setCompanion(true);checkSeat(g);
        button(g,A::Garage);REQUIRE_GAME(!g.showNora());button(g,A::Back);checkSeat(g);
        button(g,A::Use);ticks(g,56);
        REQUIRE_GAME(!g.drivingNow()&&!g.interaction()&&!g.nora.seated);
        ticks(g,180);checkFoot(g);
    }
    g.startRoam();button(g,A::Garage);g.selected=12;button(g,A::Accept);checkSeat(g);
    button(g,A::Flight);ticks(g,145);
    REQUIRE_GAME(g.flying());checkSeat(g);
    g.menu(Page::PinPoint,14);button(g,A::Accept);
    REQUIRE_GAME(!g.drivingNow()&&!g.flying()&&g.currentPlace()==14);checkFoot(g);
    g.setCompanion(false);g.warp(5);button(g,A::Use);ticks(g,62);
    REQUIRE_GAME(g.drivingNow()&&!g.showNora()&&!g.car().passengerDoor);
    std::puts("Both doors, passenger transforms, toggle on the move, exit, garage, flight and teleport passed.");
}
}
int main(){
    DriveGame g;REQUIRE_GAME(g.load(file("Islands"))&&g.loadWalks(Reader(file("Walks"))));
    menus(g);walk(g);detours(g);parking(g);toggleDuringRide(g);cars(g);
}
