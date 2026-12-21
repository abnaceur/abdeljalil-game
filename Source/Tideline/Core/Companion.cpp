#include "Presentation.h"

namespace td {
namespace {
constexpr float radius=.215f,height=.94f;
constexpr float strideLength=.405f,runSpeed=5.75f;
}

void DriveGame::setCompanion(bool enabled){
    if(profile.cfg.showCompanion==enabled)return;
    profile.cfg.showCompanion=enabled;
    dirty=true;
    resetCompanion();
    sound(Sfx::Select,.75f,enabled?1.12f:.91f);
}

bool DriveGame::companionGround(V& p,float margin) const {
    const float z=world.walkingFloor(p);
    if(z<.15f||std::abs(z-p.z)>walkStep+stairAllowance)return false;
    p.z=z;
    const float r=radius+margin;
    return !world.walkingObstacle(p,r,height)&&!hitDoors(p,r,height)&&!hitCars(p,r,height,-1);
}

bool DriveGame::companionPath(V from,V to,float margin) const {
    // Sweep the whole footprint. A camera ray can pass above a kerb or
    // cross a car, and does not check that there is ground beneath the path.
    const float length=distance(from,to);
    if(length>13.f)return false;
    const int steps=1+int(length/(margin>0?.075f:.185f));
    float z=from.z;
    for(int i=1;i<=steps;++i){
        V p=mix(from,to,float(i)/steps);
        p.z=z;
        if(!companionGround(p,margin))return false;
        z=p.z;
    }
    return std::abs(z-to.z)<walkStep+stairAllowance;
}

void DriveGame::resetCompanion(){
    nora={};
    if(ride()>=0)cars[ride()].passengerDoor=false;
    if(!profile.cfg.showCompanion||gp.active())return;
    if(drivingNow()||interaction()){
        nora.visible=true;
        if(interaction()){
            passengerDoor(false);
            nora.actor.p=nora.door.p;nora.actor.yaw=nora.door.yaw;
            if(!leaving){
                nora.trail.clear();nora.doorPath.clear();
            }
        }
        rideCompanion(0);
        return;
    }
    // Place her beside the player, trying the opposite shoulder and then
    // single file in narrow aisles. Never spawn on the other side of a wall.
    const V f=dir(hero.yaw);
    V anchor=hero.p;
    anchor.z=world.walkingFloor(anchor);
    if(anchor.z<.15f)return;
    const bool title=page==Page::Title;
    for(float size:{1.f,.77f,.56f}){
        for(V off:{V(title?.44f:-.58f,.81f),V(-.54f,-.86f),V(-1.05f,0),V(.04f,1.09f),
                   V(.04f,-1.09f),V(.67f,.78f),V(.67f,-.78f),V(1.07f,0)}){
            V p=anchor+(f*off.x+f.right()*off.y)*size;
            if(!companionGround(p)||!companionPath(anchor,p))continue;
            if(std::any_of(people.begin(),people.end(),[p](const auto& a){return distance2(p,a.p)<sq(.57f);}))continue;
            nora.actor.p=p;nora.actor.yaw=hero.yaw;nora.visible=true;
            nora.trail.push_back(anchor);
            return;
        }
    }
}

void DriveGame::companionStep(V point,float dt,bool boarding){
    auto& a=nora.actor;
    const V delta=(point-a.p).xy();
    const float gap=delta.length();
    const float speed=a.velocity.xy().length();
    const float pace=boarding?(nora.doorPath.size()>1?4.25f:std::min(4.25f,gap*12.f)):std::min(runSpeed,gap*7.2f);
    const float move=std::min(gap,approach(speed,pace,dt*15.f)*dt);
    V step=delta.unit()*move;
    if(!boarding){
        const V away=(a.p-hero.p).xy();
        const float spacing=away.length();
        if(spacing<.72f&&std::abs(a.p.z-hero.p.z)<1.5f){
            const V out=spacing>.001f?away/spacing:dir(hero.yaw).right();
            // A sideways step on a U-turn also counts towards her speed.
            const float closing=std::max(0.f,-step.dot(out));
            step+=out*(closing+std::min(4.9f*dt,.72f-spacing));
            step+=out.right()*signum(out.cross2(delta))*closing;
            if(step.len2()>sq(runSpeed*dt))step=step.unit()*(runSpeed*dt);
        }
    }
    // On Yas a 180 Hz first step can be smaller than one float at the
    // current world coordinate. Retain the sub-millimetre displacement and
    // integrate speed from the requested step when it has a clear path.
    V next=a.p+(step+nora.stepRemainder);
    if(!companionGround(next)){
        nora.stepRemainder={};
        // Slide parallel to the obstruction. The next update can pick up
        // a different point along the player's recent path.
        next=a.p+V(step.x,0);
        if(!companionGround(next)){
            next=a.p+V(0,step.y);
            if(!companionGround(next))next=a.p;
        }
        step=(next-a.p).xy();
    }else nora.stepRemainder+=step-(next-a.p).xy();
    const V moved=step+up(next.z-a.p.z);
    a.velocity=dt>0?moved/dt:V{};
    a.p=next;
    const float travel=moved.xy().length(),actual=a.velocity.xy().length();
    const bool walking=actual>.085f;
    if(walking){
        a.yaw=turn(a.yaw,moved.angle(),follow(14,dt));
        const bool running=actual>(a.motion==Motion::Run?1.62f:1.87f);
        const float stride=running?1.12f:strideLength;
        nora.stride=std::fmod(nora.stride+std::min(travel/stride,dt*(running?3.6f:2.55f)),1.f);
        a.animate(running?Motion::Run:Motion::Walk,nora.stride*(running?2.f/3.f:1.f),dt);
        nora.wave=0;
    }else{
        const float facing=boarding?nora.door.yaw:nora.wave>0?hero.yaw:(hero.p-a.p).angle();
        a.yaw=turn(a.yaw,facing,follow(4,dt));
        if(nora.wave>0)a.animate(Motion::Wave,2.8f-nora.wave,dt);
        else a.animate(Motion::Idle,std::fmod(worldClock+.91f,4.f),dt);
        nora.wave=std::max(0.f,nora.wave-dt);
    }
}

// Plan the short walk around the parked car before opening the second door.
// On exit, reverse the same clear path so she rejoins the driver's side.
void DriveGame::passengerDoor(bool boarding){
    const int id=ride();
    auto& c=cars[id];
    auto& waypoints=nora.doorPath;
    waypoints.clear();nora.trail.clear();nora.stalled=0;
    const V from=boarding?nora.actor.p:entryTo.p;
    Pose door;
    c.passengerDoor=exitSpot(c,id,door,1);
    if(!c.passengerDoor)door=entryTo;
    if(distance2(door.p,entryTo.p)<sq(.65f)){
        for(float d:{-.83f,.86f,-1.32f,1.51f}){
            V point=door.p+dir(c.yaw)*d;
            if(companionGround(point)&&companionPath(door.p,point)){door.p=point;break;}
        }
    }
    float best=1e8f;
    auto route=[&](std::vector<V> path){
        V p=from;
        float length=0;
        for(V& q:path){
            // Allow for the difference between the sampled path and the
            // actual footsteps at a tight corner, in either direction.
            if(!companionGround(q)||!companionPath(p,q,.026f))return;
            length+=distance(p,q);p=q;
        }
        if(length>=best)return;
        best=length;waypoints=std::move(path);
    };
    route({door.p});
    if(waypoints.empty()){
        for(float gap:{.46f,.32f,.68f})for(float end:{-1.f,1.f}){
            const float x=(c.spec().halfLength()+gap)*end,y=c.spec().halfWidth+gap;
            const V left=c.local(x,-y),right=c.local(x,y);
            route({left,door.p});route({right,door.p});
            route({left,right,door.p});
        }
    }
    // In a tight parking row the passenger side can be reachable only from
    // a different aisle. Use the same clear door, one step behind the driver.
    if(waypoints.empty()||best>10.5f){
        for(float x:{-.86f,.86f,-1.38f,1.38f,0.f}){
            V alternate=entryTo.p+dir(c.yaw)*x;
            if(!companionGround(alternate)||!companionPath(entryTo.p,alternate))continue;
            const float previous=best;
            route({alternate});
            if(best==previous&&boarding)route({entryFrom.p,alternate});
            if(best<previous){
                door.p=alternate;
                c.passengerDoor=false;
                break;
            }
        }
    }
    nora.door={door.p,wrap(c.yaw-(c.passengerDoor?1.f:c.openSide)*pi*.5f)};
    if(!boarding){
        if(!waypoints.empty())waypoints.pop_back();
        std::reverse(waypoints.begin(),waypoints.end());
        nora.trail.push_back(entryTo.p);
    }
}

void DriveGame::rideCompanion(float dt){
    auto& a=nora.actor;
    const auto& c=cars[ride()];
    const float t=entryPhase;
    const float progress=leaving?1-sat((t-.105f)/.58f):drivingNow()?1.f:sat((t-.38f)/.46f);
    if(progress<=0){
        nora.seatBlend=0;
        nora.seated=false;
        if(a.motion==Motion::Drive){
            a.motion=a.previous=Motion::Idle;a.clip=a.lastClip=0;a.blend=1;
            a.p=nora.door.p;a.yaw=nora.door.yaw;
        }
        auto& route=nora.doorPath;
        while(!route.empty()&&distance2(a.p,route.front())<sq(.025f))route.erase(route.begin());
        if(!route.empty()){
            companionStep(route.front(),dt,true);
            if(!leaving)nora.stalled+=dt;
        }else{
            if(!leaving){a.p=nora.door.p;a.yaw=nora.door.yaw;}
            a.velocity={};a.animate(Motion::Idle,0,dt);
        }
        return;
    }
    nora.stepRemainder={};
    nora.seatBlend=smooth(progress);
    nora.seated=progress>=.98f;
    const V seat=NoraDraw::seat(c);
    a.p=mix(nora.door.p,seat,nora.seatBlend);
    // Lift over the sill, then settle into the seat. The seated transform
    // includes suspension travel, bank, pitch and the vehicle's actual scale.
    a.p.z+=.145f*std::sin(pi*progress);
    a.yaw=turn(nora.door.yaw,c.yaw,nora.seatBlend);
    a.velocity={};
    a.motion=Motion::Drive;a.clip=std::fmod(worldClock,4.f);
    a.previous=Motion::Idle;a.lastClip=0;a.blend=sat(progress*1.38f);
    if(!interaction()){nora.trail.clear();nora.doorPath.clear();nora.stalled=0;}
}

// A sharp turn or a jump over a bench can leave a gap in the grounded trail.
// Try walking around either end, including a step back from a tight corner.
void DriveGame::detourCompanion(){
    const V start=nora.actor.p;
    if(!nora.doorPath.empty()||std::abs(hero.p.z-start.z)>.55f)return;
    const V forward=(hero.p-start).xy().unit();
    auto around=[&](V shift){
        V p=start+shift,q=hero.p+shift;
        if(!companionGround(p)||!companionPath(start,p))return false;
        // Commit to the first corner. Choosing the furthest visible trail
        // point again immediately can send her back into the same rail.
        if(companionPath(p,hero.p,.015f))nora.doorPath={p};
        else if(companionGround(q)&&companionPath(p,q,.015f)&&
                companionPath(q,hero.p))nora.doorPath={p,q};
        else return false;
        nora.trail={hero.p};
        return true;
    };
    for(float width:{.52f,.95f,1.6f,2.5f,3.6f}){
        const V side=forward.right()*width,back=forward*(-.68f*width);
        if(around(side)||around(-side)||around(side+back)||around(back-side))return;
    }
}

void DriveGame::updateCompanion(float dt){
    if(!profile.cfg.showCompanion)return;
    if(!nora.visible){resetCompanion();return;}
    auto& a=nora.actor;
    a.blink=1-sat(std::abs(std::remainder(worldClock+1.44f,3.15f))/.085f);
    if(ride()>=0){rideCompanion(dt);return;}
    // Wait on solid ground during a fall. If the player lands in a space
    // too small for two, keep Nora at her last safe spot until it opens.
    if(hero.grounded&&(distance2(a.p,hero.p)>sq(11)||nora.stalled>1.25f)){
        const ActorState previous=a;
        resetCompanion();
        if(!nora.visible){nora.actor=previous;nora.visible=true;}
        return;
    }
    // Store only grounded samples. The companion follows the last reachable
    // part of this trail across turns, stairs and through narrow doors.
    auto& path=nora.trail;
    if(hero.grounded&&(path.empty()||distance2(hero.p,path.back())>sq(.16f))){
        path.push_back(hero.p);
        if(path.size()>72)path.erase(path.begin());
    }
    const V f=dir(hero.yaw);
    V anchor=hero.p;
    if(!hero.grounded)anchor.z=world.walkingFloor(anchor);
    V target=anchor-f*.58f+f.right()*.81f;
    const bool together=std::abs(anchor.z-a.p.z)<1.5f&&companionGround(target)&&
                        companionPath(anchor,target)&&companionPath(a.p,target);
    // Finish walking around the car after the driver regains control. Keep
    // both corners until reached so a grazing sight line cannot strand her
    // against the bumper when the player turns or moves away.
    auto& route=nora.doorPath;
    while(!route.empty()&&distance2(a.p,route.front())<sq(.042f))route.erase(route.begin());
    if(!route.empty()&&(!together||distance2(a.p,hero.p)>sq(1.85f))){
        target=route.front();
    }else if(!together){
        target=a.p;
        for(size_t i=path.size();i>0;--i){
            if(!companionPath(a.p,path[i-1]))continue;
            target=path[i-1];
            if(i>2)path.erase(path.begin(),path.begin()+i-2);
            break;
        }
        const V away=(a.p-target).xy();
        if(distance2(target,hero.p)<sq(.45f)){
            target+=away.unit()*std::min(.97f,away.length());
        }
    }else route.clear();
    if(distance2(target,a.p)<sq(.035f))target=a.p;
    companionStep(target,dt,false);
    if(hero.grounded&&distance2(hero.p,a.p)>sq(1.9f)&&a.velocity.xy().len2()<sq(.19f)){
        // Probe once per obstruction, even at a variable frame rate.
        const float before=nora.stalled;
        nora.stalled+=dt;
        if(before<.15f&&nora.stalled>=.15f)detourCompanion();
    }else nora.stalled=0;
}
}
