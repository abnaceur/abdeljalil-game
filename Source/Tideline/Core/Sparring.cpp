#include "DriveGame.h"

namespace td {
namespace {
struct ActionBeat {float contact,duration,cost,damage,range;};
ActionBeat beat(Motion m){
    // Animation sample indices on the 30 Hz game rig.
    switch(m){
        case Motion::Jab:return {5/30.f,14/30.f,.126f,.24f,1.22f};
        case Motion::Cross:return {8/30.f,18/30.f,.165f,.34f,1.3f};
        case Motion::Kick:return {11/30.f,25/30.f,.25f,.44f,1.62f};
        default:return {};
    }
}
}
bool DriveGame::clearPath(V a,V b) const{
    if(std::abs(a.z-b.z)>.65f)return false;
    if(world.cameraTrace(a+up(1.22f),b+up(1.22f),.093f)<.98f)return false;
    for(float t:{.25f,.5f,.75f}){
        V sample=mix(a,b,t);
        if(hitDoors(sample,.27f,1.65f)||hitCars(sample,.19f,1.72f,-1))return false;
    }
    return true;
}
const Pedestrian* DriveGame::opponent() const{
    if(fight.target<0)return nullptr;
    for(const auto& p:people)if(p.lane==fight.target)return &p;
    return nullptr;
}

void DriveGame::beginStrike(bool kick){
    if(drivingNow()||interaction()||!hero.grounded||startJump>0||race.active()||fight.recovery>0)return;
    if(fight.lock>0){
        if(fight.lock<.32f){fight.queued=kick?2:1;fight.buffer=.32f;}
        return;
    }
    const Motion action=kick?Motion::Kick:fight.combo>0&&fight.alternate?Motion::Cross:Motion::Jab;
    const auto cue=beat(action);
    if(fight.energy<cue.cost){fight.focus=1.7f;return;}
    waveTime=0;jumpBuffer=0;landTime=0;
    fight.lock=cue.duration;fight.focus=3.2f;fight.elapsed=0;
    fight.combo=cue.duration+.46f;fight.alternate=action==Motion::Jab;
    fight.connected=false;fight.energy-=cue.cost;fight.guard=0;
    fight.queued=0;fight.buffer=0;attack=action;
    // A narrow assist corrects small heading errors without snapping to a
    // person behind the player or to someone on the other side of a wall.
    const V face=dir(hero.yaw);
    float best=3.8f;
    int target=-1;
    for(const auto& p:people){
        V d=(p.p-hero.p).xy();
        const float dot=face.dot(d.unit());
        if(p.fallen()||d.len2()>sq(2.35f)||dot<.32f||!clearPath(hero.p,p.p))continue;
        const float score=d.length()+(1-dot)*1.3f-(fight.target==p.lane?.28f:0);
        if(score<best){best=score;target=p.lane;}
    }
    fight.target=target;
    sound(Sfx::Swing,kick?.63f:.48f,kick?.74f:action==Motion::Jab?1.17f:1.f);
}

void DriveGame::heroContact(){
    const auto cue=beat(attack);
    const V f=dir(hero.yaw);
    float best=cue.range+.01f;
    Pedestrian* contact=nullptr;
    for(auto& p:people){
        const V d=(p.p-hero.p).xy();
        const float range=d.length();
        if(p.fallen()||range>cue.range||f.dot(d.unit())<.68f||
           !clearPath(hero.p,p.p))continue;
        float score=range-(p.lane==fight.target?.34f:0);
        if(score<best){best=score;contact=&p;}
    }
    if(!contact)return;
    auto& p=*contact;
    const V d=(p.p-hero.p).xy().unit();
    const bool blocked=p.guard>.87f&&p.hurt<=0&&p.windup>.4f&&p.windup<.63f&&attack!=Motion::Kick;
    const float strength=blocked?.16f:1.f;
    fight.flash=.24f;fight.target=p.lane;fight.covered=blocked;
    const float pan=clamp(d.dot(dir(camera.yaw).right()),-.76f,.76f);
    sound(blocked?Sfx::Block:attack==Motion::Kick?Sfx::Kick:Sfx::Punch,.84f,.9f+.16f*randomUnit(),pan);
    p.greet=0;p.scare=0;p.duel=8.25f;p.hurt=blocked?.09f:.26f+cue.damage*.4f;
    p.balance=std::max(0.f,p.balance-cue.damage*strength);
    p.velocity=d*(cue.damage*6.35f*strength);
    if(!blocked){
        p.windup=0;p.cooldown=.66f;
        p.yaw=(-d).angle();
    }
    if(p.balance<=0){
        p.down=2.74f;p.vertical=1.57f;p.duel=0;p.scare=4.93f;
        p.velocity=d*3.85f;p.spin=(randomUnit()-.5f)*3.2f;
        fight.focus=1.14f;
        sound(Sfx::Tumble,.41f,.83f,pan);
    }
    for(auto& observer:people)if(observer.lane!=p.lane&&observer.duel==0&&distance2(observer.p,p.p)<sq(4.5f))
        observer.scare=1.1f;
    carBounce=blocked?.016f:.029f;
}

void DriveGame::counter(Pedestrian& p){
    V line=hero.p-p.p;
    if(!hero.grounded||fight.recovery>0||!fight.active()||drivingNow()||interaction())return;
    sound(Sfx::Swing,.42f,1.1f);
    if(line.len2()>sq(1.39f)||!clearPath(p.p,hero.p))return;
    const V direction=line.xy().unit();
    const bool blocked=fight.guard>.5f&&dir(hero.yaw).dot(direction)<-.28f&&fight.energy>.07f;
    sound(blocked?Sfx::Block:Sfx::Punch,.78f,.86f,direction.dot(dir(camera.yaw).right())*-.66f);
    fight.hit=blocked?.095f:.4f;fight.covered=blocked;fight.focus=3.14f;
    if(blocked){
        fight.energy=std::max(0.f,fight.energy-.1f);carBounce=.019f;
        hero.velocity+=direction*.82f;return;
    }
    waveTime=0;jumpBuffer=0;fight.guard=0;fight.buffer=0;fight.queued=0;
    fight.balance=std::max(0.f,fight.balance-.27f);
    attack=fight.balance>0?Motion::Recoil:Motion::Recover;
    fight.elapsed=0;fight.connected=true;fight.lock=fight.balance>0?14/30.f:2.f;
    fight.recovery=fight.lock;hero.velocity=direction*3.34f;
    carBounce=.069f;
    if(fight.balance==0){p.duel=0;p.scare=2.63f;fight.target=-1;sound(Sfx::Tumble,.72f);}
}

void DriveGame::updateFight(float dt,const Input& in){
    auto decay=[dt](float& t){t=std::max(0.f,t-dt);};
    decay(fight.focus);decay(fight.combo);decay(fight.flash);decay(fight.hit);decay(fight.buffer);
    decay(fight.recovery);
    if(fight.lock>0){
        fight.elapsed+=dt;
        const auto cue=beat(attack);
        const auto* target=opponent();
        if(!fight.connected&&target&&!target->fallen()&&fight.elapsed<cue.contact)
            hero.yaw=turn(hero.yaw,(target->p-hero.p).angle(),follow(19,dt));
        if(!fight.connected&&cue.contact>0&&fight.elapsed>=cue.contact){
            fight.connected=true;heroContact();
        }
        decay(fight.lock);
        if(fight.lock==0){
            if(attack==Motion::Recover){fight.balance=.64f;fight.energy=.63f;}
            attack=Motion::Idle;
            if(fight.queued&&fight.buffer>0)beginStrike(fight.queued==2);
        }
    }
    const bool protect=hero.grounded&&in.focus&&!race.active()&&fight.lock==0&&startJump<=0;
    if(protect){fight.focus=1.2f;waveTime=0;}
    fight.guard=approach(fight.guard,protect?1.f:0.f,dt*7);
    if(fight.lock<=0)fight.energy=approach(fight.energy,1.f,dt*(protect?.12f:.29f));
    if(!fight.active()){
        fight.balance=approach(fight.balance,1.f,dt*.18f);
        const auto* target=opponent();
        if(!target||target->duel<=0)fight.target=-1;
        else fight.focus=.4f;
    }
}
}
