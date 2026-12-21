#pragma once
#include "Checks.h"
#include "Showcase.h"

namespace test {
// One continuous trip through both menus. Only the camera and menu highlight
// are directed here. All movement, door timing and seating come from the game.
class CompanionReel {
    enum Cut { Enable,Pin,Hello,Follow,Return,Board,Ride,Drive,Rejoin,Disable };
    struct Shot {Cut cut;int duration;const char* title;};
    static constexpr Shot shots[]={
        {Enable,96,"show-companion"},{Pin,81,"pin-point"},{Hello,99,"hello"},
        {Follow,138,"follow"},{Return,91,"boulevard"},{Board,104,"boarding"},
        {Ride,82,"passengers"},{Drive,135,"drive"},{Rejoin,126,"together"},{Disable,86,"solo"}
    };
    size_t section=0;
    int tick=0,vehicle=-1;
    static void look(DriveGame& g,V eye,V target,float fov){
        const V d=target-eye;
        g.camera={eye,d.angle(),std::atan2(d.z,d.xy().length()),fov};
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
        const auto& shot=shots[section];
        name=shot.title;
        const int i=tick;
        const float t=float(i)/(shot.duration-1);
        Input in;hud=true;
        switch(shot.cut){
            case Enable:
                if(i==0)g.selected=7;
                if(i==26)in.press(A::Accept);
                if(i==71)in.press(A::Up);
                break;
            case Pin:
                if(i==0||i==68)in.press(A::Accept);
                if(i==14)g.selected=1;
                break;
            case Hello:
                if(i==13)in.press(A::Wave);
                hud=false;break;
            case Follow:
                in.forward=1;in.sprint=i>73;
                if(i<66)in.dx=7.9f*std::sin(pi*(i+.5f)/66);
                break;
            case Return:
                if(i==0)in.press(A::Pause);
                if(i==1)g.selected=6;
                if(i==29||i==78)in.press(A::Accept);
                if(i==40)g.selected=5;
                break;
            case Board:
                if(!i)vehicle=g.available;
                if(i==11)in.press(A::Use);
                hud=i<11;break;
            case Ride:
                if(i>47)in.forward=1;
                hud=false;break;
            case Drive:
                if(i<62)in.forward=1;
                else if(g.car().speed>1.9f)in.forward=-1;
                else in.brake=true;
                break;
            case Rejoin:
                if(!i)in.press(A::Use);
                if(i>=69)in.forward=1;
                hud=i>=69;break;
            case Disable:
                if(!i)in.press(A::Pause);
                if(i==1)g.selected=7;
                if(i==34)in.press(A::Accept);
                if(i==63)in.press(A::Back);
                break;
        }
        for(int j=0;j<2;++j){
            g.tick(1.f/60,in);in.buttons=0;
            mixer.update(g);mixer.render(samples.data()+j*(Mixer::hz/rate),Mixer::hz/(rate*2));
        }
        if(shot.cut==Hello){
            const V target=(g.hero.p+g.nora.actor.p)*.5f+up(.99f);
            look(g,target+dir(g.hero.yaw+.45f-.48f*t)*3.58f+up(.27f),target,36);
        }else if(!hud&&(shot.cut==Board||shot.cut==Rejoin)){
            const auto& c=g.cars[vehicle];
            look(g,c.local(-5.9f,-.75f+2.f*t,3.45f),c.local(-.98f,0,.65f),42);
        }else if(shot.cut==Ride){
            const auto& c=g.car();
            look(g,c.local(2.62f,1.35f-.41f*t,1.23f),c.local(0,0,.89f),21);
        }
        ++frames;
        if(++tick==shot.duration){
            if(shot.cut==Enable)REQUIRE_GAME(g.showNora()&&g.selected==6);
            if(shot.cut==Pin)REQUIRE_GAME(g.live()&&g.currentPlace()==1);
            if(shot.cut==Follow)REQUIRE_GAME(g.nora.actor.motion==Motion::Run);
            if(shot.cut==Return)REQUIRE_GAME(g.live()&&g.currentPlace()==5&&g.available>=0);
            if(shot.cut==Board)REQUIRE_GAME(g.drivingNow()&&g.nora.seated);
            if(shot.cut==Drive)REQUIRE_GAME(g.drivingNow()&&std::abs(g.car().speed)<2);
            if(shot.cut==Rejoin)REQUIRE_GAME(!g.drivingNow()&&distance(g.hero.p,g.nora.actor.p)<2);
            if(shot.cut==Disable)REQUIRE_GAME(g.live()&&!g.showNora());
            tick=0;++section;
        }
        return true;
    }
};
}
