#pragma once
#include "Presentation.h"
#include "RoadFX.h"
#include "Boulevard.h"
#include "Maryah.h"

// Small, soft occlusion patches keep nearby tyres and shoes grounded even
// in the full shade of the towers, or when cascaded shadows are disabled.
// Use the same road surface queries as the simulation, in metres.
namespace td {
class StreetContact {
    const DriveGame& game;
    std::vector<FXPoint>& vertices;
    const float intensity;
    void patch(V p,V along,V across,float strength,float inset,bool rectangular=false) {
        strength*=intensity;
        if(strength<.007f)return;
        constexpr int sides=16;
        constexpr V black{0,0,0};
        static const auto outline=[](){
            std::array<V,sides> points;
            for(int k=0;k<sides;++k)points[k]=dir(tau*(k+.5f)/sides);
            return points;
        }();
        const FXPoint centre{p,black,strength};
        FXPoint prev{},edge{};
        for(int k=0;k<=sides;++k){
            V v=outline[k%sides];
            if(rectangular){
                v.x=.72f*v.x+std::copysign(.28f,v.x);
                v.y=.78f*v.y+std::copysign(.22f,v.y);
            }
            V ray=along*v.x+across*v.y;
            const FXPoint next{p+ray*inset,black,strength*.81f},outer{p+ray,black,0};
            if(k)vertices.insert(vertices.end(),{centre,prev,next,prev,edge,outer,prev,outer,next});
            prev=next;
            edge=outer;
        }
    }
    void car(const Car& c,float d2) {
        const float z=game.world.floor(c.p+up(.28f));
        const float clearance=c.p.z-z;
        const float opacity=smooth((sq(34)-d2)/sq(24))*(1-smooth((clearance-.05f)/2.1f));
        if(opacity<.01f||clearance<-.21f)return;
        V centre=c.p;
        centre.z=z+.023f+.009f*boulevard::weight(c.p);
        const auto& spec=c.spec();
        V f=dir(c.yaw)*c.scale,r=f.right();
        // Sample the street independently of the animated suspension roll.
        auto slope=[&](V step){
            const float a=game.world.floor(centre+step+up(.31f));
            const float b=game.world.floor(centre-step+up(.31f));
            return std::abs(a-b)<.59f?(a-b)*.5f:0.f;
        };
        const float axle=spec.base*.5f;
        f.z=slope(f*axle)/axle;
        r.z=slope(r*.78f)/.78f;
        const float spread=std::max(clearance,0.f)*.35f;
        patch(centre,f*(spec.halfLength()+.34f+spread),r*(spec.halfWidth+.42f+spread),.87f*opacity,.69f,true);
        if(d2>sq(18)||clearance>.39f)return;
        for(float end:{-1.f,1.f})for(float side:{-1.f,1.f}){
            const V at=centre+f*(end*axle)+r*(side*(spec.halfWidth-.081f));
            patch(at,f*.43f,r*.284f,.9f*opacity*(1-smooth(clearance/.39f)),.46f);
        }
    }
    void shoes(const ActorDraw& figure,float size){
        if(!figure.seated&&figure.pose.fade>.35f){
            V at=figure.base.origin;
            const float z=game.world.floor(at+up(.23f));
            const float height=std::max(0.f,at.z-z-.012f);
            const float opacity=1-smooth(height/1.65f);
            if(opacity>.01f&&z<at.z+.1f){
                at.z=z+.018f+.014f*boulevard::weight(at);
                const V front=dir(figure.pose.yaw);
                float radius=.53f*size+height*.24f;
                patch(at+front*(.048f*size),front*radius,front.right()*(radius*1.04f),opacity*.63f,.39f);
                if(figure.pose.motion==Motion::Idle){
                    for(float side:{-1.f,1.f})
                        patch(at+front*(.06f*size)+front.right()*(side*.132f*size),front*(.22f*size),front.right()*(.13f*size),.76f*opacity,.34f);
                }
            }
        }
    }
public:
    StreetContact(const DriveGame& world,RoadFX& effects,float amount=1)
        : game(world),vertices(effects.triangles),intensity(amount) {}
    void gather(const HeroDraw& figure) {
        shoes(figure,1.f);
        if(game.showNora())shoes(NoraDraw(game),.58f);
        const V view=dir(game.camera.yaw,game.camera.pitch);
        if(game.profile.cfg.traffic&&maryah::weight(game.camera.eye)>0){
            for(const auto& person:game.people){
                const V delta=person.p-game.camera.eye;
                if(delta.len2()>sq(26)||delta.dot(view)<-1||delta.len2()<.8f)continue;
                const float weight=maryah::weight(person.p)*smooth((sq(26)-delta.len2())/sq(18));
                const float floor=game.world.floor(person.p+up(.24f));
                if(weight<=0||std::abs(person.p.z-floor)>.35f)continue;
                const V axis=dir(person.yaw)*person.size;
                const V p={person.p.x,person.p.y,floor+.026f};
                patch(p,axis*(person.fallen()?.94f:.39f),axis.right()*.34f,.61f*weight,.32f);
            }
        }
        for(int i=0;i<int(game.cars.size());++i){
            const auto& c=game.cars[i];
            const V to=c.p-game.camera.eye;
            float d2=to.dot(to);
            if(d2<sq(34)&&to.dot(view)>-3&&game.visible(i))car(c,d2);
        }
    }
};
}
