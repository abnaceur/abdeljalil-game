#pragma once
#include "DriveGame.h"

namespace td {
struct Basis {
    V origin,front{1,0,0},right{0,1,0},top{0,0,1};
    V rotate(V v) const {return front*v.x+right*v.y+top*v.z;}
    V point(V v) const {return origin+rotate(v);}
    Basis combine(const Basis& b) const {
        return {point(b.origin),rotate(b.front),rotate(b.right),rotate(b.top)};
    }
    static Basis make(V p,float yaw,float pitch=0,float roll=0){
        V f=dir(yaw,pitch),r=dir(yaw).right(),u=f.cross(r);
        r=r*std::cos(roll)+u*std::sin(roll);
        return {p,f,r,f.cross(r)};
    }
};
struct ActorDraw {
    ActorState pose;
    Basis base;
    float scale=1,cover=0;
    bool seated=false;
    explicit ActorDraw(const ActorState& actor):pose(actor){}
};
struct HeroDraw : ActorDraw {
    explicit HeroDraw(const DriveGame& game) : ActorDraw(game.hero) {
        // The Formula body includes the suited, helmeted driver.
        if(game.gridPreview()||game.gp.active()){pose.fade=0;return;}
        base=Basis::make(pose.p+up(.009f),pose.yaw);
        if(game.ride()<0){
            // Keep the arm overlay until the last gait sample has faded. A
            // transition stores the previous clip without its upper-body pose.
            const auto step=[](Motion m){
                return m==Motion::Walk||m==Motion::Back||m==Motion::Left||m==Motion::Right;
            };
            if(step(pose.motion)||(pose.motion==Motion::Cover&&pose.blend<1&&step(pose.previous)))
                cover=smooth(game.fight.guard);
            return;
        }
        const float t=game.entryPhase;
        const float progress=game.leaving?1-sat((t-.09f)/.63f):game.drivingNow()?1.f:sat((t-.37f)/.495f);
        if(progress<=0)return;
        const Car& c=game.cars[game.ride()];
        const auto& body=c.spec();
        // Cockpit was solved against the existing wheel and pedals in all three cabins.
        float size=1.26f*(body.tallRoof()?.864f:body.lowRoof()?.673f:.75f);
        float height=(body.tallRoof()?.55f:body.lowRoof()?.339f:.41f)+.09f*size;
        const Basis cabin=Basis::make(c.p+up(.008f+c.heave),c.yaw,c.pitch,c.roll);
        const V seat=cabin.point(V(0,-.403f,height-size*.65f)*c.scale);
        const float bend=smooth(progress/.69f);
        scale=mix(1.f,size*c.scale,bend);
        seated=progress>=.94f;
        // Crouch outside the roof line, pivot at the pelvis and slide through
        // the chosen door. Reverse that path when getting out on either side.
        // The final pose is identical to the normal steering pose.
        const float slide=smooth((progress-.243f)/.757f);
        const float lean=progress>=1?0:std::sin(pi*progress);
        const V step=(game.leaving||t>=.44f?game.doorstep().p:game.hero.p)+up(.009f);
        V root=mix(step,seat,slide);
        // Swing the knees forward of the pillar before crossing the sill.
        if(slide>0&&slide<1)root+=cabin.front*(clamp((seat-step).dot(cabin.front),-1.2f,1.2f)*.36f*std::sin(pi*slide));
        root.z=mix(step.z,seat.z,bend)-.094f*lean;
        const float yaw=turn(pose.yaw,c.yaw,smooth(progress/.81f));
        const Basis flat=Basis::make(root,yaw,c.pitch*slide,c.roll*slide);
        base=Basis::make(root,yaw,c.pitch*slide-.36f*lean,c.roll*slide+.19f*c.openSide*lean);
        base.origin+=(flat.top-base.top)*(.65f*scale);
        pose.previous=Motion::Walk;
        pose.lastClip=pose.clip;
        pose.motion=Motion::Drive;
        pose.clip=.5f+.5f*clamp(c.steer*2.68f+game.motor.turnRate*.53f,-1,1);
        pose.blend=sat(progress/.69f);pose.fade=1;
        pose.blink=1-sat(std::abs(std::remainder(game.simTime,3.83f))/.094f);
    }
};
struct NoraDraw : ActorDraw {
    static constexpr std::array<Motion,5> clips{Motion::Idle,Motion::Walk,Motion::Run,Motion::Wave,Motion::Drive};
    static constexpr std::array<const char*,5> names{"Idle","Walk","Run","Wave","Passenger"};
    explicit NoraDraw(const DriveGame& game) : ActorDraw(game.nora.actor) {
        const float t=game.nora.seatBlend;
        base=Basis::make(pose.p+up(.005f),pose.yaw);
        if(game.ride()<0||t<=0)return;
        const auto& c=game.cars[game.ride()];
        seated=game.nora.seated;
        scale=mix(1.f,c.scale,t);
        base=Basis::make(pose.p,pose.yaw,c.pitch*t-.23f*std::sin(pi*t),c.roll*t);
    }
    static V seat(const Car& c){
        const auto& body=c.spec();
        const float cushion=body.tallRoof()?.55f:body.lowRoof()?.339f:.41f;
        const Basis cabin=Basis::make(c.p+up(.008f+c.heave),c.yaw,c.pitch,c.roll);
        // The passenger clip keeps its pelvis 41 cm above the rig origin.
        return cabin.point(V(.015f,.392f,cushion+.217f-.414f)*c.scale);
    }
};
struct CarPart {int mesh=0;Basis frame;float size=1;};
constexpr int baseMeshes=17,firstRim=41,armMesh=44,firstLobby=45,firstDoor=48,seatMesh=50;
constexpr int formulaMesh=51,frontSlick=57,rearSlick=58,totalMeshes=59;
inline std::string meshName(int index){
    if(index>=formulaMesh){
        if(index>=frontSlick)return index==frontSlick?"SM_Formula_Front":"SM_Formula_Rear";
        return "SM_Formula_"+std::to_string((index-formulaMesh)/2)+
               ((index-formulaMesh)%2?"_Far":"_Body");
    }
    if(index==16)return "SM_Road_Tyre";
    if(index<firstRim){
        const int k=index-(index>=baseMeshes?1:0);
        constexpr const char* names[]={"Body","Left","Right","Far"};
        return "SM_Road_"+std::to_string(k/4)+"_"+names[k%4];
    }
    constexpr const char* parts[]={"SM_Road_Luxury","SM_Road_Electric","SM_Road_Lift","SM_Road_Arm",
        "SM_Entry_Mangrove","SM_Entry_Shams","SM_Entry_Galleria","SM_Entry_DoorL","SM_Entry_DoorR","SM_NoraSeat"};
    static_assert(sizeof(parts)/sizeof(*parts)==formulaMesh-firstRim);
    return parts[index-firstRim];
}
struct CarDraw {
    std::array<CarPart,12> parts;
    int count=0;
    explicit CarDraw(const Car& c,bool detail,bool passenger=false){
        const auto& spec=c.spec();
        const float s=c.scale;
        const int first=spec.shape*4+(spec.shape>=4);
        const Basis b=Basis::make(c.p+up(.008f+c.heave),c.yaw,c.pitch,c.roll);
        if(c.singleSeater()){
            parts[count++]={formulaMesh+2*(spec.shape-10)+int(!detail),b,s};
            const Basis axles=Basis::make(c.p,c.yaw,c.pitch-c.dive);
            for(float side:{-1.f,1.f})for(bool front:{false,true}){
                V pivot{front?1.695f:-1.704f,side*(front?.835f:.787f),spec.tyre};
                auto spindle=Basis::make(pivot,(front?c.steer:0)+(side<0?pi:0));
                auto wheel=spindle.combine(Basis::make({},0,-c.wheel*side));
                parts[count++]={front?frontSlick:rearSlick,axles.combine(wheel),s};
            }
            return;
        }
        if(!detail&&c.deploy==0){parts[count++]={first+3,b,s};return;}
        parts[count++]={first,b,s};
        if(passenger)parts[count++]={seatMesh,{NoraDraw::seat(c),b.front,b.right,b.top},s};
        for(float side:{-1.f,1.f}){
            const float angle=(side==c.openSide||(side>0&&c.passengerDoor))?c.door:0;
            const bool scissor=spec.shape==5||spec.shape==8;
            V hinge=V(.782f,side*(spec.halfWidth-.024f),scissor?.46f:0.f)*s;
            Basis door=Basis::make({},-angle*side*(scissor?.38f:1.08f),scissor?-1.22f*angle:0);
            door.origin=hinge-door.rotate(hinge);
            parts[count++]={first+(side<0?1:2),b.combine(door),s};
        }
        const Basis suspension=Basis::make(c.p,c.yaw,c.pitch-c.dive,c.deploy*c.roll);
        const int rim=spec.shape<4?16:firstRim+(spec.canFly()?2:spec.electric()?1:0);
        for(float side:{-1.f,1.f})for(float end:{-1.f,1.f}){
            V pivot=V(spec.base*.5f*end,(spec.halfWidth-.081f)*side,spec.tyre)*s;
            const float heading=(end>0?c.steer:0)+(side<0?pi:0);
            if(c.deploy>0){
                Basis arm=Basis::make(pivot-V(0,side*.089f*s),side<0?pi:0);
                parts[count++]={armMesh,suspension.combine(arm),s*c.deploy};
                pivot.y+=side*s*.455f*c.deploy;
                pivot.z+=s*.064f*c.deploy;
            }
            Basis spindle=Basis::make(pivot,heading,0,c.deploy*pi*.5f);
            Basis wheel=spindle.combine(Basis::make({},0,-c.wheel*side*(c.deploy>.5f?end:1.f)));
            parts[count++]={rim,suspension.combine(wheel),spec.tyre*s};
        }
    }
};
struct Solar {
    float yaw,pitch;
    V tint;
    float intensity,ambient,night;
};
constexpr std::array<Solar,daylight.size()> suns{{
    {-34.f,39.f,{1.f,.9f,.76f},11.6f,1.05f,0},
    {-115.f,12.f,{1.f,.55f,.29f},6.5f,.92f,.33f},
    {72.f,26.f,{.39f,.61f,1.f},.54f,.53f,1.f},
    {65.f,8.f,{1.f,.675f,.545f},6.2f,.81f,.22f},
    {-70.f,76.f,{1.f,.973f,.939f},14.2f,1.23f,0}
}};
}
