#pragma once
#include "Checks.h"
#include "Showcase.h"

namespace test {
// Fixed-step shots for the vehicle and street-level update. Player movement,
// doors, lighting, suspension and stereo sound all come from the live game.
// The in-memory collection unlocks the six cars only for the recording.
class Highlights {
    enum class Shot { Gallery, Board, Drive, Visit, Takeoff, Flight };
    struct Cut {Shot shot;int id,light,length;const char* name;};
    static constexpr Cut shots[]={
        {Shot::Gallery,8,0,53,"sahil"},{Shot::Drive,8,0,99,"royale"},
        {Shot::Gallery,9,0,55,"barq"},{Shot::Board,9,0,48,"scissor"},{Shot::Drive,9,0,124,"v12"},
        {Shot::Gallery,10,0,52,"luma"},{Shot::Drive,10,1,126,"electric"},
        {Shot::Gallery,11,0,54,"nawa"},{Shot::Drive,11,2,95,"regeneration"},
        {Shot::Visit,8,0,134,"mangrove"},{Shot::Visit,7,2,128,"shams"},
        {Shot::Visit,3,0,117,"galleria"},
        {Shot::Gallery,13,0,63,"saqr"},{Shot::Takeoff,13,0,187,"landing"},
        {Shot::Gallery,12,0,55,"falak"},{Shot::Flight,12,1,286,"flight"}
    };
    size_t section=0;
    int tick=0;
    static void look(DriveGame& g,V p,V target,float fov){
        V delta=target-p;
        g.camera={p,delta.angle(),std::atan2(delta.z,delta.xy().length()),fov};
    }
public:
    static constexpr int rate=Showcase::rate;
    std::array<std::int16_t,Showcase::samplesPerFrame> samples{};
    int frames=0;
    bool hud=false;
    const char* name="";
    const char* error=nullptr;
    bool advance(DriveGame& g,Mixer& mixer){
        if(section>=std::size(shots))return false;
        if(!frames){
            g.startRoam();g.profile.cfg.sound=10;g.profile.cfg.music=0;
            g.profile.cfg.traffic=0;
        }
        const auto& cut=shots[section];
        const int k=cut.id;
        const int i=tick;
        const float t=float(i)/float(cut.length-1);
        name=cut.name;
        Input in;
        hud=cut.shot==Shot::Gallery;
        if(!i){
            g.profile.cfg.light=cut.light;
            if(cut.shot==Shot::Visit){
                g.warp(k);g.profile.cfg.traffic=0;
            }else if(cut.shot==Shot::Gallery){
                g.startRoam();
                g.profile.garage|=1u<<k;
                button(g,Action::Garage);
                for(size_t n=0;n<models.size()&&g.selected!=k;++n)button(g,Action::Down);
                REQUIRE_GAME(g.page==Page::Garage&&g.selected==k);
                g.sounds.clear();g.sound(Sfx::Select,.39f);
            }else if(cut.shot==Shot::Board){
                button(g,Action::Accept);
                REQUIRE_GAME(g.drivingNow()&&g.car().kind==k);
                button(g,Action::Use);ticks(g,65);
                REQUIRE_GAME(!g.drivingNow()&&g.available>=0);
                g.sounds.clear();
            }else{
                if(!g.drivingNow())button(g,Action::Accept);
                REQUIRE_GAME(g.drivingNow()&&g.car().kind==k);
            }
        }
        switch(cut.shot){
        case Shot::Gallery:break;
        case Shot::Board:if(i==8)in.press(Action::Use);break;
        case Shot::Drive:
            in.forward=i<12?0:(t<.78f||!g.car().spec().electric())?1:0;
            if(k==11&&i==48)in.press(Action::Horn);
            if(k==9&&i>68)hud=true;
            break;
        case Shot::Visit:
            in.sprint=i< (k==3?36:k==8?55:65);
            in.forward=i< (k==3?62:k==8?83:101)?1:0;
            hud=i<38;
            break;
        case Shot::Takeoff:
            if(i==17||i==85)in.press(Action::Flight);
            break;
        case Shot::Flight:
            if(i==13)in.press(Action::Flight);
            if(i>43){in.sprint=i<199;in.forward=i<235?1:0;}
            if(i>148&&i<163)in.steer=.18f;
            if(i>183&&i<201)in.steer=-.15f;
            hud=i>=62&&i<139;
            break;
        }
        for(int j=0;j<2;++j){
            g.tick(1.f/60,in);in.buttons=0;
            mixer.update(g);
            mixer.render(samples.data()+j*(Mixer::hz/rate),Mixer::hz/(rate*2));
        }
        if(cut.shot==Shot::Board){
            const auto& c=g.cars[g.world.lots.size()];
            look(g,c.local(-2.1f+t*.83f,-6.47f,1.61f),c.local(.03f,-.66f,1.06f),32);
        }else if(cut.shot==Shot::Drive&&!hud){
            const Car& c=g.car();
            float a=k==10?-.35f-.82f*t:k==9?.86f-.95f*t:k==11?-.91f-.78f*t:1.45f-.77f*t;
            if(k==9||k==11)a+=pi;
            if(k==8||k==11)a=-a;
            look(g,c.local(7.7f*std::cos(a),7.7f*std::sin(a),1.36f+.76f*t),c.p+up(.77f),32);
        }else if(cut.shot==Shot::Visit&&!hud){
            const auto& e=g.world.entrances[k==8?0:k==7?1:5];
            const float u=smooth(float(i-38)/(cut.length-39));
            if(i<cut.length-37){
                look(g,e.position(7.37f-u*3.4f,2.935f-u*2.4f,1.64f),e.position(-.86f,0,1.78f),48);
            }else{
                look(g,e.position(1.38f-u*.55f,-1.015f,1.72f),e.position(-4.5f,0,1.44f),53);
            }
        }else if(cut.shot==Shot::Takeoff){
            const Car& c=g.car();
            const float a=-.49f-1.43f*t;
            look(g,c.local(7.85f*std::cos(a),7.85f*std::sin(a),1.57f+1.64f*c.deploy),c.p+up(.72f),34);
        }else if(cut.shot==Shot::Flight&&!hud){
            const Car& c=g.car();
            const float a=i<62?-.48f-3.16f*t:-.58f-2.02f*smooth(float(i-139)/146);
            look(g,c.local(8.8f*std::cos(a),8.8f*std::sin(a),1.22f+1.12f*c.deploy),c.p+up(.78f),34);
        }
        ++frames;
        if(++tick>=cut.length){
            if(cut.shot==Shot::Visit)REQUIRE_GAME(g.insideLobby()>.76f);
            if(cut.shot==Shot::Takeoff)REQUIRE_GAME(!g.flying()&&g.car().deploy==0);
            if(cut.shot==Shot::Flight)REQUIRE_GAME(g.flying()&&g.car().p.z>60);
            tick=0;++section;
        }
        return true;
    }
};
}
