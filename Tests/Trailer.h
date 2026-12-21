#pragma once
#include "Checks.h"
#include "Showcase.h"
#include <vector>

namespace test {
// A scripted cinematic trailer. The live game moves Abdeljalil, the cars, the
// doors, traffic and sound. The reel only sends inputs and places the camera.
class Trailer {
public:
    enum Cut { Map,Gate,Galleria,Portrait,Walk,Board,Takeoff,Cruise,Landing,Drive,Arrive,
               LabWide,LabDesks,LabCrane,Auditorium,Finale,CutCount };
    struct Shot {Cut cut;int frames;const char* name;const char* title;const char* subtitle;int blend;};
    static constexpr Shot shots[]={
        {Map,      300,"map",       "TIDELINE","Abu Dhabi Waterfront",24},
        {Gate,     210,"gate",      "The Gate Towers","Al Reem Island",0},
        {Galleria, 240,"galleria",  "The Galleria","Al Maryah Island",18},
        {Portrait, 240,"abdeljalil","Abdeljalil","",18},
        {Walk,     150,"walk",      "","",12},
        {Board,    120,"board",     "","",0},
        {Takeoff,  210,"takeoff",   "Falak Aero","Lift fans engaged",0},
        {Cruise,   150,"cruise",    "","",15},
        {Landing,  480,"landing",   "","",15},
        {Drive,    600,"drive",     "Mina Zayed","Destination: 42 Abu Dhabi",12},
        {Arrive,   600,"arrive",    "42 Abu Dhabi","",12},
        {LabWide,  120,"lab",       "The Labs","",18},
        {LabDesks, 120,"desks",     "","",18},
        {LabCrane, 120,"crane",     "","",18},
        {Auditorium,180,"auditorium","The Auditorium","",18},
        {Finale,   420,"finale",    "TIDELINE","Abu Dhabi Waterfront",15},
    };
    static constexpr int rate=Showcase::rate;
    std::array<std::int16_t,Showcase::samplesPerFrame> samples{};
    int frames=0;
    const char* name="";
    const char* error=nullptr;
    bool hud=false;
    int blend=0;          // Crossfade frames requested at the start of a shot.
    float clouds=0;       // Cloud cover painted over the frame, 0 to 1.
    float shotTime=0;     // 0 to 1 inside the current shot.
    size_t section=0;
    int tick=0;
    bool newShot=true;
private:
    float gameYaw=0;
    Route road;
    float along=0;
    V landing;
    int ride=-1,grounded=0;
    bool finished=false;
    int leg=0;
    float gateFrom=std::getenv("GATE_A")?std::atof(std::getenv("GATE_A")):1.0f;
    float gateSweep=std::getenv("GATE_S")?std::atof(std::getenv("GATE_S")):.8f;
    static V hero2(const DriveGame& g){V p=g.hero.p;p.z=0;return p;}

    static void look(DriveGame& g,V eye,V target,float fov){
        V d=target-eye;
        g.camera={eye,d.angle(),std::atan2(d.z,std::max(.001f,d.xy().length())),fov};
    }
    struct Key {float t;V eye,target;float fov;};
    // Catmull-Rom through camera keys with eased time between keys.
    static V spline(V a,V b,V c,V d,float t){
        const float t2=t*t,t3=t2*t;
        return (b*2.f+(c-a)*t+(a*2.f-b*5.f+c*4.f-d)*t2+(b*3.f-a-c*3.f+d)*t3)*.5f;
    }
    static void path(DriveGame& g,const std::vector<Key>& keys,float seconds){
        size_t i=0;
        while(i+2<keys.size()&&seconds>keys[i+1].t)++i;
        const float span=keys[i+1].t-keys[i].t;
        float u=clamp((seconds-keys[i].t)/span,0,1);
        const auto& a=keys[i?i-1:i];const auto& b=keys[i];const auto& c=keys[i+1];
        const auto& d=keys[std::min(i+2,keys.size()-1)];
        V eye=spline(a.eye,b.eye,c.eye,d.eye,u);
        V target=spline(a.target,b.target,c.target,d.target,u);
        look(g,eye,target,mix(b.fov,c.fov,smooth(u)));
    }
    static float ease(float t){t=clamp(t,0,1);return t*t*(3-2*t);}
    static float easeOut(float t){t=clamp(t,0,1);return 1-(1-t)*(1-t)*(1-t);}
    static float easeIn(float t){t=clamp(t,0,1);return t*t*t;}

    Input walkTowards(const DriveGame& g,V goal,bool run) const {
        Input in;
        const V d=goal-g.hero.p;
        if(d.xy().length()<.35f)return in;
        const float angle=d.angle()-gameYaw;
        in.forward=std::cos(angle);in.steer=std::sin(angle);in.sprint=run;
        return in;
    }
    // Pursuit along a planned road. Inputs only, like the regression pilots.
    Input followRoad(const DriveGame& g,float limit){
        Input in;
        const auto& c=g.car();
        along=road.nearest(c.p,std::max(0.f,along-20),along+60);
        const float v=std::abs(c.speed);
        const float total=road.length();
        const float lookAhead=clamp(4.5f+v*.45f,4.5f,26);
        const V target=road.at(std::min(total,along+lookAhead));
        float error=wrap((target-c.p).angle()-c.yaw);
        const float yawRate=clamp(error*std::max(2.5f,v*1.87f/lookAhead),-1.43f,1.43f);
        const float steer=std::atan(yawRate*c.spec().base/std::max(3.f,v));
        in.steer=clamp(steer/(.53f/(1+.00198f*v*v)+.036f),-1,1);
        float pace=limit;
        for(float d=along;d<std::min(total,along+std::max(36.f,v*v*.074f+14));d+=3.5f){
            float curvature=std::abs(wrap(road.along(d+4,4).yaw-road.along(d-4,4).yaw))/8;
            pace=std::min(pace,std::sqrt(10.9f/std::max(.001f,curvature)+19.f*std::max(0.f,d-along-9.f)));
        }
        pace=std::min(pace,std::sqrt(9.f*std::max(0.f,total-along-6.f)));
        if(std::abs(error)>.68f)pace=std::min(pace,10.f);
        in.forward=clamp((pace-v)*.42f,-1,1);
        in.brake=pace<1&&v>.3f;
        return in;
    }
    // Two game ticks per video frame. Fast-forward shots run extra ticks but
    // only mix sound for two of them, so the audio clock stays in real time.
    void step(DriveGame& g,Mixer& mixer,Input in,int substeps=2){
        constexpr int half=Mixer::hz/(rate*2);
        for(int j=0;j<substeps;++j){
            g.tick(1.f/60,in);in.buttons=0;
            gameYaw=g.camera.yaw;
            mixer.update(g);
            if(j>=substeps-2)mixer.render(samples.data()+(j-(substeps-2))*2*half,half);
        }
    }
    void setup(DriveGame& g,Cut cut){
        auto& cfg=g.profile.cfg;
        cfg.traffic=1;cfg.sound=8;cfg.music=0;cfg.quality=2;
        g.music=false;
        g.profile.garage|=garageMask;
        switch(cut){
        case Map:case Gate:case Galleria:
            cfg.light=0;g.startRoam(5);break;
        case Portrait:{
            g.startRoam(5);
            // A clear patch of the boulevard with the orange car out of shot.
            ride=int(g.world.lots.size());
            g.cars[ride].kind=12;
            // Step back from the Falak Aero off camera. The walk returns to it.
            const auto& c=g.cars[ride];
            const V goal=c.local(-7.5f,3.6f);
            for(int i=0;i<300&&distance2(goal,g.hero.p)>.4f;++i){
                Input in=walkTowards(g,goal,false);
                g.tick(1.f/60,in);gameYaw=g.camera.yaw;
            }
            for(int i=0;i<60;++i){g.tick(1.f/60,{});gameYaw=g.camera.yaw;}
            break;
        }
        case Walk:ride=int(g.world.lots.size());break;
        default:break;
        }
        g.toastTime=0;g.sounds.clear();
    }
public:
    bool advance(DriveGame& g,Mixer& mixer){
        if(section>=std::size(shots))return false;
        const auto& shot=shots[section];
        name=shot.name;
        const int i=tick;
        const float t=float(i)/(shot.frames-1);
        const float s=float(i)/rate;
        shotTime=t;
        newShot=i==0;
        blend=i==0?shot.blend:0;
        clouds=0;hud=false;
        if(!i)setup(g,shot.cut);
        Input in;
        int substeps=2;
        switch(shot.cut){
        case Map:case Gate:case Galleria:case Portrait:break;
        case Walk:{
            const auto& c=g.cars[ride];
            in=walkTowards(g,c.local(-.6f,1.75f),false);
            break;
        }
        case Board:
            if(i==0){
                const auto& run=g.world.tracks[6];
                landing=run.at(run.length()-230);
            }
            if(i==4){
                REQUIRE_GAME(g.available==ride);
                in.press(Action::Use);
            }
            break;
        case Takeoff:
            if(i==0){REQUIRE_GAME(g.drivingNow()&&g.car().kind==12);in.press(Action::Flight);}
            if(i>80){
                in.sprint=true;
                in.forward=std::min(1.f,(i-80)/40.f);
                // Turn towards Mina Zayed as the car climbs.
                const float bearing=(landing-g.car().p).angle();
                in.steer=clamp(wrap(bearing-g.car().yaw)*1.4f,-.6f,.6f);
            }
            break;
        case Cruise:case Landing:{
            REQUIRE_GAME(g.drivingNow());
            const auto& c=g.car();
            const V delta=landing-c.p;
            const float range=delta.xy().length();
            const bool landingNow=g.motor.mode==AirMode::Landing;
            if(!landingNow)in.steer=clamp(wrap(delta.angle()-c.yaw)*1.6f,-1,1);
            if(shot.cut==Cruise){
                // Fast-forward over the water so the shot ends ~330 m out.
                const float left=float(shot.frames-i)/rate;
                substeps=2*int(std::max(1.f,(range-330)/(std::max(20.f,c.speed)*left)));
                substeps=std::min(substeps,30);
                in.forward=1;in.sprint=c.p.z<75;in.descend=c.p.z>95;
            }else if(g.flying()){
                const float stop=c.speed*c.speed/48+6;
                in.forward=landingNow?0:1;
                in.descend=!landingNow&&c.p.z>landing.z+30;
                substeps=landingNow&&c.speed<2.5f&&g.motor.clearance>6?4:2;
                if(!landingNow&&range<stop)in.press(Action::Flight);
            }else if(++grounded>18)finished=true;
            break;
        }
        case Drive:{
            if(i==0){
                REQUIRE_GAME(g.drivingNow()&&!g.flying());
                road=g.world.navigate(g.car().p,travelCount+26,dir(g.car().yaw)).road;
                along=0;
                REQUIRE_GAME(road.length()>50);
            }
            in=followRoad(g,21);
            if(along>road.length()-7&&std::abs(g.car().speed)<.3f&&i>30)finished=true;
            break;
        }
        case Arrive:{
            const auto& door=g.world.entrances[7];
            if(g.drivingNow()&&!g.interaction()&&grounded==0&&i>=4){
                if(std::abs(g.car().speed)>.4f){in.brake=true;break;}
                in.press(Action::Use);grounded=1;
            }
            if(!g.drivingNow()&&!g.interaction()){
                // Round the bonnet, line up with the doors, then walk through.
                const auto& c=g.cars[ride];
                const V legs[]={c.local(c.spec().halfLength()+1.3f,-1.2f),door.position(2.2f,0),door.position(-6.f,0)};
                if(leg<2&&(legs[leg]-g.hero.p).xy().len2()<.8f)++leg;
                in=walkTowards(g,legs[leg],false);
            }else if(g.drivingNow())in.brake=true;
            if(g.insideLobby()>.9f&&++grounded>40)finished=true;
            break;
        }
        case LabWide:case LabDesks:case LabCrane:case Auditorium:
            if(i==0){
                g.startRoam(shot.cut==Auditorium?18:14);
                g.toastTime=0;g.sounds.clear();
            }
            break;
        case Finale:
            if(i==0){
                g.profile.cfg.light=1;g.startRoam(13);
                g.toastTime=0;g.sounds.clear();
            }
            break;
        default:break;
        }
        step(g,mixer,in,substeps);
        if(shot.cut==Cruise||shot.cut==Takeoff||shot.cut==Landing)g.toastTime=0;
        g.toastTime=0;

        camera(g,shot.cut,t,s);
        ++frames;
        if(++tick==shot.frames||finished){
            check(g,shot.cut);
            tick=0;++section;finished=false;grounded=0;leg=0;
        }
        return true;
    }
private:
    void check(DriveGame& g,Cut cut){
        switch(cut){
        case Board:REQUIRE_GAME(g.drivingNow()&&g.car().kind==12);break;
        case Takeoff:REQUIRE_GAME(g.flying());break;
        case Landing:REQUIRE_GAME(g.drivingNow()&&!g.flying());break;
        case Arrive:REQUIRE_GAME(!g.drivingNow()&&g.insideLobby()>.5f);break;
        default:break;
        }
    }
    void camera(DriveGame& g,Cut cut,float t,float s){
        const V hero=g.hero.p;
        switch(cut){
        case Map:{
            // From the whole chart down towards Al Reem.
            path(g,{
                {0,{560,-260,7600},{560,-200,0},42},
                {4.5f,{820,-480,5200},{1000,-40,0},44},
                {10,{1900,1350,700},{2000,690,60},44},
            },s);
            break;
        }
        case Gate:{
            const V towers{2000,690,70};
            const float a=gateFrom+gateSweep*ease(t);
            const float r=mix(700.f,460.f,ease(t));
            look(g,towers+V(std::cos(a)*r,std::sin(a)*r,mix(360.f,210.f,ease(t))),towers+up(mix(20.f,60.f,t)),44);
            break;
        }
        case Galleria:{
            path(g,{
                {0,{560,-260,260},{170,0,15},46},
                {4,{420,-200,120},{160,0,14},44},
                {8,{300,-150,55},{150,0,12},42},
            },s);
            break;
        }
        case Portrait:{
            const float a=g.hero.yaw+.25f+tau*ease(t);
            const float r=mix(2.9f,2.1f,ease(t));
            const V face=hero+up(mix(1.15f,1.5f,ease(t)));
            look(g,face+dir(a)*r+up(mix(-.25f,.05f,t)),face,mix(38.f,30.f,t));
            break;
        }
        case Walk:{
            const V f=dir(g.hero.yaw);
            const V target=hero+up(1.05f);
            look(g,target+f*3.6f+f.right()*mix(-1.8f,1.2f,t)+up(-.45f),target+f*.4f,36);
            break;
        }
        case Board:{
            const auto& c=g.cars[ride];
            look(g,c.local(4.6f,5.2f,1.25f),c.local(-.3f,.6f,.9f),36);
            break;
        }
        case Takeoff:{
            const auto& c=g.car();
            const float a=1.9f-2.4f*ease(t);
            const float r=mix(8.5f,13.f,ease(t));
            look(g,c.local(std::cos(a)*r,std::sin(a)*r,1.1f+2.2f*ease(t)-c.p.z*.0f),c.p+up(.7f),38);
            break;
        }
        case Cruise:{
            const auto& c=g.car();
            const V f=dir(c.yaw);
            look(g,c.p-f*mix(26.f,18.f,t)+f.right()*mix(9.f,-6.f,t)+up(mix(9.f,6.f,t)),c.p+f*25.f-up(4.f),46);
            break;
        }
        case Landing:{
            const auto& c=g.car();
            const V f=dir(c.yaw);
            const float h=std::max(0.f,c.p.z-landing.z);
            look(g,c.p+f*(14.f+h*.25f)+f.right()*-(10.f+h*.2f)+up(1.4f+h*.15f),c.p+up(.6f),40);
            break;
        }
        case Drive:{
            const auto& c=g.car();
            if(t<.45f){
                // Low tracking shot beside the front wheel.
                const float u=t/.45f;
                look(g,c.local(mix(7.5f,4.5f,u),mix(-3.6f,-2.8f,u),.7f),c.local(0,0,.6f),40);
            }else{
                const float u=(t-.45f)/.55f;
                look(g,c.local(-9.5f+3.f*u,mix(2.5f,-2.f,u),2.6f-.6f*u),c.local(6,0,.9f),42);
            }
            break;
        }
        case Arrive:{
            const auto& door=g.world.entrances[7];
            if(g.drivingNow()||g.interaction()){
                const auto& c=g.cars[g.drivingNow()?g.driving:ride];
                look(g,c.local(5.5f,-4.8f,1.5f),c.local(0,.4f,.9f),40);
            }else{
                const V to=door.position(0,0,0)-hero;
                const V back=leg<2&&to.xy().length()>.5f?to.xy().unit():door.outward()*-1.f;
                look(g,hero-back*3.6f+back.right()*1.2f+up(1.75f),hero+back*4.f+up(1.2f),42);
            }
            break;
        }
        case LabWide:{
            const V f=dir(g.world.starts[14].yaw);
            const V base=g.world.starts[14].p;
            look(g,base-f*2.f+f.right()*mix(-3.f,3.f,ease(t))+up(3.2f),base+f*14.f+up(1.f),48);
            break;
        }
        case LabDesks:{
            const V f=dir(g.world.starts[14].yaw);
            const V base=g.world.starts[14].p;
            look(g,base+f*mix(3.f,9.f,ease(t))+f.right()*-2.5f+up(1.25f),base+f*(12.f+3*t)+f.right()*1.5f+up(1.f),40);
            break;
        }
        case LabCrane:{
            const V f=dir(g.world.starts[14].yaw);
            const V base=g.world.starts[14].p;
            look(g,base+f*mix(4.f,7.f,t)+f.right()*3.f+up(mix(1.3f,3.1f,ease(t))),base+f*13.f+up(.8f),46);
            break;
        }
        case Auditorium:{
            const V f=dir(g.world.starts[18].yaw);
            const V base=g.world.starts[18].p;
            look(g,base+f*mix(-1.f,5.f,ease(t))+up(mix(2.6f,2.f,t)),base+f*20.f+up(mix(2.f,1.2f,t)),50);
            break;
        }
        case Finale:{
            const auto& door=g.world.entrances[7];
            const V front=door.position(0,0,8);
            const float u=ease(clamp(t/.85f,0,1));
            const float height=5.f+5200.f*std::pow(u,2.2f);
            const float back=24.f+1300.f*std::pow(u,1.6f);
            V eye=door.position(back,0,0)+up(height);
            // Look down at 42 on the way up, then tilt to the horizon and the clouds.
            const float tilt=ease((t-.55f)/.35f);
            V target=mix(front,eye+(eye-front).xy().unit()*-1000.f+up(220.f),tilt);
            look(g,eye,target,mix(44.f,52.f,t));
            clouds=ease((t-.6f)/.32f);
            break;
        }
        default:break;
        }
    }
};
}
