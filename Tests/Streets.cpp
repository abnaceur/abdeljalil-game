#include "StreetSetup.h"
#include "Presentation.h"
#include "StreetLife.h"
using namespace test;
namespace {
void lighting(DriveGame& g){
    g.startRoam();
    for(int n:{4,1,2,3,0}){
        button(g,Action::Time);
        REQUIRE_GAME(g.profile.cfg.light==n&&g.dirty);
        Profile reloaded;REQUIRE_GAME(reloaded.decode(g.profile.encode())&&reloaded.cfg.light==n);
        REQUIRE_GAME(g.profile.encode().size()==140);
        REQUIRE_GAME(g.cars.front().lamps==(n==2));
    }
    REQUIRE_GAME(dir(suns[1].yaw*deg).dot(dir(suns[3].yaw*deg))<-.96f&&suns[4].pitch>suns[0].pitch);
    Profile invalid=g.profile;
    invalid.cfg.light=int(td::daylight.size());
    Profile checked;REQUIRE_GAME(!checked.decode(invalid.encode()));
    button(g,Action::Time);button(g,Action::Time);button(g,Action::Time);
    REQUIRE_GAME(g.profile.cfg.light==2);
    atWheel(g);REQUIRE_GAME(g.car().lamps);
    button(g,Action::Lights);REQUIRE_GAME(!g.car().lamps);
    button(g,Action::Time);button(g,Action::Time);
    REQUIRE_GAME(g.profile.cfg.light==0&&!g.car().lamps);
    g.startRoam();g.menu(Page::Settings,4);
    for(int n:{4,1,2,3,0}){button(g,Action::Right);REQUIRE_GAME(g.profile.cfg.light==n);}
    for(int n:{3,2,1,4,0}){button(g,Action::Left);REQUIRE_GAME(g.profile.cfg.light==n);}
    g.resume();
    std::puts("All lighting presets, headlamp changes, save round trips and both control paths passed.");
}
void approachResidents(DriveGame& g){
    // Use normal player movement and the live sidewalk population.
    for(int place:{3,7,5,8,0,13,12,15,16,17}){
        g.startRoam(place);
        const auto near=std::min_element(g.people.begin(),g.people.end(),[&](const auto& a,const auto& b){
            return distance2(g.hero.p,a.p)<distance2(g.hero.p,b.p);
        });
        REQUIRE_GAME(near!=g.people.end());
        const int lane=near->lane;
        button(g,Action::Wave);
        bool close=false;
        for(int i=0;i<380;++i){
            auto person=std::find_if(g.people.begin(),g.people.end(),[&](const auto& p){return p.lane==lane;});
            if(person==g.people.end())break;
            const V d=person->p-g.hero.p;
            if(d.length()<1.05f&&dir(g.hero.yaw).dot(d.unit())>.88f){close=true;break;}
            float angle=d.angle()-g.camera.yaw;
            Input in;in.forward=std::cos(angle);in.steer=std::sin(angle);
            in.sprint=d.length()>2.f;
            ticks(g,1,in);
        }
        g.sounds.clear();
        button(g,Action::Strike);ticks(g,18);
        std::printf("Approach from %s, close %d, lane %d, opponent %d, contact %d\n",landmarks[place],close,lane,g.opponent()?g.opponent()->lane:-1,heard(g,Sfx::Punch));
        REQUIRE_GAME(close&&g.opponent()&&g.opponent()->lane==lane&&heard(g,Sfx::Punch));
    }
    std::puts("Walked to residents from ten real travel points and made contact.");
}
void meetings(DriveGame& g){
    for(int i=0;i<travelCount;++i){
        g.startRoam(i);
        float closest=1.e5f;
        for(const auto& p:g.people)closest=std::min(closest,distance(g.hero.p,p.p));
        std::printf("Start %d has %zu nearby pedestrians, closest %.1f m\n",i,g.people.size(),closest);
    }
    pairUp(g);
    button(g,Action::Wave);ticks(g,51);REQUIRE_GAME(g.people.front().wave>.75f);
    button(g,Action::Strike);
    REQUIRE_GAME(g.hero.motion==Motion::Jab&&heard(g,Sfx::Swing)&&g.people[0].balance==1);
    ticks(g,12);REQUIRE_GAME(g.people[0].balance<.8f&&heard(g,Sfx::Punch));
    REQUIRE_GAME(g.people[0].duel>0&&g.opponent());
    button(g,Action::Strike);ticks(g,16);REQUIRE_GAME(g.hero.motion==Motion::Cross);
    ticks(g,20);
    REQUIRE_GAME(g.people[0].balance<.5f);
    ticks(g,18);
    button(g,Action::Kick);ticks(g,24);
    REQUIRE_GAME(heard(g,Sfx::Kick)&&g.people[0].down>0&&g.people[0].vertical>0);
    ticks(g,23);
    REQUIRE_GAME(g.people[0].fall>.8f);
    StreetLife crowd;
    crowd.drawPerson(g.people[0],4);
    for(const auto& v:crowd.triangles)REQUIRE_GAME(v.position.z>=g.people[0].p.z-.001f&&v.normal.finite()&&v.normal.len2()>.98f);
    ticks(g,218);
    REQUIRE_GAME(g.people[0].fall==0&&!g.people[0].fallen());
    pairUp(g);
    button(g,Action::Strike);ticks(g,30);g.sounds.clear();
    Input block;block.focus=true;
    for(int frame=0;frame<74;++frame){
        ticks(g,1,block);
        if(frame>=20)REQUIRE_GAME(g.hero.motion==Motion::Cover&&g.hero.blend==1);
    }
    REQUIRE_GAME(g.hero.motion==Motion::Cover&&heard(g,Sfx::Block)&&g.fight.balance==1);
    block.steer=-1;ticks(g,14,block);
    REQUIRE_GAME(g.hero.motion==Motion::Left&&HeroDraw(g).cover>.95f);
    block.steer=0;
    for(int frame=0;frame<14;++frame){
        ticks(g,1,block);
        REQUIRE_GAME((g.hero.motion==Motion::Cover&&g.hero.blend==1)||HeroDraw(g).cover>.95f);
    }
    REQUIRE_GAME(g.hero.motion==Motion::Cover&&g.hero.blend==1);
    pairUp(g);button(g,Action::Strike);ticks(g,101);
    REQUIRE_GAME(g.fight.balance<1&&g.hero.motion==Motion::Recoil);
    bool down=false;
    for(int k=0;k<600;++k){
        ticks(g,1);
        if(g.hero.motion==Motion::Recover){down=true;break;}
    }
    REQUIRE_GAME(down);
    ticks(g,129);REQUIRE_GAME(g.hero.motion!=Motion::Recover&&g.fight.balance>.5f);
    pairUp(g,2.45f);g.sounds.clear();
    button(g,Action::Strike);ticks(g,17);REQUIRE_GAME(!heard(g,Sfx::Punch)&&g.people[0].balance==1);
    pairUp(g);
    button(g,Action::Strike);ticks(g,30);
    Input leave;leave.forward=-1;leave.sprint=true;
    ticks(g,43,leave);
    REQUIRE_GAME(g.people[0].duel==0&&g.fight.balance==1);
    // Glass blocks the first contact while the actual entrance is opening.
    pairUp(g);
    const auto& e=g.world.entrances[0];
    g.hero.p=e.position(.55f);g.hero.yaw=wrap(e.yaw+pi);
    auto& resident=g.people.front();resident.p=e.position(-.54f);resident.floorZ=resident.p.z;
    g.sounds.clear();button(g,Action::Strike);ticks(g,15);
    REQUIRE_GAME(g.doors[0].open<.5f&&!heard(g,Sfx::Punch)&&g.people[0].balance==1);
    g.sounds.clear();ticks(g,44);button(g,Action::Strike);ticks(g,15);
    REQUIRE_GAME(g.doors[0].open>.99f&&heard(g,Sfx::Punch)&&g.people[0].balance<.8f);
    g.profile.cfg.traffic=0;ticks(g,2);REQUIRE_GAME(g.people.empty());
    g.profile.cfg.traffic=1;ticks(g,4);
    std::puts("Wave, timed combo, kick, guard, movement, counter, recovery and missed contacts passed.");
}
void physics(DriveGame& g){
    for(float speed:{1.85f,14.f}){
        approachPerson(g,speed);
        auto before=g.people[0].p;
        ticks(g,11);
        REQUIRE_GAME(heard(g,Sfx::Bump)&&g.people[0].fallen()==(speed>4));
        REQUIRE_GAME(distance(before,g.people[0].p)>.11f&&g.car().speed<speed);
        if(speed>4){
            REQUIRE_GAME(g.people[0].p.z>before.z+.12f&&g.motor.impact>0);
            Input brake;brake.brake=true;ticks(g,230,brake);
            REQUIRE_GAME(heard(g,Sfx::Tumble)&&g.people[0].fall==0&&g.people[0].p.finite());
        }
    }
    for(float angle:{0.f,pi*.5f}){
        int index=approachCar(g,17.f,angle,angle==0?0.f:.89f);
        auto& target=g.cars[index];auto before=target.p;
        ticks(g,8);
        REQUIRE_GAME(heard(g,Sfx::Panel)&&g.motor.impact>0&&g.car().speed<15);
        REQUIRE_GAME(distance(before,target.p)>.25f&&target.loose>0);
        if(angle!=0)REQUIRE_GAME(std::abs(target.spin)>.05f);
        Input brake;brake.brake=true;ticks(g,290,brake);
        REQUIRE_GAME(target.loose<=0&&target.speed==0&&target.p.finite());
        REQUIRE_GAME(std::abs(g.car().heave)<.01f);
    }
    // Meet an actual moving driver along their live traffic route.
    atWheel(g);
    REQUIRE_GAME(g.fleetStart()<int(g.cars.size()));
    auto& other=g.cars[g.fleetStart()];
    REQUIRE_GAME(other.path>=0&&other.speed>0);
    g.car().yaw=wrap(other.yaw+pi);
    g.car().p=other.local(other.spec().halfLength()+g.car().spec().halfLength()+.82f,0);
    g.car().speed=13;g.sounds.clear();ticks(g,9);
    REQUIRE_GAME(other.path<0&&other.loose>0&&g.car().speed<3&&heard(g,Sfx::Panel));
    auto landing=other.p;ticks(g,270);
    REQUIRE_GAME(other.path<0&&other.loose==0&&distance(landing,other.p)<2);
    atWheel(g);Input throttle;throttle.forward=1;ticks(g,104,throttle);
    REQUIRE_GAME(g.car().dive>0);
    throttle.forward=-1;ticks(g,19,throttle);REQUIRE_GAME(g.car().dive<-.005f);
    std::puts("Pedestrian bumps and falls, car momentum, spin, damping and chassis pitch passed.");
}
}
int main(){
    DriveGame game;
    REQUIRE_GAME(game.load(file("Islands"))&&game.loadWalks(Reader(file("Walks"))));
    approachResidents(game);lighting(game);meetings(game);physics(game);
}
