#include "RoadFX.h"
#include "Presentation.h"

namespace td {
Corner nextCorner(const DriveGame& game) {
    Corner turn;
    if(game.gp.active()||(!game.assignment()&&!game.guided())||!game.drivingNow())return turn;
    const float at=game.alongRoute(),limit=at+game.remainingRoute();
    const float v=std::abs(game.car().speed);
    const Route& path=game.course();
    const float reach=clamp(v*3.35f+16,35.f,180.f);
    for(float d=at;d<std::min(at+reach,limit-3);d+=3){
        float start=std::max(d-9.f,at-3),end=std::min(d+11,limit);
        const float delta=wrap(path.along(end,5).yaw-path.along(start,5).yaw);
        if(std::abs(delta)<.21f)continue;
        const float bend=wrap(path.along(std::min(d+29.f,limit),6).yaw-path.along(start,5).yaw);
        turn.distance=std::max(0.f,d-at);
        turn.radians=std::abs(delta)>std::abs(bend)?delta:bend;
        float curvature=0;
        for(float j=d;j<=std::min(limit,d+34);j+=3){
            curvature=std::max(curvature,std::abs(wrap(path.along(j+4,4).yaw-path.along(j-4,4).yaw))*.125f);
        }
        turn.pace=std::sqrt(10.6f/std::max(.001f,curvature));
        turn.brake=v>turn.pace+1&&v*v>turn.pace*turn.pace+17*std::max(0.f,turn.distance-v*.51f);
        break;
    }
    return turn;
}
void RoadFX::strip(V a,V b,V side,V rgb,float a0,float a1) {
    const FXPoint p{a-side,rgb,a0},q{a+side,rgb,a0},r{b+side,rgb,a1},s{b-side,rgb,a1};
    triangles.insert(triangles.end(),{p,q,r,p,r,s});
}
void RoadFX::billow(V center,V x,V y,V rgb,float alpha) {
    V first=center+x;
    for(int i=1;i<=12;++i){
        const float angle=i*tau/12;
        const V next=center+x*std::cos(angle)+y*std::sin(angle);
        triangles.insert(triangles.end(),{{center,rgb,alpha},{first,rgb,0},{next,rgb,0}});
        first=next;
    }
}
void RoadFX::gather(const DriveGame& game){
    triangles.clear();
    const auto& cam=game.camera;
    const V look=dir(cam.yaw,cam.pitch),right=dir(cam.yaw).right(),vertical=look.cross(right);
    for(const auto& mark:game.marks){
        if((mark.b-cam.eye).dot(look)<-2||distance2(mark.a,cam.eye)>sq(92))continue;
        float a=.68f*sat(1.8f-mark.age*.225f);
        strip(mark.a,mark.b,(mark.b-mark.a).right().unit()*.093f,{.006f,.008f,.009f},a*.76f,a);
    }
    const auto& race=game.race;
    if(game.gp.active()&&!game.gridPreview()){
        const auto& gp=game.gp;
        const auto& pilot=gp.field[0];
        // GP04 has a fixed bank of twenty lenses hanging over the start.
        // Fit each dynamic light to its panel, just in front of the glass.
        const V origin{22305.352f,977.1404f,7.6185f};
        if(distance2(origin,cam.eye)<sq(160)){
            const auto axis=dir(-.255f);
            for(int i=0;i<5;++i)for(int row=0;row<4;++row){
                const auto p=origin+axis.right()*((i-2)*.649f)+up(row*.422f)-axis*.016f;
                const bool red=i<gridLights(gp.countdown)&&row>=2;
                const bool green=!gp.countdown&&gp.seconds<6&&!row;
                const V bulb=red?V(3,.01f,.002f):V(.01f,2.7f,.6f);
                strip(p-up(.19f),p+up(.19f),axis.right()*.197f,{.004f,.008f,.013f},1,1);
                if(red||green){
                    const auto lamp=p-axis*.024f;
                    strip(lamp-up(.159f),lamp+up(.159f),axis.right()*.166f,bulb,1,1);
                    billow(lamp-axis*.008f,axis.right()*.39f,up(.39f),bulb,.55f);
                }
            }
        }
        if(game.live()&&!gp.countdown){
            // The chevrons turn amber and then red where the driver needs
            // to slow down. Clear the line on long, flat-out straights.
            const float progress=pilot.metres;
            const auto& car=game.car();
            const float stride=10;
            const float reach=clamp(car.speed*2.2f,62,158);
            const float end=std::min(progress+reach,circuitLength*gp.laps-3);
            for(float s=std::ceil((progress+5)/stride)*stride;s<end;s+=stride){
                const auto road=marinaPoint(s);
                const float margin=road.pace*std::sqrt(car.spec().grip)-car.speed;
                if(margin>20&&std::abs(road.bend)<.004f)continue;
                const float dist=s-progress;
                const float opacity=sat((dist-6)/11)*sat((reach-dist)/(reach*.34f));
                const V color=margin<0?V(1.6f,.047f,.018f):margin<8?V(1.25f,.71f,.045f):V(.009f,.9f,.68f);
                const V f=dir(road.yaw,road.pitch);
                const V head=road.offset(clamp(road.bend*60,-1.6f,1.6f))+up(.062f)+f*.49f;
                for(float side:{-1.f,1.f}){
                    const V tail=head+f.right()*(side*.94f)-f*.99f;
                    strip(head,tail,(head-tail).right().unit()*.187f,color,opacity*.89f,opacity*.45f);
                }
            }
        }
    }
    if((race.active()||game.courierDriving()||game.guided())&&game.page==Page::World){
        const float progress=game.alongRoute();
        const auto& track=game.course();
        const bool car=game.drivingNow();
        const float stride=car?10.f:4.9f;
        const float len=progress+game.remainingRoute();
        const auto bend=nextCorner(game);
        const float end=std::min(len,progress+stride*8);
        for(float d=(std::floor(progress/stride)+1)*stride;d<end;d+=stride){
            const float ahead=d-progress;
            if(ahead<(car?5.f:2.f))continue;
            const Pose q=track.along(d);
            const float w=car?1.36f:.68f;
            const V f=dir(q.yaw)*w;
            const V rgb=bend.brake&&ahead>bend.distance-36?V(1,.096f,.024f):V(.047f,.92f,.775f);
            const float a=sat(ahead/stride-.4f)*sat(1.27f-ahead/(stride*7));
            for(float side:{-1.f,1.f}){
                V head=q.p+f*.34f,tail=q.p-f*.35f+f.right()*side;
                head.z=game.world.floor(head+up(.37f))+.068f;
                tail.z=game.world.floor(tail+up(.37f))+.068f;
                if(std::abs(head.z-q.p.z)>.58f||std::abs(tail.z-q.p.z)>.58f)continue;
                strip(head,tail,(head-tail).right().unit()*(w*.162f),rgb,.94f*a,.57f*a);
            }
        }
    }
    if(game.job.active()&&(game.live()||game.page==Page::Photo)){
        const auto& job=game.job;
        const bool park=job.stage==ParcelStage::Transit;
        const V pos=park?job.park:job.stage==ParcelStage::Pickup?job.pickup:job.drop;
        if(distance2(pos,cam.eye)<sq(park?160.f:65.f)){
            const V axis=park?dir(game.course().along(game.course().length()).yaw):V(1,0);
            const V tint=job.parked||job.stage==ParcelStage::OnFoot?V(.03f,1.4f,.82f):V(1.65f,.86f,.07f);
            const float phase=.66f+.14f*std::cos(game.uiTime*4.f);
            for(int j=0;j<64;++j){
                const V front=dir(tau*(j+.5f)/64);
                const auto end=[&](int k){
                    const V ray=dir(tau*k/64);
                    V edge=park?pos+axis*(10.f*ray.x)+axis.right()*(4.75f*ray.y):pos+ray*1.57f;
                    float z=game.world.floor(edge+up(.49f));
                    if(std::abs(z-pos.z)<.84f)edge.z=z;
                    return edge+up(.06f);
                };
                const V a=end(j),b=end(j+1);
                strip(a,b,front*(park?.16f:.065f),tint,.83f,.83f);
                strip(a+up(.32f),b+up(.32f),up(.32f),tint,.15f*phase,.15f*phase);
            }
            if(!park){
                // A gently turning, taped box, with the far faces omitted for translucency.
                const V box=pos+up(1.06f+.07f*std::sin(game.uiTime*2.6f));
                const V x=dir(game.uiTime*1.6f)*.326f,y=x.right()*.83f,z=up(.254f);
                const V outer=job.stage==ParcelStage::Pickup?V(.87f,.38f,.08f):V(.08f,.68f,.58f);
                const V strap={1.28f,1.14f,.69f};
                auto face=[&](V n,V a,V b,float light){
                    V c=box+n;
                    if((cam.eye-c).dot(n)<0)return;
                    strip(c-b,c+b,a,outer*light,1,1);
                    strip(c-b,c+b,a*.17f,strap*light,1,1);
                    if(n.z)strip(c-a,c+a,b*.17f,strap*light,1,1);
                };
                for(float side:{-1.f,1.f}){
                    face(x*side,y,z,.62f);
                    face(y*side,x,z,.81f);
                    face(z*side,x,y,side>0?1.f:.51f);
                }
            }
        }
    }
    // Fan glow and downwash follow all four tilted pods, including the showroom preview.
    const Car* aircraft=game.flying()?&game.car():game.page==Page::Garage?&game.cars[game.dispatchCar()]:nullptr;
    if(aircraft&&aircraft->deploy>.05f){
        const Car& c=*aircraft;
        const auto& spec=c.spec();
        const float intensity=c.deploy*(game.flying()?.64f+.34f*game.motor.load:.72f);
        const Basis frame=Basis::make(c.p,c.yaw,c.pitch,c.deploy*c.roll);
        const V tint=c.kind==12?V(.10f,1.22f,1.7f):V(.13f,.54f,1.81f);
        for(float end:{-1.f,1.f})for(float side:{-1.f,1.f}){
            const V pos=frame.point(V(end*.5f*spec.base,side*(spec.halfWidth-.081f+.455f*c.deploy),spec.tyre+.064f*c.deploy)*c.scale);
            const V down=-frame.top;
            billow(pos+down*.169f,right*.51f,vertical*.43f,tint,.22f*intensity);
            for(int j=0;j<9;++j){
                const float t=tau*j/9.f;
                const V offset=(frame.front*std::cos(t)+frame.right*std::sin(t))*spec.tyre*.67f;
                const float length=(.57f+.14f*std::cos(c.wheel*.34f+end+t))*c.deploy;
                const V start=pos+offset+down*.114f;
                strip(start,start+down*length+offset*.24f,look.cross(down).unit()*.08f,tint,.21f*intensity,0);
            }
            if(game.flying()&&game.motor.clearance<3.25f){
                const float z=game.world.floor(pos);
                if(z>0&&pos.z-z<3.4f){
                    V floorPoint={pos.x,pos.y,z+.075f};
                    billow(floorPoint,V(.96f,0),V(0,.96f),tint,intensity*.32f*sat(1-(pos.z-z)/3.4f));
                }
            }
        }
    }
    for(const auto& fx:game.particles){
        float t=sat(fx.life/fx.maxLife);
        if(fx.spark){
            strip(fx.p,fx.p-fx.velocity*.057f,look.cross(fx.velocity).unit()*.015f,{1,.54f,.056f},t,0);
            billow(fx.p,right*.066f,vertical*.066f,{1,.28f,.038f},.8f*t);
        }else{
            float glow=.48f-.32f*float(game.profile.cfg.light==2);
            billow(fx.p,right*fx.size,vertical*fx.size,{glow,glow,glow+.055f},.18f*t);
        }
    }
}
} // namespace td
