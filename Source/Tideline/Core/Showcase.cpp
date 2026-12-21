#include "Showcase.h"
#include "RoutePilot.h"

namespace td {
namespace {
enum class Cue {
    Rest, Walk, Run, Jump, Approach, Orbit, Drive, SelectRace, Race, Jobs,
    Pickup, ToCar, Deliver, HandOver, Night, Go
};
struct Cut {
    const char* name;
    int duration;
    Cue cue=Cue::Rest;
    Action press=Action::Count;
};
using Key=Action;
constexpr Cut reel[]={
    {"title",89},{"waterfront",46,Cue::Walk},{"waterfront",28,Cue::Run},
    {"jump",80,Cue::Jump,Key::Jump},{"boulevard",15,Cue::Approach},{"boulevard",39,Cue::Walk},
    {"boulevard",7},{"enter",35,Cue::Rest,Key::Use},{"driver",83,Cue::Orbit},
    {"driving",199,Cue::Drive},{"garage",33,Cue::Rest,Key::Garage},{"garage",34,Cue::Rest,Key::Down},
    {"garage",28,Cue::Rest,Key::Down},{"garage",1,Cue::Rest,Key::Back},
    {"map",45,Cue::Rest,Key::Map},{"map",1,Cue::Rest,Key::Map},
    {"events",43,Cue::Rest,Key::Events},{"start",1,Cue::SelectRace,Key::Accept},
    {"sprint",55*Showcase::rate,Cue::Race},{"gold",79},
    {"courier",44,Cue::Jobs,Key::Jobs},{"courier",1,Cue::Rest,Key::Accept},
    {"collect",15},{"collect",240,Cue::Pickup},{"collect",240,Cue::ToCar},
    {"collect",7},{"collect",32,Cue::Rest,Key::Use},{"parcel",650,Cue::Deliver},
    {"park",32,Cue::Rest,Key::Use},{"drop",240,Cue::HandOver},{"delivered",55},
    {"night",21,Cue::Night},{"night",37,Cue::Rest,Key::Use},{"gps",1,Cue::Rest,Key::Map},
    {"gps",1,Cue::Rest,Key::Right},{"gps",1,Cue::Rest,Key::Right},{"gps",8,Cue::Rest,Key::Down},
    {"gps",50},{"gps",1,Cue::Rest,Key::Accept},{"after-dark",141,Cue::Go}
};
}

bool Showcase::advance(DriveGame& g,Mixer& mix){
    auto fail=[this](const char* message){error=message;return false;};
    auto next=[this](){++section;tick=0;};
    if(frames==0)g.profile.cfg.music=5;
    while(section<int(std::size(reel))){
        const Cut& cut=reel[section];
        const int i=tick;
        const bool first=i==0;
        name=cut.name;
        Input in;
        if(cut.press!=Key::Count&&(first||cut.duration==8))in.press(cut.press);
        switch(cut.cue){
        case Cue::Rest:break;
        case Cue::Walk:
            if(first&&section==1)g.startRoam(0);
            in.forward=1;break;
        case Cue::Jump:in.holdJump=true;[[fallthrough]];
        case Cue::Run:in.forward=1;in.sprint=true;break;
        case Cue::Approach:
            if(first){
                if(!g.hero.grounded)return fail("landing");
                g.startRoam();
            }
            break;
        case Cue::Orbit:
            if(first){
                if(!g.drivingNow())return fail("driver seat");
                Input key;key.press(Key::Photo);g.tick(.01f,key);
                Input orbit;orbit.dx=wrap(g.heading()+1.65f-g.camera.yaw)/.0027f;
                orbit.dy=(g.camera.pitch+.106f)/.0027f;orbit.zoom=1.98f;
                g.tick(.016f,orbit);
                for(int j=0;j<241;++j)g.tick(1/60.f,{});
            }
            in.dx=5.62f;
            break;
        case Cue::Drive:
            if(first){g.resume();Input key;key.press(Key::Recenter);g.tick(.08f,key);}
            in.forward=1;
            if(i==59)in.press(Key::Horn);
            if(i==92)in.press(Key::Lights);
            if(i>91&&i<99)in.steer=-.12f;
            if(i>102&&i<110)in.steer=.13f;
            if(i>176){in.steer=.82f;in.brake=true;}
            break;
        case Cue::SelectRace:g.profile.cfg.light=1;break;
        case Cue::Race:
            if(first&&g.race.id!=0)return fail("trial selection");
            if(!g.live()){
                if(g.page!=Page::Finish||g.race.medal!=3)return fail("gold medal");
                next();continue;
            }
            name=g.race.countdown>0?"start":g.race.next<4?"sprint":"bridge";
            in=pilot::followRoad(g);break;
        case Cue::Jobs:
            if(first){
                g.profile.cfg.light=0;g.profile.cfg.traffic=0;
                g.startRoam();
            }
            break;
        case Cue::Pickup:case Cue::ToCar:case Cue::HandOver:{
            const V target=cut.cue==Cue::Pickup?g.job.pickup:cut.cue==Cue::ToCar?
                g.cars[g.dispatchCar()].local(0,1.73f):g.job.drop;
            if(!g.live()||distance2(target,g.center())<=.6f){
                if(cut.cue==Cue::HandOver&&g.page!=Page::Delivered)return fail("handoff");
                next();continue;
            }
            in.sprint=true;
            const float a=(target-g.center()).angle()-g.camera.yaw;
            in.forward=std::cos(a);in.steer=std::sin(a);break;
        }
        case Cue::Deliver:{
            if(!g.drivingNow()||g.job.stage!=ParcelStage::Transit)return fail("collection");
            if(g.job.parked){next();continue;}
            const float gap=g.remainingRoute();
            name=gap<80?"park":"parcel";
            const float speed=std::sqrt(17.f*std::max(0.f,gap-3.f));
            in.forward=clamp(.42f*(speed-g.car().speed),-1,1);break;
        }
        case Cue::Night:
            if(first){
                if(g.page!=Page::Delivered)return fail("delivery");
                g.profile.cfg.traffic=1;g.profile.cfg.light=2;g.startRoam();
            }
            break;
        case Cue::Go:if(first&&!g.guided())return fail("navigation");in.forward=1;break;
        }
        in.dx*=.5f;in.dy*=.5f;in.zoom*=.5f;
        for(int j=0;j<2;++j){
            g.tick(1/60.f,in);in.buttons=0;
            mix.update(g);
            mix.render(samples.data()+j*(Mixer::hz/rate),Mixer::hz/(rate*2));
        }
        ++frames;
        if(++tick>=cut.duration){
            if(cut.cue==Cue::Race||cut.cue==Cue::Deliver)return fail("time limit");
            next();
        }
        return true;
    }
    return false;
}
}
