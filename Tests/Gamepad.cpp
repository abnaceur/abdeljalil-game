#include "Checks.h"
#include "Controls.h"

using namespace test;

// An in-process controller exercises SDL device discovery, button events,
// axis normalization and hot unplug, without touching the desktop or a save.
int main(){
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    REQUIRE_GAME(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)==0);
    auto* window=SDL_CreateWindow("Controller check",0,0,1280,720,SDL_WINDOW_HIDDEN);
    REQUIRE_GAME(window);
    const int index=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,
        SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
    REQUIRE_GAME(index>=0&&SDL_IsGameController(index));
    {
        Controls controls;
        controls.connect(index);
        REQUIRE_GAME(controls.pad);
        auto* joystick=SDL_GameControllerGetJoystick(controls.pad);
        DriveGame g;
        REQUIRE_GAME(g.load(file("Islands")));
        const auto axis=[&](SDL_GameControllerAxis input,Sint16 value){
            REQUIRE_GAME(SDL_JoystickSetVirtualAxis(joystick,input,value)==0);
        };
        const auto hold=[&](SDL_GameControllerButton input,bool down){
            REQUIRE_GAME(SDL_JoystickSetVirtualButton(joystick,input,down?SDL_PRESSED:SDL_RELEASED)==0);
        };
        const auto frame=[&](int count=1){
            Input result;
            for(int n=0;n<count;++n){
                SDL_JoystickUpdate();
                result=controls.poll(window,g,1.f/60.f);
                g.tick(1.f/60.f,result);
            }
            return result;
        };
        const auto tap=[&](SDL_GameControllerButton input){
            hold(input,true);auto result=frame();hold(input,false);frame();
            REQUIRE_GAME(result.pad);
            return result;
        };
        axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768);
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768);
        axis(SDL_CONTROLLER_AXIS_LEFTX,2400);
        REQUIRE_GAME(!frame(2).steer);
        axis(SDL_CONTROLLER_AXIS_LEFTX,0);
        tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        REQUIRE_GAME(g.page==Page::Title&&g.selected==1);
        for(int i=0;i<3;++i)tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        tap(SDL_CONTROLLER_BUTTON_A);
        REQUIRE_GAME(g.page==Page::Settings&&g.selected==0);
        for(int i=0;i<4;++i)tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        for(int id:{4,1,2,3,0}){
            tap(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
            REQUIRE_GAME(g.profile.cfg.light==id);
        }
        tap(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        REQUIRE_GAME(g.profile.cfg.light==3);
        tap(SDL_CONTROLLER_BUTTON_A);
        REQUIRE_GAME(g.profile.cfg.light==0);
        tap(SDL_CONTROLLER_BUTTON_B);
        REQUIRE_GAME(g.page==Page::Title&&g.selected==4);
        for(int i=0;i<4;++i)tap(SDL_CONTROLLER_BUTTON_DPAD_UP);
        tap(SDL_CONTROLLER_BUTTON_A);
        REQUIRE_GAME(g.live()&&g.usingPad&&g.available>=0);
        tap(SDL_CONTROLLER_BUTTON_Y);
        frame(56);
        REQUIRE_GAME(g.drivingNow());
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32767);
        REQUIRE_GAME(frame(122).forward>.98f&&g.car().speed>10);
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768);
        axis(SDL_CONTROLLER_AXIS_LEFTX,17000);
        auto turn=frame(3);
        REQUIRE_GAME(turn.steer>.36f&&turn.steer<.51f&&g.car().steer>0);
        axis(SDL_CONTROLLER_AXIS_LEFTX,0);
        REQUIRE_GAME(tap(SDL_CONTROLLER_BUTTON_RIGHTSTICK).pressed(Action::Horn));
        tap(SDL_CONTROLLER_BUTTON_DPAD_LEFT);REQUIRE_GAME(g.car().lamps);
        tap(SDL_CONTROLLER_BUTTON_DPAD_UP);REQUIRE_GAME(!g.music);
        tap(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);REQUIRE_GAME(g.radio.song==1&&g.live()&&g.music);
        axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT,32767);
        REQUIRE_GAME(frame().forward<-.98f);
        axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768);
        hold(SDL_CONTROLLER_BUTTON_X,true);REQUIRE_GAME(frame(190).brake);
        hold(SDL_CONTROLLER_BUTTON_X,false);frame();
        REQUIRE_GAME(std::abs(g.car().speed)<.25f);
        tap(SDL_CONTROLLER_BUTTON_Y);frame(60);
        REQUIRE_GAME(!g.drivingNow());
        axis(SDL_CONTROLLER_AXIS_LEFTY,-32768);frame(29);
        REQUIRE_GAME(g.hero.motion==Motion::Walk);
        hold(SDL_CONTROLLER_BUTTON_A,true);frame(19);
        REQUIRE_GAME(g.hero.motion==Motion::Run);
        hold(SDL_CONTROLLER_BUTTON_X,true);frame(18);
        REQUIRE_GAME(!g.hero.grounded);
        hold(SDL_CONTROLLER_BUTTON_X,false);hold(SDL_CONTROLLER_BUTTON_A,false);
        axis(SDL_CONTROLLER_AXIS_LEFTY,0);frame(64);
        REQUIRE_GAME(g.hero.grounded);
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32767);
        REQUIRE_GAME(frame().pressed(Action::Strike)&&g.hero.motion==Motion::Jab);
        REQUIRE_GAME(!frame(36).pressed(Action::Strike)&&g.hero.motion==Motion::Guard);
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768);frame();
        tap(SDL_CONTROLLER_BUTTON_B);REQUIRE_GAME(g.hero.motion==Motion::Kick&&g.live());
        frame(53);
        axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT,32767);frame(13);REQUIRE_GAME(g.hero.motion==Motion::Cover);
        axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768);frame(22);
        axis(SDL_CONTROLLER_AXIS_RIGHTX,24000);REQUIRE_GAME(frame().dx>8);
        axis(SDL_CONTROLLER_AXIS_RIGHTX,0);
        tap(SDL_CONTROLLER_BUTTON_BACK);REQUIRE_GAME(g.page==Page::Map);
        frame(14);
        axis(SDL_CONTROLLER_AXIS_LEFTX,29000);frame(6);
        REQUIRE_GAME(g.selected==12&&g.mapTab()==1);
        axis(SDL_CONTROLLER_AXIS_LEFTX,0);frame();
        axis(SDL_CONTROLLER_AXIS_LEFTY,30000);frame(6);
        REQUIRE_GAME(g.selected==13);
        axis(SDL_CONTROLLER_AXIS_LEFTY,0);frame();
        tap(SDL_CONTROLLER_BUTTON_Y);REQUIRE_GAME(g.mapPin==13);
        tap(SDL_CONTROLLER_BUTTON_B);REQUIRE_GAME(g.live());
        tap(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);REQUIRE_GAME(g.page==Page::Photo);
        REQUIRE_GAME(tap(SDL_CONTROLLER_BUTTON_X).pressed(Action::Snapshot));
        tap(SDL_CONTROLLER_BUTTON_B);REQUIRE_GAME(g.live());
        tap(SDL_CONTROLLER_BUTTON_START);REQUIRE_GAME(g.page==Page::Pause);
        for(int i=0;i<7;++i)tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        tap(SDL_CONTROLLER_BUTTON_A);
        REQUIRE_GAME(g.showNora()&&g.page==Page::Pause);
        tap(SDL_CONTROLLER_BUTTON_DPAD_UP);
        tap(SDL_CONTROLLER_BUTTON_A);
        REQUIRE_GAME(g.page==Page::PinPoint&&g.selected==13);
        tap(SDL_CONTROLLER_BUTTON_Y);
        REQUIRE_GAME(g.pinpoint.custom);
        tap(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        REQUIRE_GAME(g.pinpoint.span==chartSpan/2);
        const auto cursor=g.pinpoint.cursor;
        axis(SDL_CONTROLLER_AXIS_LEFTX,25000);frame(4);
        REQUIRE_GAME(g.pinpoint.cursor.x>cursor.x);
        axis(SDL_CONTROLLER_AXIS_LEFTX,0);
        tap(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        REQUIRE_GAME(g.pinpoint.span==chartSpan);
        tap(SDL_CONTROLLER_BUTTON_Y);
        tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        tap(SDL_CONTROLLER_BUTTON_A);
        REQUIRE_GAME(g.live()&&g.profile.lastPlace==14&&g.showNora()&&g.mapPin==-1);
        tap(SDL_CONTROLLER_BUTTON_START);
        tap(SDL_CONTROLLER_BUTTON_START);REQUIRE_GAME(g.live());
        g.startRoam();
        g.profile.garage|=1u<<12;
        button(g,Action::Garage);
        for(size_t n=0;n<models.size()&&g.selected!=12;++n)tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        tap(SDL_CONTROLLER_BUTTON_A);
        REQUIRE_GAME(g.live()&&g.drivingNow()&&g.car().spec().canFly());
        REQUIRE_GAME(tap(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER).pressed(Action::Flight));
        frame(167);
        REQUIRE_GAME(g.flying()&&g.motor.mode==AirMode::Cruise&&g.nora.seated);
        const float hover=g.center().z;
        hold(SDL_CONTROLLER_BUTTON_A,true);
        REQUIRE_GAME(frame(80).sprint&&g.motor.vertical>15.f);
        hold(SDL_CONTROLLER_BUTTON_A,false);frame(40);
        const float apex=g.center().z;
        REQUIRE_GAME(apex>hover+18&&std::abs(g.motor.vertical)<.01f);
        hold(SDL_CONTROLLER_BUTTON_B,true);
        REQUIRE_GAME(frame(61).descend&&g.motor.vertical< -11.f);
        hold(SDL_CONTROLLER_BUTTON_B,false);frame(40);
        REQUIRE_GAME(g.center().z<apex-12.f&&std::abs(g.motor.vertical)<.01f&&g.flying());
        tap(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);frame(250);
        REQUIRE_GAME(!g.flying()&&g.live()&&g.drivingNow());
        tap(SDL_CONTROLLER_BUTTON_START);
        for(int i=0;i<8;++i)tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        tap(SDL_CONTROLLER_BUTTON_A);REQUIRE_GAME(g.page==Page::Missions);
        tap(SDL_CONTROLLER_BUTTON_A);REQUIRE_GAME(g.page==Page::Formula);
        tap(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);tap(SDL_CONTROLLER_BUTTON_A);
        REQUIRE_GAME(g.gp.active()&&g.car().kind==firstFormula+1&&!g.showNora());
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32767);
        hold(SDL_CONTROLLER_BUTTON_A,true);frame(319);
        REQUIRE_GAME(g.car().speed>14&&g.gp.field[0].boosting);
        hold(SDL_CONTROLLER_BUTTON_A,false);
        tap(SDL_CONTROLLER_BUTTON_Y);REQUIRE_GAME(!g.profile.tournament.assist&&g.drivingNow());
        tap(SDL_CONTROLLER_BUTTON_BACK);REQUIRE_GAME(g.gp.fullMap);
        tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);REQUIRE_GAME(g.gp.reset>1);
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768);
        REQUIRE_GAME(SDL_JoystickDetachVirtual(index)==0);
        frame(2);
        REQUIRE_GAME(g.page==Page::Pause);
    }
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::puts("Virtual controller passed. Menu, time of day, movement, sparring, driving, Nora, Pin Point, radio, flight, auto-landing, map, photo, Formula racing, pause and unplug.");
}
