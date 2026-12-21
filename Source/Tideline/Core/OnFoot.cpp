#include "DriveGame.h"
#include "Boulevard.h"
#include "Maryah.h"

namespace td {
void ActorState::animate(Motion state,float clock,float dt) {
    if(motion!=state) {
        previous=motion;lastClip=clip;motion=state;blend=0;
    }
    clip=clock;
    blend=sat(blend+dt*(state>=Motion::Guard?18.f:(state==Motion::Land||state==Motion::Takeoff)?13.f:7.6f));
}
void DriveGame::walk(float dt,const Input& in) {
    updateFight(dt,in);
    ActorState& h=hero;
    const bool committed=fight.lock>0;
    const V f=dir(viewYaw);
    const float inputStrength=sat(std::sqrt(sq(in.forward)+sq(in.steer)));
    const V desired=(f*in.forward+f.right()*in.steer).unit();
    const bool running=in.sprint&&!in.focus&&!committed;
    const float maxSpeed=committed?0.f:running?4.75f:(in.focus?1.25f:1.52f);
    const bool moving=inputStrength>.05f;
    if(moving||jumpBuffer>0)waveTime=0;
    if(in.focus&&!committed)h.yaw=turn(h.yaw,viewYaw,follow(18,dt));
    else if(moving&&!committed)h.yaw=turn(h.yaw,desired.angle(),follow(running?16:20,dt));
    V target=desired*(inputStrength*maxSpeed);
    if(committed&&!fight.connected)target=dir(h.yaw)*(attack==Motion::Kick?.54f:.76f);
    if(!committed&&fight.target>=0&&!moving&&!in.focus){
        if(auto* p=opponent();p&&p->duel>0)h.yaw=turn(h.yaw,(p->p-h.p).angle(),follow(9,dt));
    }
    V planar=h.velocity.xy();
    const float acc=fight.recovery>0?11.4f:h.grounded?(moving?16.f:21.f):(moving?6.4f:1.4f);
    const V add=target-planar;
    planar+=add.unit()*std::min(add.length(),acc*dt);
    h.velocity.x=planar.x;h.velocity.y=planar.y;
    if(h.grounded)coyote=.11f;
    else coyote-=dt;
    if(jumpBuffer>0&&coyote>0&&startJump<=0){
        jumpBuffer=0;coyote=0;startJump=.083f;waveTime=0;
    }
    jumpBuffer=std::max(0.f,jumpBuffer-dt);
    if(startJump>0) {
        startJump-=dt;
        if(startJump<=0){
            h.grounded=false;airTime=0;coyote=0;
            h.velocity.z=6.85f;
            sound(Sfx::Jump);
        }
    }
    const bool onGround=h.grounded;
    const float prevZ=h.p.z;
    if(!h.grounded){
        airTime+=dt;
        h.velocity.z-=dt*(h.velocity.z>0&&!in.holdJump?28.f:18.6f);
        h.p.z+=h.velocity.z*dt;
        if(h.velocity.z>0&&world.obstacle(h.p,.335f,1.93f,.35f)&&
           !world.obstacle({h.p.x,h.p.y,prevZ},.335f,1.93f,.35f)){
            h.p.z=prevZ;h.velocity.z=0;
        }
    }
    h.p+=planar*dt;
    const float step=h.grounded?walkStep:.065f;
    const float rise=h.grounded?stairAllowance:0;
    for(int k=0;k<4;++k){
        Contact wall=world.obstacle(h.p,.34f,1.94f,step,rise);
        const auto door=hitDoors(h.p,.34f,1.94f);
        if(door.depth>wall.depth)wall=door;
        Contact vehicle=hitCars(h.p,.34f,1.94f,-1);
        if(vehicle.depth>wall.depth)wall=vehicle;
        if(!wall)break;
        h.p+=wall.normal*std::min(.21f,wall.depth+.0006f);
        h.velocity-=wall.normal*std::min(0.f,h.velocity.dot(wall.normal));
    }
    float base=world.floor({h.p.x,h.p.y,std::max(prevZ,h.p.z)+step},false,rise);
    if(h.velocity.z<=0){
        const auto candidates=carsNear(h.p);
        for(int n=0;n<candidates.count;++n){
            const int id=candidates[n];
            const auto& c=cars[id];
            if(std::abs(c.p.x-h.p.x)>3||std::abs(c.p.y-h.p.y)>3||!visible(id))continue;
            const V off=h.p-c.p;
            const V axis=dir(c.yaw);
            const float top=c.p.z+c.spec().height*c.scale;
            if(std::abs(off.dot(axis))<1.22f&&std::abs(off.dot(axis.right()))<.85f&&top>base&&top<prevZ+.17f)base=top;
        }
    }
    if(h.velocity.z<=0&&h.p.z-base<=(onGround?.37f:.012f)){
        if(!onGround&&airTime>.115f) {
            sound(Sfx::Land,sat(.35f+airTime*.7f));
            landTime=.315f;carBounce=std::min(.123f,airTime*.155f);
        }
        h.velocity.z=0;h.p.z=base;h.grounded=true;airTime=0;
    } else h.grounded=false;
    const float speed=h.velocity.xy().length();
    landTime=std::max(0.f,landTime-dt);
    waveTime=std::max(0.f,waveTime-dt);
    if(startJump>0)h.animate(Motion::Takeoff,(.083f-startJump)*2.4f,dt);
    else if(!h.grounded&&airTime<.22f&&h.velocity.z>0)
        h.animate(Motion::Takeoff,.2f+airTime,dt);
    else if(!h.grounded)h.animate(Motion::Fly,std::fmod(std::max(0.f,airTime-.22f),.8f),dt);
    else if(committed)h.animate(attack,fight.elapsed,dt);
    else if(landTime>(moving?.18f:0.f))h.animate(Motion::Land,(.315f-landTime)*1.65f,dt);
    // A blocked counter slides the planted feet a few millimetres. Starting a
    // walk for that impulse drops the guard as the stance blends back in.
    else if(fight.guard>.02f&&(speed<=.095f||(!moving&&fight.covered&&fight.hit>0)))
        h.animate(Motion::Cover,.165f*fight.guard,dt);
    else if(waveTime>0)h.animate(Motion::Wave,2.8f-waveTime,dt);
    else if(speed>.095f){
        const bool fast=speed>1.9f;
        Motion state=fast?Motion::Run:Motion::Walk;
        if(in.focus&&!fast){
            if(std::abs(in.steer)>std::abs(in.forward))state=in.steer<0?Motion::Left:Motion::Right;
            else if(in.forward<0)state=Motion::Back;
        }
        float duration=fast?2.f/3.f:1.f;
        // Two planted steps per cycle. The authored strides are measured in metres.
        const float stride=fast?1.94f:state==Motion::Back?.91f:
            (state==Motion::Left||state==Motion::Right)?.60f:1.28f;
        const float frequency=speed/stride;
        stepPhase+=dt*frequency;
        if(stepPhase>=1)stepPhase-=1;
        if(int(2*stepPhase)!=stepIndex){
            stepIndex=int(stepPhase*2);
            bool stone=insideLobby()>.12f;
            Sfx stepSound=stone?(stepIndex?Sfx::StoneA:Sfx::StoneB):(stepIndex?Sfx::StepA:Sfx::StepB);
            sound(stepSound,fast?.82f:.57f,.9f+.18f*randomUnit(),stepIndex?-.11f:.11f);
        }
        h.animate(state,stepPhase*duration,dt);
    } else if(fight.active())h.animate(Motion::Guard,std::fmod(worldClock,1.6f),dt);
    else h.animate(Motion::Idle,std::fmod(worldClock,4.f),dt);
    h.blink=1-sat(std::abs(std::remainder(worldClock+.28f,3.63f))/.09f);
    available=nearby(h.p);
}
void DriveGame::resetMotion(){
    localCars.clear();
    hero.velocity={};hero.grounded=true;
    coyote=0;jumpBuffer=0;airTime=0;landTime=0;startJump=0;waveTime=0;
    motor={};entering=-1;leaving=false;entryPhase=0;
    available=-1;safeTime=0;impactCooldown=0;resetDelay=0;
    marks.clear();particles.clear();doors={};
    safePosition=center();safeYaw=heading();
    hero.fade=drivingNow()?0:1;
    carBounce=0;fight={};attack=Motion::Idle;
    people.clear();walkClock=0;
    resetCompanion();refreshPeople();
    looseCars.clear();
    for(int i=0;i<int(cars.size());++i){
        cars[i].lamps=profile.cfg.light==2;
        if(cars[i].loose>0)looseCars.push_back(i);
    }
}
void DriveGame::setView() {
    viewYaw=heading();viewPitch=drivingNow()?-.215f:-.15f;
    eyeHeight=center().z;viewDistance=0;turnIdle=0;zoom=0;
    updateCamera(.016f,{},true);
}
void DriveGame::updateCamera(float dt,const Input& in,bool snap) {
    if(gp.active()&&page!=Page::Photo){formulaCamera(dt,in,snap);return;}
    if(page==Page::Title){
        const Car& c=cars[world.lots.size()];
        const float sway=std::sin(uiTime*.118f);
        const V target=c.local(1.74f,-.22f,1.056f);
        camera.eye=c.local(6.07f+sway*.21f,-5.83f+sway*.15f,1.05f+.064f*std::sin(.144f*uiTime));
        const V delta=target-camera.eye;
        camera.yaw=delta.angle();camera.pitch=std::atan2(delta.z,delta.xy().length());
        camera.fov=28;
        return;
    }
    const bool photo=page==Page::Photo;
    const bool drivingCar=drivingNow();
    const float speed=drivingCar?std::abs(car().speed):hero.velocity.xy().length();
    const float sens=.0011f+.00032f*profile.cfg.sensitivity;
    viewYaw=wrap(viewYaw+in.dx*sens);
    viewPitch=clamp(viewPitch-in.dy*sens*(profile.cfg.invert?-1:1),photo?-1.49f:-1.18f,photo?1.09f:.49f);
    if(in.pressed(Action::Recenter)){viewYaw=heading();viewPitch=-.17f;zoom=0;}
    zoom=clamp(zoom-in.zoom*.59f,photo?-3.2f:-1.75f,photo?20.f:3.5f);
    if(std::abs(in.dx)+std::abs(in.dy)>1)turnIdle=0;
    else turnIdle+=dt;
    if(!photo&&turnIdle>(drivingCar?.85f:1.65f)){
        if(drivingCar&&(speed>.35f||flying())){
            const float reverse=car().speed<-1.15f&&!flying()?pi:0.f;
            viewYaw=turn(viewYaw,car().yaw+reverse+motor.turnRate*.14f+motor.slipAngle*.46f,follow(2.25f+sat(speed/12)*3,dt));
            const float tilt=flying()?(motor.mode==AirMode::Landing?-.55f:-.29f)+motor.vertical*.006f:-.195f+.57f*(car().pitch-.67f*car().dive);
            viewPitch=mix(viewPitch,tilt,follow(1.9f,dt));
        } else if(!drivingCar&&in.sprint&&in.forward>.35f&&!in.focus) {
            viewPitch=mix(viewPitch,-.134f,follow(1.45f,dt));
        }
    }
    const float a=drivingCar?1.f:0.f;
    const float transition=interaction()?(leaving?1-smooth(entryPhase):smooth(entryPhase)):a;
    const auto& focusCar=cars[entering>=0?entering:(drivingNow()?driving:0)];
    V pos=mix(hero.p,focusCar.p,transition);
    const float targetZ=pos.z;
    eyeHeight=(snap||std::abs(targetZ-eyeHeight)>3.5f)?targetZ:mix(eyeHeight,targetZ,follow(13,dt));
    carBounce*=std::exp(-10*dt);
    float bob=drivingCar?-.055f*motor.braking+focusCar.heave*.64f:std::sin(4*pi*stepPhase)*.021f*sat(speed/2);
    const bool pair=showNora()&&!in.focus&&!fight.active();
    // Ease over the shoulder on the island. Retain the wider composition at
    // the waterfall and preserve the car, focus, family and sparring cameras.
    const bool framed=!photo&&!assignment()&&!in.focus&&!pair&&!fight.active();
    const float street=framed?boulevard::weight(pos):0.f;
    const float quay=framed?maryah::weight(pos)*(1.f-street):0.f;
    const float height=mix(pair?1.18f:1.42f-.16f*street-.21f*quay,1.34f+.13f*(focusCar.spec().height-1.4f),transition);
    pos.z=eyeHeight+height+bob-carBounce;
    const float view=wrap(viewYaw+(in.lookBack?pi:0.f));
    const V axis=dir(view,viewPitch),side=dir(view).right();
    const float offset=(fight.active()?.59f:in.focus?.45f:.24f+.38f*street+.51f*quay)*(1-transition);
    const float pull=sat(speed/48.f);
    const float natural=mix(fight.active()?3.16f:in.focus?2.55f:pair?4.55f:3.78f+.2f*street-.49f*quay,6.65f+pull*1.1f+focusCar.deploy*1.49f,transition);
    const float distanceMode=cameraMode==0?0:(cameraMode==1?1.75f:-1.02f);
    const float targetDistance=clamp(natural+distanceMode+zoom,.55f,28);
    V focus=pos+side*(offset+transition*clamp(motor.turnRate*.42f,-.46f,.46f));
    float safe=targetDistance*world.cameraTrace(pos,focus-axis*targetDistance,.17f);
    // Keep the desks and the next doorway visible in tight interiors. Only
    // shift towards the shoulder when the whole camera path remains clear.
    if(!drivingCar&&!interaction()){
        const float tight=photo?0.f:smooth((2.65f-safe)/1.65f);
        if(tight>0){
            const V shoulder=focus+side*(.32f*tight);
            if(world.cameraTrace(pos,shoulder-axis*safe,.17f)>.995f)focus=shoulder;
        }
        for(float d=.55f;d<safe;d+=.19f) {
            V eye=focus-axis*d;
            if(hitCars(eye-up(.13f),.13f,.26f,-1)){safe=std::max(.38f,d-.18f);break;}
        }
    }
    if(viewDistance>safe||snap)viewDistance=safe;
    else viewDistance=mix(viewDistance,safe,follow(photo?12:6,dt));
    camera.eye=focus-axis*std::max(.26f,viewDistance);
    camera.yaw=view;camera.pitch=viewPitch;
    const float shake=motor.impact*.024f;
    camera.yaw+=shake*std::sin(71*worldClock);
    camera.pitch+=shake*std::cos(87*worldClock);
    float targetFov=photo?41.f:mix(in.focus?44.f:53.f+(in.sprint?3.f:0.f),53.f+pull*12.5f+1.4f*motor.load,transition);
    targetFov-=6.5f*street*(1-transition);
    if(!photo&&!drivingCar&&!interaction()&&!in.focus)
        targetFov+=12.f*smooth((2.65f-viewDistance)/1.65f);
    camera.fov=snap?targetFov:mix(camera.fov,targetFov,follow(6,dt));
}
}
