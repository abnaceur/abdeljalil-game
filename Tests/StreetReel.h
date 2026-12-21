#pragma once
#include "StreetSetup.h"
#include "Showcase.h"

namespace test {
// A deterministic capture. Arrange the encounters once, then let the live
// simulation handle timing, contact, wind-up, movement, light and sound.
class StreetReel {
    enum Cut { Portrait,Meet,Spar,Combo,Drive,Impact,Evening,Flight };
    struct Shot {Cut cut;int frames;const char* title;};
    static constexpr Shot shots[]={
        {Portrait,64,"abdeljalil"},{Meet,91,"greeting"},{Spar,83,"guard"},{Combo,149,"combo"},
        {Drive,162,"radio"},{Impact,103,"impact"},{Evening,193,"ev"},{Flight,226,"flight"}
    };
    size_t section=0;
    int tick=0;
    static void look(DriveGame& g,V eye,V target,float fov){
        V d=target-eye;
        g.camera={eye,d.angle(),std::atan2(d.z,d.xy().length()),fov};
    }
    static void changeCar(DriveGame& g,int kind){
        g.startRoam();
        g.cars[g.world.lots.size()].kind=kind;
        button(g,Action::Use);ticks(g,63);
        REQUIRE_GAME(g.drivingNow()&&g.car().kind==kind);
        g.toastTime=0;g.sounds.clear();
    }
public:
    static constexpr int rate=Showcase::rate;
    std::array<std::int16_t,Showcase::samplesPerFrame> samples{};
    bool hud=false;
    int frames=0;
    const char* name="";
    const char* error=nullptr;
    bool advance(DriveGame& g,Mixer& mixer){
        if(section>=std::size(shots))return false;
        const auto& shot=shots[section];
        name=shot.title;
        const int i=tick;
        const float t=float(tick)/(shot.frames-1);
        Input in;hud=false;
        if(!i){
            switch(shot.cut){
                case Portrait:g.profile.cfg.traffic=1;g.profile.cfg.music=5;g.profile.cfg.sound=9;g.startRoam();break;
                case Meet:pairUp(g,1.86f,1984);break;
                case Spar:case Combo:pairUp(g,1.02f,231578);break;
                case Drive:g.startRoam();break;
                case Impact:{
                    int other=approachCar(g,16.f,pi*.5f,1.06f);
                    g.cars[other].p+=dir(g.car().yaw)*7.f;
                    break;
                }
                case Evening:changeCar(g,10);break;
                case Flight:g.profile.cfg.light=1;changeCar(g,12);break;
            }
            g.toastTime=0;g.sounds.clear();
        }
        switch(shot.cut){
            case Portrait:break;
            case Meet:if(i==2)in.press(Action::Wave);break;
            case Spar:
                if(i==8)in.press(Action::Strike);
                in.focus=i>=21&&i<68;
                break;
            case Combo:
                if(i==10||i==21)in.press(Action::Strike);
                if(i==45)in.press(Action::Kick);
                break;
            case Drive:
                if(i==5)in.press(Action::Use);
                if(i>46)in.forward=1;
                hud=i>=39;break;
            case Impact:in.brake=i>16;break;
            case Evening:
                if(i==0)in.press(Action::Next);
                if(i==7||i==52||i==105||i==151)in.press(Action::Time);
                if(i>4)in.forward=i<145?1:0;
                hud=i<77;break;
            case Flight:
                if(i==1)in.press(Action::Next);
                if(i==11)in.press(Action::Flight);
                if(i>37){in.sprint=i<176;in.forward=i<196?1:0;}
                if(i>130&&i<151)in.steer=.19f;
                hud=i>=56&&i<111;break;
        }
        for(int j=0;j<2;++j){
            g.tick(1.f/60,in);in.buttons=0;
            mixer.update(g);mixer.render(samples.data()+j*(Mixer::hz/rate),Mixer::hz/(rate*2));
        }
        const V f=dir(g.hero.yaw);
        if(shot.cut==Portrait){
            V face=g.hero.p+up(1.56f-.24f*t);
            look(g,face+dir(g.hero.yaw+.64f-.46f*t)*(1.11f+.94f*t)+up(.067f),face,32);
        }else if(shot.cut<=Combo){
            V target=(g.hero.p+g.people[0].p)*.5f+up(shot.cut==Meet?1.17f:.995f);
            const float z=shot.cut==Combo?.3f+.35f*t:.21f;
            const float range=shot.cut==Combo?3.83f+.77f*smooth((t-.3f)*3):shot.cut==Meet?4.2f:3.41f;
            look(g,target-f.right()*range+f*(.82f-1.61f*t)+up(z),target,shot.cut==Meet?31.f:39.f);
        }else if(shot.cut==Drive&&!hud){
            const auto& c=g.cars[g.world.lots.size()];
            look(g,c.local(1.94f-t*2.2f,-5.8f,1.42f),c.local(.06f,-.68f,1.f),33.f);
        }else if(shot.cut==Impact){
            auto& c=g.car();
            const auto& other=g.cars[0];
            V target=(other.p+c.p)*.5f+up(.78f);
            const V axis=dir(-.5f*pi);
            look(g,target-axis.right()*(8.9f-1.2f*t)-axis*(3.25f-5*t)+up(2.46f-1.36f*t),target,42);
        }else if(shot.cut==Evening&&!hud){
            auto& c=g.car();
            const float angle=1.21f+.99f*t;
            look(g,c.local(7.42f*std::cos(angle),-7.42f*std::sin(angle),1.22f+1.02f*t),c.p+up(.75f),33);
        }else if(shot.cut==Flight&&!hud){
            auto& c=g.car();
            const float a=i<56?-.55f-3.21f*t:-.66f-2.07f*smooth((i-111)/114.f);
            look(g,c.local(9.5f*std::cos(a),9.5f*std::sin(a),1.32f+1.46f*c.deploy),c.p+up(.76f),33);
        }
        ++frames;
        if(++tick==shot.frames){
            if(shot.cut==Drive)REQUIRE_GAME(g.car().speed>24);
            if(shot.cut==Combo)REQUIRE_GAME(g.people[0].balance<.21f);
            if(shot.cut==Evening)REQUIRE_GAME(g.profile.cfg.light==3);
            if(shot.cut==Flight)REQUIRE_GAME(g.flying()&&g.motor.clearance>28);
            tick=0;++section;
        }
        return true;
    }
};
}
