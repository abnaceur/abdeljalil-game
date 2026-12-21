#pragma once
#include "Checks.h"
#include "Showcase.h"

namespace test {
// Record real races, cutting out the middle of each round. The controls
// and simulation run all the way to the chequered flag between shots.
class MarinaReel {
    enum Cut { Menu,Series,Barq,Sahil,Najm,Grid,Start,Camera,Hotel,Result,Reverse,Final,Championship,Return };
    struct Shot {Cut cut;int duration;const char* title;};
    static constexpr Shot shots[]={
        {Menu,54,"missions"},{Series,81,"marina"},{Barq,54,"barq"},{Sahil,54,"sahil"},{Najm,66,"najm"},
        {Grid,123,"lights"},{Start,168,"launch"},{Camera,123,"onboard"},{Hotel,135,"hotel"},
        {Result,87,"standings"},{Reverse,102,"reverse"},{Final,146,"finish"},
        {Championship,103,"championship"},{Return,54,"nora"}
    };
    size_t section=0;
    int tick=0;
    static Input raceInput(const DriveGame& g){
        const auto& gp=g.gp;
        const auto& driver=gp.field[0];
        const float speed=g.car().speed;
        Input gas;gas.forward=1;
        gas.sprint=speed<82&&marinaPoint(driver.metres+40).pace>speed+13;
        // Steer for the inside of the next bend, leaving room for a pass.
        float aim=clamp(marinaPoint(driver.metres+7).bend*100,-2.5f,2.5f);
        float closest=25;
        for(int id=1;id<gridSize;++id){
            auto& other=gp.field[id];
            float gap=other.metres-driver.metres;
            if(gap>1&&gap<closest){closest=gap;aim=other.offset>0?-3.1f:3.1f;}
        }
        gas.steer=clamp((aim-driver.offset)*.48f,-1,1);
        return gas;
    }
    static void raceTo(DriveGame& g,float mark){
        for(int i=0;i<16000&&g.live()&&g.gp.field[0].metres<mark;++i){
            g.tick(1.f/60,raceInput(g));
            if(g.live())g.sounds.clear();
        }
        REQUIRE_GAME(g.gp.field[0].metres>=mark);
    }
    static void look(DriveGame& g,V eye,V point,float fov){
        const auto ray=point-eye;
        g.camera={eye,ray.angle(),std::atan2(ray.z,ray.xy().length()),fov};
    }
public:
    static constexpr int rate=Showcase::rate;
    std::array<std::int16_t,Showcase::samplesPerFrame> samples{};
    bool hud=true;
    int frames=0;
    const char* name="";
    const char* error=nullptr;
    bool advance(DriveGame& g,Mixer& mixer){
        using A=Action;
        if(section==std::size(shots))return false;
        const auto shot=shots[section];
        name=shot.title;
        Input in;hud=true;
        auto race=[&](){if(g.live())in=raceInput(g);};
        auto press=[&](A key){if(!tick)in.press(key);};
        switch(shot.cut){
            case Menu:
                if(!tick){g.setCompanion(true);g.selected=8;}
                break;
            case Series:case Barq:case Grid:press(A::Accept);break;
            case Sahil:case Najm:press(A::Down);break;
            case Start:race();break;
            case Camera:race();press(A::Camera);if(tick==1)in.press(A::Camera);break;
            case Hotel:
                if(!tick){button(g,A::Camera);raceTo(g,4188);}
                race();break;
            case Result:
                if(!tick)raceTo(g,circuitLength);
                break;
            case Reverse:
                if(!tick){button(g,A::Accept);raceTo(g,-60);}
                race();hud=tick<53;
                break;
            case Final:
                if(!tick){
                    raceTo(g,circuitLength);
                    button(g,A::Accept);raceTo(g,circuitLength*2-287);
                }
                race();break;
            case Championship:
                if(!tick)raceTo(g,circuitLength*2);
                break;
            case Return:press(A::Back);break;
        }
        for(int j=0;j<2;++j){
            g.tick(1.f/60,in);in.buttons=0;
            mixer.update(g);mixer.render(samples.data()+j*(Mixer::hz/rate),Mixer::hz/(rate*2));
        }
        if(shot.cut==Reverse&&!hud){
            const auto& c=g.car();
            const V forward=dir(marinaPoint(g.gp.field[0].metres).yaw);
            // Follow the gap between the cars ahead as the field closes up.
            const float pan=(tick-53.f)/(shot.duration-54);
            const V eye=c.p+forward*(6.2f-1.27f*pan)-forward.right()*(3.1f-.86f*pan)+up(.81f+.23f*pan);
            look(g,eye,c.p+forward*(.41f*pan)+up(.56f+.08f*pan),39.f+2*pan);
        }
        ++frames;
        if(++tick==shot.duration){
            if(shot.cut==Grid)REQUIRE_GAME(g.live()&&g.gp.active()&&g.car().kind==firstFormula+2);
            if(shot.cut==Start)REQUIRE_GAME(g.gp.rank()<5&&g.gp.seconds>5);
            if(shot.cut==Camera)REQUIRE_GAME(g.cameraMode==2);
            if(shot.cut==Result)REQUIRE_GAME(g.page==Page::Standings&&g.profile.tournament.round==1);
            if(shot.cut==Reverse)REQUIRE_GAME(g.gp.round==1);
            if(shot.cut==Championship)REQUIRE_GAME(g.page==Page::Standings&&g.profile.tournament.round==3);
            if(shot.cut==Return)REQUIRE_GAME(g.live()&&g.showNora()&&!g.assignment());
            ++section;tick=0;
        }
        return true;
    }
};
}

