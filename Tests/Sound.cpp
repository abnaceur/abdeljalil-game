// Compare the real stereo mixer output under controlled, repeatable conditions.
// The shared island ambience cancels when two synchronized renders are subtracted.
#include "Checks.h"
#include "Mixer.h"
using namespace test;
namespace {
using Track=std::vector<std::int16_t>;
struct Level {
    double left=0,right=0,stereo=0;
    double mean() const {return (left+right)*.5;}
};
Level delta(const Track& a,const Track& b){
    REQUIRE_GAME(a.size()==b.size()&&!a.empty());
    Level x;
    for(size_t i=0;i<a.size();i+=2){
        const double l=int(a[i])-int(b[i]),r=int(a[i+1])-int(b[i+1]);
        x.left+=l*l;x.right+=r*r;x.stereo+=(l-r)*(l-r);
        REQUIRE_GAME(std::abs(int(a[i]))<=32100&&std::abs(int(a[i+1]))<=32100);
    }
    const double n=a.size()*.5;
    return {std::sqrt(x.left/n),std::sqrt(x.right/n),std::sqrt(x.stereo/n)};
}
}
int main(){
    DriveGame g;REQUIRE_GAME(g.load(file("Islands")));
    const auto bank=file("Sound");
    g.startRoam();
    g.profile.cfg.music=0;g.profile.cfg.sound=10;g.profile.cfg.traffic=0;
    g.sounds.clear();
    Mixer active,reference;
    REQUIRE_GAME(active.load(Reader(bank))&&reference.load(Reader(bank)));
    Track a(2*Mixer::hz),b(a.size());
    // Leave room between successive one-shots for their release tails.
    const int length=Mixer::hz;
    for(int k=0;k<int(Sfx::Size);++k){
        const bool right=(k%2)!=0;
        g.sound(Sfx(k),.84f,1,right?.8f:-.8f);
        active.update(g);reference.update(g);
        active.render(a.data(),length);reference.render(b.data(),length);
        const auto x=delta(a,b);
        REQUIRE_GAME(x.mean()>24);
        REQUIRE_GAME(right?x.right>x.left*2.2:x.left>x.right*2.2);
        active.render(a.data(),length);reference.render(b.data(),length);
    }
    // The mixer is evaluated separately from time stepping so the only
    // differences between these recordings come from the powertrain.
    g.driving=int(g.world.lots.size());
    auto record=[&](int kind,float regen=0.f,bool flying=false){
        Mixer mix;REQUIRE_GAME(mix.load(Reader(bank)));
        g.car().kind=kind;g.car().speed=24;g.motor={};
        g.motor.rpm=.45f;g.motor.load=.63f;g.motor.regen=regen;
        g.motor.mode=flying?AirMode::Cruise:AirMode::Road;
        g.motor.clearance=flying?44:0;g.car().deploy=flying?1:0;
        mix.update(g);
        Track clip(2*length);
        mix.render(clip.data(),length);
        return clip;
    };
    const auto eight=record(8),twelve=record(9),electric=record(10);
    const auto braking=record(10,.82f),aero=record(12),hover=record(12,0,true);
    const auto combustion=delta(eight,twelve),ev=delta(twelve,electric);
    const auto regen=delta(braking,electric),lift=delta(hover,aero);
    REQUIRE_GAME(combustion.mean()>1500&&ev.mean()>1000);
    REQUIRE_GAME(ev.stereo>100&&regen.mean()>350&&lift.mean()>1100&&lift.stereo>500);
    g.profile.cfg.sound=0;
    const auto muted=record(13,0,true);
    REQUIRE_GAME(delta(muted,Track(muted.size())).mean()==0);
    // Exercise the actual stereo playback heads, including an entire recording,
    // with all effects muted so an engine or an ambient loop cannot mask a gap.
    g.profile.cfg.music=4;g.music=true;g.startRoam();g.sounds.clear();
    Mixer radio;REQUIRE_GAME(radio.load(Reader(bank)));
    auto second=[&]{
        radio.update(g);radio.render(a.data(),length);
        return delta(a,Track(a.size()));
    };
    REQUIRE_GAME(second().mean()==0);
    button(g,Action::Use);ticks(g,64);REQUIRE_GAME(g.drivingNow());
    Track last;
    for(int song=0;song<int(playlist.size());++song){
        REQUIRE_GAME(g.radio.song==song);
        second();second();auto level=second();
        REQUIRE_GAME(level.mean()>400&&level.mean()<12500);
        REQUIRE_GAME(g.radio.progress>0&&g.radio.progress<.11f);
        if(!last.empty())REQUIRE_GAME(delta(last,a).mean()>540);
        std::printf("Radio  %s  %.1f RMS  %.1f stereo difference\n",playlist[song].title,level.mean(),level.stereo);
        last=a;button(g,Action::Next);
    }
    REQUIRE_GAME(g.radio.song==0);
    button(g,Action::Prev);REQUIRE_GAME(g.radio.song==4);
    button(g,Action::Next);second();second();
    button(g,Action::Radio);for(int i=0;i<4;++i)second();REQUIRE_GAME(second().mean()<1);
    const float paused=g.radio.progress;
    second();REQUIRE_GAME(g.radio.progress==paused);
    button(g,Action::Radio);REQUIRE_GAME(second().mean()>400);
    button(g,Action::Use);ticks(g,60);
    REQUIRE_GAME(!g.drivingNow());
    for(int i=0;i<4;++i)second();
    REQUIRE_GAME(second().mean()<1);
    button(g,Action::Use);ticks(g,64);REQUIRE_GAME(g.drivingNow());
    // The audio device clock controls the segue even when rendering is slow.
    for(int i=0;i<203&&g.radio.song==0;++i){
        radio.update(g);radio.render(a.data(),length);
    }
    REQUIRE_GAME(g.radio.song==1);
    auto segue=second();
    REQUIRE_GAME(segue.mean()>400);
    // A pause freezes the record while menu music takes over.
    auto mark=g.radio.progress;
    button(g,Action::Pause);second();second();
    REQUIRE_GAME(g.radio.song==1&&g.radio.progress==mark);
    g.resume();second();second();
    REQUIRE_GAME(g.radio.song==1&&g.radio.progress>mark);
    for(int model:{10,12}){
        g.startRoam();g.cars[g.world.lots.size()].kind=model;
        button(g,Action::Use);ticks(g,70);
        if(model==12){button(g,Action::Flight);ticks(g,140);REQUIRE_GAME(g.flying());}
        REQUIRE_GAME(g.drivingNow()&&g.car().kind==model);
        mark=g.radio.progress;
        second();auto playing=second();
        REQUIRE_GAME(playing.mean()>400&&g.radio.song==1&&g.radio.progress>mark);
    }
    std::puts("Radio track changes, mute, automatic advance, pause, re-entry, electric and flying cars passed.");
    std::printf("All %d effects pan correctly. V8/V12, EV, regen, lift and mute passed. RMS changes %.0f %.0f %.0f %.0f.\n",
                int(Sfx::Size),combustion.mean(),ev.mean(),regen.mean(),lift.mean());
}
