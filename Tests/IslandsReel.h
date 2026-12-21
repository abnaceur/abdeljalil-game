#pragma once
#include "Checks.h"
#include "Showcase.h"

namespace test {
// Real input and physics at 60 Hz. Travel cuts use Pin Point, including
// the walking and passenger transitions. Only the camera is staged.
class IslandsReel {
    enum Cut { Enable,Saadiyat,Louvre,Yas,Cross,Circuit,Ocean,Plaza,Lookout,Airport,Board,Passenger,GPS,Depart };
    struct Shot {Cut cut; int duration; const char* title;};
    static constexpr Shot shots[]={
        {Enable,72,"companion"},{Saadiyat,90,"saadiyat"},{Louvre,99,"louvre"},
        {Yas,69,"yas"},{Cross,222,"bridge"},{Circuit,84,"circuit"},{Ocean,96,"ocean"},
        {Plaza,87,"plaza"},{Lookout,81,"lookout"},{Airport,72,"airport"},
        {Board,111,"boarding"},{Passenger,72,"passenger"},{GPS,75,"directions"},{Depart,120,"drive"}
    };
    size_t section=0;
    int tick=0,car=-1;
    float yaw=0,departure=0;
    Route bridge;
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
        const auto shot=shots[section];
        name=shot.title;
        const int i=tick;
        const float t=float(i)/(shot.duration-1);
        Input in;hud=true;
        auto arrive=[&](int id){
            if(!i){g.menu(Page::PinPoint,id);in.press(A::Accept);}
        };
        switch(shot.cut){
            case Enable:
                if(!i){
                    g.selected=7;
                    bridge.add(g.world.point(68));
                    for(const auto& path:g.world.passages)
                        if(distance(bridge.pts.back(),path.a)<.10f)bridge.add(path.b);
                    REQUIRE_GAME(bridge.length()>110);
                }
                if(i==22)in.press(A::Accept);
                if(i==55)in.press(A::Up);
                break;
            case Saadiyat:
                if(!i)in.press(A::Accept);
                if(i==10||i==22||i==34)in.press(A::Left);
                if(i==85)in.press(A::Accept);
                break;
            case Louvre:
                in.forward=1;
                break;
            case Yas:
                if(!i)g.menu(Page::PinPoint,54);
                if(i==6)in.press(A::Right);
                if(i==15||i==23)in.press(A::Down);
                if(i==65)in.press(A::Accept);
                break;
            case Cross:{
                const auto here=bridge.nearest(g.hero.p,0,bridge.length());
                const float steer=(bridge.at(here+1.4f)-g.hero.p).angle()-yaw;
                in.forward=std::cos(steer);in.steer=std::sin(steer);
                in.sprint=true;
                hud=i<120;
                break;
            }
            case Circuit:
                arrive(66);in.dx=i?-2.1f:0;
                break;
            case Ocean:
                arrive(81);
                if(i==14)in.press(A::Wave);
                break;
            case Plaza:
                arrive(85);in.forward=1;
                break;
            case Lookout:
                arrive(89);in.dx=i?-3.4f:0;break;
            case Airport:
                if(!i)g.menu(Page::PinPoint,77);
                if(i==64)in.press(A::Accept);
                break;
            case Board:
                if(!i)car=g.available;
                if(i==14)in.press(A::Use);
                hud=i<14;break;
            case Passenger:
                hud=false;break;
            case GPS:
                if(!i)g.menu(Page::Map,5);
                if(i==73)in.press(A::Use);
                break;
            case Depart:
                if(!i){
                    in.press(A::Recenter);
                    departure=g.gps.road.along(3).yaw;
                }
                in.forward=i<55?.63f:.25f;
                if(i>=36)in.steer=clamp(wrap(departure-g.car().yaw)*3.f,-1.f,1.f);
                break;
        }
        for(int j=0;j<2;++j){
            g.tick(1.f/60,in);in.buttons=0;
            mixer.update(g);mixer.render(samples.data()+j*(Mixer::hz/rate),Mixer::hz/(rate*2));
        }
        yaw=g.camera.yaw;
        if(!hud&&shot.cut==Cross){
            const V centre=g.hero.p+up(.9f),f=dir(g.hero.yaw);
            const float turn=(i-120)/102.f;
            look(g,centre-f*(7.f+2.f*turn)+f.right()*(1.f+5.f*turn)+up(6+10*turn),centre,47);
        }else if(!hud&&shot.cut==Board){
            const auto& c=g.cars.at(car);
            look(g,c.local(7.4f,1.65f-t,3.8f),c.local(.77f,0,.50f),46);
        }else if(shot.cut==Passenger){
            const auto& c=g.car();
            look(g,c.local(2.75f,.80f-.52f*t,1.24f),c.local(0,0,.89f),21);
        }
        ++frames;
        if(++tick==shot.duration){
            REQUIRE_GAME(g.showNora());
            if(shot.cut==Saadiyat)REQUIRE_GAME(g.live()&&g.currentPlace()==54);
            if(shot.cut==Yas)REQUIRE_GAME(g.live()&&g.currentPlace()==68);
            if(shot.cut==Cross)REQUIRE_GAME(g.hero.p.z>7&&distance(g.hero.p,g.nora.actor.p)<2.f);
            if(shot.cut==Airport)REQUIRE_GAME(g.currentPlace()==77&&g.available>=0);
            if(shot.cut==Board)REQUIRE_GAME(g.drivingNow()&&g.nora.seated);
            if(shot.cut==Depart)REQUIRE_GAME(g.guided()&&g.nora.seated&&g.car().speed>7&&g.gps.error<4.f);
            ++section;tick=0;
        }
        return true;
    }
};
}
