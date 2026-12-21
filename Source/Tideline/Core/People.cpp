#include "People.h"
#include "DriveGame.h"

namespace td {
namespace {
unsigned scramble(unsigned x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
}
}

bool DriveGame::loadWalks(Reader input){
    std::vector<Walkway> paths;
    if(!input.tag("TDW1"))return false;
    const int countPaths=input.count(8000);
    if(!countPaths)return false;
    paths.reserve(countPaths);
    for(int i=0;i<countPaths;++i){
        Walkway lane;
        const int n=input.count(100);
        if(!input.ok||n<2)return false;
        for(int k=0;k<n;++k){
            const V p=input.vec();
            if(!input.ok||p.len2()>sq(8000.f))return false;
            lane.path.add(p);
        }
        lane.radius=.5f*lane.path.length();
        if(lane.radius<4||lane.radius>75)return false;
        lane.center=lane.path.at(lane.radius);
        paths.push_back(std::move(lane));
    }
    if(!input.done())return false;
    walkways.swap(paths);people.clear();refresh=0;
    if(live())refreshPeople();
    return true;
}

namespace {
struct Stroll {
    V point;
    float yaw,speed,phase,walk;
    Stroll(const Walkway& lane,unsigned style,float time,float size){
        const float length=lane.path.length();
        speed=1.04f+.046f*float((style>>24)%10);
        const float pause=.9f+.12f*((style>>12)%13),duration=length/speed+pause;
        float t=std::fmod(time+duration*float(style&4095u)/2048.f,duration*2);
        const bool back=t>=duration;
        if(back)t-=duration;
        float metre=std::min(t*speed,length);
        if(back)metre=length-metre;
        const Pose pose=lane.path.along(metre,1.34f);
        const float idle=t-(duration-pause);
        point=pose.p;
        yaw=pose.yaw+(back?pi:0)+pi*smooth((idle-.08f)/std::max(.42f,pause-.21f));
        walk=smooth(std::min(t,-idle)*3.5f);
        phase=std::fmod(t*speed/(1.19f*size),1.f);
    }
};
float decay(float& v,float dt){return v=std::max(0.f,v-dt);}
}

void DriveGame::refreshPeople(){
    refresh=.26f;
    const V here=center();
    if(page==Page::Title||gp.active()||!profile.cfg.traffic||walkways.empty()){people.clear();return;}
    std::erase_if(people,[&](const Pedestrian& person){return distance2(person.p,here)>sq(147);});
    for(int lane=0;lane<int(walkways.size());++lane){
        const auto& path=walkways[lane];
        if(distance2(path.center,here)>sq(130+path.radius))continue;
        unsigned seed=scramble(lane+173);
        if(std::any_of(people.begin(),people.end(),[lane](const auto& p){return p.lane==lane;}))continue;
        Pedestrian p;
        p.lane=lane;p.style=seed;p.size=.928f+.011f*((seed>>16)%12u);
        p.time=simTime;
        for(int attempt=0;attempt<4;++attempt,p.time+=3.4f){
            Stroll at(path,seed,p.time,p.size);
            p.p=at.point;
            if(distance2(p.p,here)>sq(129))break;
            if(distance2(p.p,here)<sq(1.2f)||hitCars(p.p,.35f,1.84f,-1))continue;
            if(showNora()&&!nora.seated&&distance2(p.p,nora.actor.p)<sq(.85f))continue;
            if(std::any_of(people.begin(),people.end(),[&](const auto& a){return distance2(p.p,a.p)<.9f;}))continue;
            p.yaw=at.yaw;p.phase=at.phase;p.pace=at.walk;p.floorZ=p.p.z;
            people.push_back(p);
            break;
        }
    }
}

void DriveGame::greet(){
    if(showNora())nora.wave=2.8f;
    for(auto& p:people){
        if(distance2(p.p,hero.p)>sq(13.f)||p.duel>0||p.down>0||p.scare>0)continue;
        if(world.cameraTrace(p.p+up(1.47f),hero.p+up(1.47f))>.98f)
            p.greet=2.7f+.04f*float(p.style%12);
    }
}

void DriveGame::movePeople(float dt){
    const V here=center();
    const bool drivingCar=drivingNow()&&!flying();
    const V vehicle=drivingCar?dir(car().yaw)*car().speed+dir(car().yaw).right()*car().slip:V{};
    const float speed=vehicle.length();
    const V forward=vehicle.unit();
    for(auto& p:people){
        const V away=(p.p-here).xy();
        const float d=away.length();
        decay(p.scare,dt);decay(p.greet,dt);decay(p.cooldown,dt);decay(p.hurt,dt);
        decay(p.down,dt);decay(p.unsteady,dt);
        // A short flinch is part of a bout. A knockdown, leaving the area
        // or walking away ends it without another counter or a pursuit.
        const bool leavingBout=d>2.1f&&hero.velocity.xy().dot(away)<-.85f*d;
        if(p.duel>0&&(drivingNow()||d>4.5f||leavingBout||interaction()||attack==Motion::Recover)){
            p.duel=0;p.windup=0;p.scare=1.4f;
        }
        const bool down=p.down>0;
        const bool hurt=p.hurt>0;
        const bool face=decay(p.duel,dt)>0&&!down;
        // A short cue on the shoulders precedes a single, interruptible counter.
        if(p.windup>0&&face){
            const float before=p.windup;
            decay(p.windup,dt);
            if(before>.255f&&p.windup<=.255f)counter(p);
        } else p.windup=0;
        if(face&&!hurt&&p.cooldown==0&&d<1.42f&&p.windup<=0&&fight.target==p.lane){
            p.windup=.82f;p.cooldown=1.65f+.1f*(p.style%6);
        }
        if(!down&&!hurt&&p.duel<=0)p.balance=approach(p.balance,1.f,.24f*dt);
        V avoid;
        if(drivingCar&&d<19&&speed>3&&std::abs(here.z-p.p.z)<1.64f&&!down){
            const float along=away.dot(forward),across=away.dot(forward.right());
            if(along>2.f&&along<speed*.76f+3.5f&&std::abs(across)<2.8f){
                avoid=forward.right()*signum(across);
                p.scare=1.27f;
            }
        }
        const bool greeting=p.greet>0&&!face&&!down&&!hurt&&p.scare==0;
        const bool fleeing=p.scare>0&&!face&&!down;
        if(!face&&!greeting&&!down&&!hurt&&p.unsteady<=0)p.time+=dt*(fleeing?1.45f:1.f);
        Stroll at(walkways[p.lane],p.style,p.time,p.size);
        const V toPath=(at.point-p.p).xy();
        const float walking=at.speed*(fleeing?2.3f:1.f);
        V wish=toPath.unit()*std::min(toPath.length()/dt,walking+.47f);
        float yaw=at.yaw;
        if(toPath.len2()>1)yaw=toPath.angle();
        if(fleeing){
            wish=(avoid.len2()>0?avoid:away.unit())*3.21f;
            yaw=wish.angle();
        }else if(face||greeting){
            wish=face&&p.windup==0?away.unit()*clamp((1.03f-d)*3,-1.84f,1.16f):V{};
            yaw=(-away).angle();
        }else if(!drivingCar&&d<2.8f&&std::abs(here.z-p.p.z)<1.2f){
            const V side=dir(at.yaw).right();
            const float sideStep=signum(away.dot(side))*.65f*smooth((2.8f-d)*.66f);
            wish+=side*sideStep;
        }
        if(!down&&!hurt){
            if(showNora()&&nora.seatBlend==0&&distance2(p.p,nora.actor.p)<sq(1.65f)){
                const V offset=(p.p-nora.actor.p).xy();
                const V side=dir(at.yaw).right();
                const float gap=offset.length();
                if(!face&&!greeting)wish+=side*(signum(offset.dot(side))*.95f*smooth(1.65f-gap));
                if(gap<.65f)wish+=offset.unit()*std::min(3.2f,(.65f-gap)/dt);
            }
            for(const auto& other:people){
                if(&other==&p||distance2(other.p,p.p)>sq(.94f))continue;
                V offset=(p.p-other.p).xy();
                wish+=offset.unit()*(.94f-offset.length())*2.9f;
            }
            // Slide around stationary cars. Keep the same pedestrian visible
            // when a path is temporarily blocked, even when traffic stops.
            if(d<40&&!face){
                const Contact carBody=hitCars(p.p+wish*.42f,.4f,1.73f,-1);
                if(carBody){
                    const V side=carBody.normal.right();
                    wish+=side*(1.26f*signum(side.dot(wish)))+carBody.normal*.9f;
                }
            }
            p.yaw=turn(p.yaw,yaw,follow(face?14:9,dt));
        }else wish={};
        if(!drivingCar&&!down&&d<.67f&&std::abs(here.z-p.p.z)<1.4f)
            wish+=away.unit()*std::min(3.6f,(.67f-d)/dt);
        p.yaw=wrap(p.yaw+p.spin*dt);
        p.spin*=std::exp(-dt*3.65f);
        const V old=p.p;
        V next=p.p+(wish+p.velocity)*dt;
        next.z=p.floorZ;
        p.velocity*=std::exp(-dt*(p.vertical!=0?1.14f:4.85f));
        if(p.velocity.len2()<.0004f)p.velocity={};
        if(d<47||toPath.len2()>.032f||down){
            for(int k=0;k<3;++k){
                Contact wall=world.obstacle(next,.319f,down?.76f:1.83f,.32f);
                const auto door=hitDoors(next,.32f,1.81f);
                if(door.depth>wall.depth)wall=door;
                const auto carBody=hitCars(next,.316f,1.83f,driving);
                if(carBody.depth>wall.depth)wall=carBody;
                if(!wall)break;
                next+=wall.normal*std::min(.29f,wall.depth+.001f);
                p.velocity-=wall.normal*(1.24f*std::min(0.f,p.velocity.dot(wall.normal)));
            }
        }
        const float z=world.floor(next+up(.335f));
        if(z>.2f&&std::abs(z-p.floorZ)<.55f){
            p.p.x=next.x;p.p.y=next.y;p.floorZ=z;
        }else{
            p.velocity*=-.18f;p.scare=0;
        }
        if(p.vertical!=0||p.p.z>p.floorZ+.07f){
            p.vertical-=dt*14.8f;p.p.z+=dt*p.vertical;
            if(p.p.z<=p.floorZ){
                if(p.vertical<-2.8f&&d<16)
                    sound(Sfx::Tumble,.68f*sat(1-d/22),.86f+float(p.style%10)*.025f,clamp(away.unit().dot(dir(camera.yaw).right()),-.75f,.75f));
                p.vertical=p.vertical<-3.7f?-p.vertical*.19f:0;
                p.p.z=p.floorZ;
            }
        }else p.p.z=p.floorZ;
        const float moved=(p.p-old).xy().length();
        p.phase=std::fmod(p.phase+moved/((fleeing?1.74f:1.19f)*p.size),1.f);
        p.pace=mix(p.pace,down||hurt?0.f:sat(moved/(dt*1.21f)),follow(13,dt));
        p.guard=approach(p.guard,face?1.f:0.f,dt*6);
        p.punch=p.windup>0?smooth((.5f-p.windup)/.245f)*smooth(p.windup/.255f):0;
        p.flinch=mix(p.flinch,sat(p.hurt*3.3f),follow(20,dt));
        p.fall=approach(p.fall,down&&p.down>.76f?1.f:0.f,dt*(p.down>.76f?3.37f:1.47f));
        p.wave=approach(p.wave,greeting&&p.greet<2.38f?1.f:0.f,dt*4.3f);
        p.run=approach(p.run,fleeing?1.f:0.f,dt*4.8f);
        p.phone=approach(p.phone,!face&&!fleeing&&!down&&!greeting&&p.style%5==1?1.f:0.f,dt*3.f);
        const float glance=d<5.8f?clamp(wrap((-away).angle()-p.yaw),-.66f,.66f):0;
        p.look=mix(p.look,glance,follow(5,dt));
    }
}

void DriveGame::updatePeople(float dt){
    if(!profile.cfg.traffic||walkways.empty()){people.clear();refresh=0;return;}
    refresh-=dt;
    if(refresh<=0)refreshPeople();
    walkClock+=dt;
    if(walkClock>=1.f/30){
        movePeople(walkClock);walkClock=0;
    }
    if(drivingNow()&&!interaction())pedestrianContacts(dt);
}

// The car can cross more than a pedestrian's diameter between AI updates.
// Resolve this contact on every vehicle substep against the oriented body.
void DriveGame::pedestrianContacts(float dt){
    auto& c=car();
    const V f=dir(c.yaw),s=f.right();
    const float length=c.spec().halfLength()*c.scale,width=c.spec().halfWidth*c.scale;
    for(auto& p:people){
        const V offset=p.p-c.p;
        if(offset.len2()>sq(4.2f)||offset.z>c.spec().height*c.scale-.05f||
           offset.z<-(p.fall>.64f?.5f:1.67f*p.size))continue;
        const float along=offset.dot(f),across=offset.dot(s);
        const float x=along-clamp(along,-length,length),y=across-clamp(across,-width,width);
        if(x*x+y*y>=sq(.315f))continue;
        V normal=f*x+s*y;
        float depth=.315f-normal.length();
        if(normal.len2()<.00001f){
            const float a=length-std::abs(along),b=width-std::abs(across);
            normal=a<b?f*signum(along):s*signum(across);
            depth+=std::min(a,b);
        }else normal=normal.unit();
        const V velocity=f*c.speed+s*c.slip;
        const float closing=(velocity-p.velocity).dot(normal);
        if(!p.fallen()&&p.unsteady<=0&&closing>.8f){
            const float severity=sat(closing/13.f),side=signum(across);
            p.unsteady=1.02f;p.duel=0;p.greet=0;p.windup=0;
            p.hurt=.31f;p.scare=2.3f;
            p.velocity=normal*clamp(closing*.62f,.88f,8.8f)+s*(side*severity*3.25f);
            p.spin=side*severity*4.3f;
            if(closing>3.4f){
                p.down=2.15f+severity*.96f;p.vertical=1.62f+3.24f*severity;
                p.scare=p.down+2.5f;
                p.yaw=(-p.velocity).angle();
            }
            const float reaction=std::min(1.5f,closing*(c.spec().tallRoof()?.034f:.049f));
            c.speed-=normal.dot(f)*reaction;c.slip-=normal.dot(s)*reaction;
            motor.turnRate+=clamp(offset.cross2(-normal)*reaction*.1f,-.28f,.28f);
            motor.impact=std::max(motor.impact,severity*.48f);
            sound(Sfx::Bump,.35f+.63f*severity,1.17f-.29f*severity,clamp(across*.63f,-.78f,.78f));
            if(job.active()&&closing>2.2f)job.clean=false;
        }
        if(p.fallen()&&p.fall>.44f)continue;
        V next=p.p+normal*std::min(depth+.002f,.06f+dt*std::abs(closing));
        next.z=p.floorZ;
        const float floor=world.floor(next+up(.34f));
        if(floor>.15f&&std::abs(floor-p.floorZ)<.51f&&!world.obstacle(next,.29f,1.74f,.32f)){
            p.p.x=next.x;p.p.y=next.y;p.floorZ=floor;
        }else if(!p.fallen()){
            c.p-=normal*std::min(.12f,depth);
            c.speed-=std::max(0.f,closing)*normal.dot(f);
            c.slip-=std::max(0.f,closing)*normal.dot(s);
        }
    }
}
}
