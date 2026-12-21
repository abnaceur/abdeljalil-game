#include "DriveGame.h"

namespace td {
namespace {
float inertia(const Car& c){
    return c.tonnes()*(sq(c.spec().halfLength())+sq(c.spec().halfWidth))*sq(c.scale)/3.f;
}
V carVelocity(const Car& c){
    const auto f=dir(c.yaw);
    return f*c.speed+f.right()*c.slip;
}
Sfx material(const Contact& hit){
    if(hit.vehicle>=0)return Sfx::Panel;
    switch(hit.group){
        case 11:case 12:return Sfx::Wood; // Planted trees and street furniture
        case 9:case 13:case 14:case 16:case 21:return Sfx::Rail;
        default:return Sfx::Concrete;
    }
}
}

void DriveGame::crash(const Contact& hit,V point,float speed){
    auto& c=car();
    if(job.active()&&speed>2.2f)job.clean=false;
    if(impactCooldown>0||speed<1.23f)return;
    const float amount=sat(speed/14);
    const V arm=point-c.p;
    const V f=dir(c.yaw);
    const float pan=clamp(arm.dot(dir(camera.yaw).right())*.59f,-.81f,.81f);
    motor.impact=std::max(motor.impact,amount);
    motor.springRate=clamp(motor.springRate-.47f*amount,-.9f,.9f);
    motor.pitchRate-=clamp(arm.dot(f)*.41f,-.92f,.92f)*amount;
    motor.rollRate+=clamp(arm.dot(f.right())*.78f,-.85f,.85f)*amount;
    impactCooldown=.15f+.2f*amount;
    const auto surface=material(hit);
    sound(surface,.24f+.69f*amount,1.16f-.36f*amount+.13f*randomUnit(),pan);
    if(speed>3.3f)sound(Sfx::Crash,.16f+.41f*amount,.81f+.23f*randomUnit(),pan*.48f);
    if(speed>6){
        sound(Sfx::Rattle,.46f*amount,.86f+.28f*randomUnit(),-pan*.52f);
        const int count=6+int(amount*14);
        for(int i=0;i<count;++i){
            V v=hit.normal*(.85f+2.28f*randomUnit())+dir(randomUnit()*tau)*randomUnit()*4.6f+up(randomUnit()*4.52f);
            const float life=.24f+.27f*randomUnit();
            bool spark=(surface==Sfx::Rail||surface==Sfx::Panel||surface==Sfx::Concrete)&&i%4;
            particles.push_back({point+up(.23f+.48f*randomUnit()),v,life,life,spark?.045f:.126f,spark});
        }
    }
}

void DriveGame::displace(int index,V velocity,float spin){
    Car& c=cars[index];
    if(index==driving){
        // A second car can follow through after the driver's first contact.
        motor.turnRate=clamp(spin,-2.45f,2.45f);
    }else{
        if(c.loose<=0&&std::find(looseCars.begin(),looseCars.end(),index)==looseCars.end())looseCars.push_back(index);
        c.loose=4.2f;
        // A displaced driver brakes to a halt where they actually land.
        // Never teleport the vehicle back onto its old traffic spline.
        c.path=-1;c.spin=clamp(spin,-3.45f,3.45f);
        c.stopping=true;
    }
    const auto f=dir(c.yaw);
    c.speed=clamp(velocity.dot(f),-38.f,65.f);
    c.slip=clamp(velocity.dot(f.right()),-26.f,26.f);
}

// Solve contacts at the bumper or flank. The angular term in the effective
// mass limits rotation in a glancing collision. Restitution is deliberately
// low for sheet metal. A small friction impulse resists sliding along walls.
void DriveGame::carContacts(int index,V& velocity,float dt){
    auto& body=cars[index];
    const bool player=index==driving;
    const auto& spec=body.spec();
    const float radius=spec.halfWidth*body.scale;
    const float probe=spec.shape<4?1.37f:spec.halfLength()-spec.halfWidth;
    float& omega=player?motor.turnRate:body.spin;
    for(int iteration=0;iteration<4;++iteration){
        Contact hit;
        V point;
        for(float x:{-probe,0.f,probe}){
            V foot=body.local(x,0);
            foot.z+=std::sin(body.pitch)*x*body.scale;
            const float height=spec.height*body.scale;
            auto test=[&](Contact contact){
                if(contact.depth>hit.depth){
                    hit=contact;
                    point=foot-contact.normal*radius;
                }
            };
            test(world.obstacle(foot,radius,height,.335f));
            test(hitDoors(foot,radius,height));
            test(hitCars(foot,radius,height,index));
        }
        if(!hit)break;
        const V n=hit.normal,t=n.right();
        Car* other=hit.vehicle>=0?&cars[hit.vehicle]:nullptr;
        const V a=(point-body.p).xy();
        const V b=other?(point-other->p).xy():V{};
        const float invA=1/body.tonnes(),invB=other?1/other->tonnes():0;
        const float rotA=1/inertia(body),rotB=other?1/inertia(*other):0;
        const float spinB=other?(hit.vehicle==driving?motor.turnRate:other->spin):0;
        const V otherV=other?carVelocity(*other):V{};
        const V delta=velocity+a.right()*omega-otherV-b.right()*spinB;
        const float closing=-delta.dot(n);
        const float slide=delta.dot(t);
        const bool push=other&&closing>.56f&&hit.vehicle!=entering&&!leaving;
        const float remove=std::min(.48f,hit.depth+.001f);
        const float portion=push?invA/(invA+invB):1;
        body.p+=n*(remove*portion);
        if(push)other->p-=n*(remove*(1-portion));
        if(player&&std::abs(slide)>2.75f&&closing>=-.4f&&material(hit)!=Sfx::Wood){
            motor.scrape=std::max(motor.scrape,sat(std::abs(slide)/15.f));
            motor.scrapeSide=clamp(a.dot(dir(camera.yaw).right())*.85f,-.82f,.82f);
            if(iteration==0&&randomUnit()<dt*35*motor.scrape){
                particles.push_back({point+up(.44f),n*1.84f+up(randomUnit()*2.2f)+t*(.19f*slide),.28f,.28f,.033f,true});
            }
        }
        if(closing<=0)continue;
        const float e=closing>2.3f?(push?.17f:.115f):0;
        auto eff=[&](V axis){
            return invA+sq(a.cross2(axis))*rotA+(push?invB+sq(b.cross2(axis))*rotB:0.f);
        };
        const float load=closing*(1+e)/eff(n);
        const float friction=push?.25f:material(hit)==Sfx::Rail?.17f:.32f;
        const V impulse=n*load-t*clamp(slide/eff(t),-load*friction,load*friction);
        velocity+=impulse*invA;
        omega=clamp(omega+a.cross2(impulse)*rotA,-2.96f,2.96f);
        if(push){
            displace(hit.vehicle,otherV-impulse*invB,spinB-b.cross2(impulse)*rotB);
            if(hit.vehicle==driving){
                Contact back=hit;back.vehicle=index;back.normal=-n;crash(back,point,closing);
            }
        }
        if(player)crash(hit,point,closing);
    }
}

void DriveGame::simulateLoose(float dt){
    // Displacements can propagate into a parked row. Only update members
    // present at the start of this step to avoid double-stepping that chain.
    const int count=int(looseCars.size());
    for(int k=0;k<count;++k){
        const int index=looseCars[k];
        Car& c=cars[index];
        if(index==ride()||c.loose<=0){c.loose=0;continue;}
        const V start=c.p;
        const float yaw=c.yaw;
        V velocity=carVelocity(c);
        c.yaw=wrap(c.yaw+c.spin*dt);
        c.spin*=std::exp(-dt*2.64f);
        V f=dir(c.yaw);
        float along=approach(velocity.dot(f),0,dt*6.78f);
        float across=approach(velocity.dot(f.right()),0,dt*9.f);
        velocity=f*along+f.right()*across;
        c.p+=velocity*dt;
        carContacts(index,velocity,dt);
        c.speed=velocity.dot(f);c.slip=velocity.dot(f.right());
        c.wheel=wrap(c.wheel+c.speed*dt/(c.spec().tyre*c.scale));
        c.steer=approach(c.steer,0,dt);
        float z=world.floor(c.p+up(.4f));
        if(z<.12f||std::abs(z-start.z)>.58f){
            c.p=start;c.yaw=yaw;c.speed=c.slip=c.spin=0;
        }
        settle(c);
        c.roll=clamp(c.spin*.042f,-.109f,.109f);
        c.loose-=dt;
        if(c.loose<=0||(std::abs(c.speed)+std::abs(c.slip)<.08f&&std::abs(c.spin)<.055f)){
            c.speed=c.slip=c.spin=c.loose=0;
            c.roll=0;c.stopping=false;
        }
    }
    std::erase_if(looseCars,[&](int index){return cars[index].loose<=0;});
}
}
