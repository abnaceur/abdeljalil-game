#include "Checks.h"
#include "DriveHUD.h"
#include "Mixer.h"
#include "RoadFX.h"
#include "Presentation.h"
#include <random>
using namespace test;
using A=td::Action;
using P=td::Page;

void checkFrame(Hud& ui,DriveGame& g,int w=1280,int h=720){
    const Frame& frame=ui.draw(g,w,h);
    size_t n=0;
    for(auto layer:frame.layers){
        REQUIRE_GAME(layer.texture>=0&&layer.texture<=2);
        REQUIRE_GAME(layer.count>0&&layer.count%3==0&&layer.first==int(n));
        n+=size_t(layer.count);
    }
    REQUIRE_GAME(n==frame.vertices.size()&&n<100000);
    if(g.page!=P::Photo)REQUIRE_GAME(n>0);
    for(const auto& v:frame.vertices){
        REQUIRE_GAME(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.u)&&std::isfinite(v.v));
        REQUIRE_GAME(std::abs(v.x)<w*3&&std::abs(v.y)<h*3);
    }
    for(auto& a:g.targets)REQUIRE_GAME(a.left<a.right&&a.top<a.bottom&&a.left>=-.001&&a.top>=-.001&&a.right<1.001&&a.bottom<1.001);
}
void menus(const Bytes& map,Hud& ui){
    DriveGame g;
    REQUIRE_GAME(g.load(map)&&g.page==P::Title&&g.rows()==10);
    auto key=[&](A buttonId){button(g,buttonId);};
    auto click=[&](int id){
        checkFrame(ui,g);
        Input in;
        bool found=false;
        for(const auto& box:g.targets)if(box.row==id){
            in.cursorX=(box.left+box.right)*.5f;in.cursorY=(box.top+box.bottom)*.5f;
            found=true;break;
        }
        REQUIRE_GAME(found);
        in.press(A::Click);in.mouseMoved=true;g.tick(.016f,in);
    };
    key(A::Up);REQUIRE_GAME(g.selected==9);
    key(A::Accept);REQUIRE_GAME(g.page==P::Quit);checkFrame(ui,g);
    key(A::Back);REQUIRE_GAME(g.page==P::Title&&g.selected==9&&!g.quit);
    click(4);REQUIRE_GAME(g.page==P::Settings);
    key(A::Left);REQUIRE_GAME(g.profile.cfg.sound==7);
    click(-30);REQUIRE_GAME(g.profile.cfg.sound==8);
    click(-21);REQUIRE_GAME(g.profile.cfg.music==3&&g.selected==1);
    for(int row=2;row<8;++row){click(-30-row);REQUIRE_GAME(g.selected==row);}
    REQUIRE_GAME(g.profile.cfg.quality==2&&g.profile.cfg.light==4&&g.profile.cfg.units==1&&g.profile.cfg.invert==1);
    click(-34);REQUIRE_GAME(g.profile.cfg.light==1);
    click(8);REQUIRE_GAME(g.page==P::Title);
    click(5);REQUIRE_GAME(g.page==P::Help);checkFrame(ui,g,1232,1080);
    key(A::Accept);click(1);REQUIRE_GAME(g.page==P::Events);
    key(A::Up);REQUIRE_GAME(g.selected==int(events.size())-1);checkFrame(ui,g,3440,1440);
    key(A::Back);click(0);
    REQUIRE_GAME(g.live()&&!g.race.active()&&g.available>=0);
    key(A::Map);REQUIRE_GAME(g.page==P::Map);checkFrame(ui,g,1300,1000);
    key(A::Down);int pin=g.selected;click(-4);
    REQUIRE_GAME(g.live()&&g.mapPin==pin&&distance(g.destination(),g.world.starts[pin].p)<.01f);
    key(A::Map);click(10);REQUIRE_GAME(g.currentPlace()==10&&g.mapPin<0);
    key(A::Photo);REQUIRE_GAME(g.page==P::Photo);
    V old=g.center(),cam=g.camera.eye;
    Input wheel;wheel.dx=530;wheel.zoom=-2;wheel.dy=50;
    g.tick(.1f,wheel);REQUIRE_GAME(g.center().x==old.x&&distance(cam,g.camera.eye)>.15f);
    ticks(g,246);REQUIRE_GAME(ui.draw(g,1600,900).vertices.empty());
    key(A::Back);key(A::Pause);REQUIRE_GAME(g.page==P::Pause);
    float clock=g.simTime;ticks(g,15);REQUIRE_GAME(g.simTime==clock);
    click(9);REQUIRE_GAME(g.page==P::Settings);
    key(A::Back);REQUIRE_GAME(g.page==P::Pause&&g.selected==9);
    click(11);REQUIRE_GAME(g.page==P::Title);
    click(0);REQUIRE_GAME(g.currentPlace()==10);
    key(A::Pause);click(12);click(1);REQUIRE_GAME(g.quit);
    std::puts("Keyboard, pointer, settings, navigation, pause, photo mode and quit passed.");
}

void movement(const Bytes& map,Hud& ui){
    DriveGame g;REQUIRE_GAME(g.load(map));
    for(int i=0;i<travelCount;++i){
        g.warp(i);ticks(g,10);checkFrame(ui,g);
        REQUIRE_GAME(g.currentPlace()==i&&g.hero.grounded);
    }
    REQUIRE_GAME(g.profile.discovered()==travelCount);
    g.startRoam();V start=g.center();
    Input run;run.forward=1;
    ticks(g,65,run);
    REQUIRE_GAME(g.hero.motion==Motion::Walk&&heard(g,Sfx::StepA)&&distance(start,g.center())>1.2f);
    run.sprint=true;ticks(g,44,run);
    REQUIRE_GAME(g.hero.motion==Motion::Run&&g.hero.velocity.length()>4.5f);
    run.holdJump=true;button(g,A::Jump);
    float height=g.hero.p.z;
    ticks(g,23,run);
    REQUIRE_GAME(!g.hero.grounded&&g.hero.p.z>height+.85f&&heard(g,Sfx::Jump));
    ticks(g,53,run);REQUIRE_GAME(g.hero.grounded&&heard(g,Sfx::Land));
    ticks(g,36);
    button(g,A::Wave);REQUIRE_GAME(g.hero.motion==Motion::Wave);
    Input aim;aim.focus=true;aim.steer=-1;ticks(g,15,aim);
    REQUIRE_GAME(g.hero.motion==Motion::Left);
    aim.steer=0;aim.forward=-1;ticks(g,15,aim);REQUIRE_GAME(g.hero.motion==Motion::Back);
    g.hero.p.z=-5;ticks(g,32);REQUIRE_GAME(g.hero.p.z>0&&heard(g,Sfx::Splash));
    g.startRoam();
    auto parked=g.available;
    button(g,A::Use);REQUIRE_GAME(g.interaction()&&heard(g,Sfx::Open));
    ticks(g,25);REQUIRE_GAME(g.cars[parked].door>.88f);
    ticks(g,43);REQUIRE_GAME(g.driving==parked&&heard(g,Sfx::Shut)&&heard(g,Sfx::Ignition));
    auto driver=HeroDraw(g);REQUIRE_GAME(driver.seated&&driver.pose.motion==Motion::Drive&&driver.scale>0);
    button(g,A::Lights);button(g,A::Horn);REQUIRE_GAME(g.car().lamps&&heard(g,Sfx::Horn));
    auto lights=g.car().lamps;button(g,A::Lights);REQUIRE_GAME(g.car().lamps!=lights);
    auto radio=g.music;button(g,A::Radio);REQUIRE_GAME(g.music!=radio);
    auto p=g.center();ticks(g,154,run);REQUIRE_GAME(g.car().speed>18&&distance(p,g.center())>22);
    button(g,A::Use);REQUIRE_GAME(g.drivingNow()&&!g.interaction());
    Input drift;drift.brake=true;drift.steer=1;ticks(g,17,drift);
    REQUIRE_GAME(g.motor.skid>.4f&&!g.marks.empty()&&!g.particles.empty());
    RoadFX effects;effects.gather(g);REQUIRE_GAME(!effects.triangles.empty()&&effects.triangles.size()%3==0);
    button(g,A::Recover);REQUIRE_GAME(g.drivingNow()&&std::abs(g.car().speed)<.1f&&g.marks.empty());
    Input reverse;reverse.forward=-1;ticks(g,52,reverse);
    REQUIRE_GAME(g.car().speed<-.5f&&g.motor.gear==-1);
    Input brake;brake.brake=true;ticks(g,53,brake);
    REQUIRE_GAME(std::abs(g.car().speed)<.1f);
    button(g,A::Use);ticks(g,55);REQUIRE_GAME(!g.drivingNow()&&g.hero.grounded);
    std::puts("20 starts, footsteps, run, jump, landing, strafe, recovery, doors, driving, drift, reverse and exit passed.");
}
void garage(const Bytes& map,Hud& ui){
    DriveGame g;REQUIRE_GAME(g.load(map));
    button(g,A::Down);button(g,A::Down);button(g,A::Accept);
    REQUIRE_GAME(g.page==P::Garage);
    checkFrame(ui,g);
    button(g,A::Back);REQUIRE_GAME(g.page==P::Title&&g.selected==2);
    g.startRoam();
    for(int k=0;k<int(models.size());++k){
        auto old=g.center();
        button(g,A::Garage);ticks(g,3);button(g,A::Back);
        REQUIRE_GAME(distance(g.center(),old)<.01f);
        button(g,A::Garage);
        while(g.selected!=k)button(g,A::Down);
        checkFrame(ui,g);button(g,A::Accept);
        REQUIRE_GAME(g.live()&&g.available>=0&&g.cars[g.available].kind==k);
        button(g,A::Use);ticks(g,60);
        REQUIRE_GAME(g.drivingNow()&&g.car().kind==k);
        button(g,A::Garage);button(g,A::Accept);
        REQUIRE_GAME(g.driving==int(g.world.lots.size())&&g.car().kind==k);
    }
    REQUIRE_GAME(g.profile.garage==garageMask);
    auto bytes=g.profile.encode();
    Profile restored;REQUIRE_GAME(restored.decode(bytes)&&restored.garage==garageMask);
    for(size_t i=0;i<bytes.size();++i){
        auto bad=bytes;bad[i]^=16;
        REQUIRE_GAME(!restored.decode(bad)&&restored.garage==garageMask);
    }
    {
        DriveGame recovered;
        auto bad=bytes;bad.pop_back();
        REQUIRE_GAME(recovered.load(map,bad,bytes)&&recovered.recovered&&recovered.dirty);
        REQUIRE_GAME(recovered.profile.encode()==bytes);
        recovered.startRoam();
        REQUIRE_GAME(!recovered.recovered&&recovered.toast=="Progress restored from backup");
    }
    {
        DriveGame primary;
        REQUIRE_GAME(primary.load(map,bytes,Profile{}.encode())&&!primary.recovered&&!primary.dirty);
        REQUIRE_GAME(primary.profile.encode()==bytes);
    }
    {
        DriveGame reset;
        REQUIRE_GAME(reset.load(map,{0,1},{2,3})&&!reset.recovered&&!reset.dirty);
        REQUIRE_GAME(reset.profile.encode()==Profile{}.encode());
    }
    std::puts("All garage deliveries, returns and save corruption checks passed.");
}
void audio(const Bytes& map){
    DriveGame g;REQUIRE_GAME(g.load(map));
    Mixer m;auto data=file("Sound");
    REQUIRE_GAME(m.load(Reader(data)));
    std::array<std::int16_t,512> buffer{};
    int peak=0;
    for(int i=0;i<2000;++i){
        if(i==300)g.startRoam();
        if(i==330)g.use();
        if(i==1650)g.pause();
        if(i%81==0)g.sound(Sfx((i/81)%int(Sfx::Size)));
        Input in;in.forward=1;
        g.tick(256.f/Mixer::hz,in);m.update(g);m.render(buffer.data(),256);
        for(auto v:buffer)peak=std::max(peak,std::abs(int(v)));
    }
    REQUIRE_GAME(peak>3000&&peak<=32100);
    g.profile.cfg.music=g.profile.cfg.sound=0;
    for(int i=0;i<750;++i){m.update(g);m.render(buffer.data(),256);}
    for(auto v:buffer)REQUIRE_GAME(std::abs(v)<3);
    std::printf("Sound bank, stereo mixer, mute and gain check passed. Peak %d/32767.\n",peak);
}
int main(){
    Bytes map=file("Islands");Hud ui;REQUIRE_GAME(ui.load(Reader(file("Type"))));
    menus(map,ui);movement(map,ui);garage(map,ui);audio(map);
    std::puts("Gameplay checks passed.");
}
