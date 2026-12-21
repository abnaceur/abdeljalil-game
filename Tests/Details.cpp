// Render the in-game assets through the same renderer as the desktop build.
#include "Checks.h"
#include "StreetSetup.h"
#include "Renderer.h"
#include <SDL2/SDL.h>
#include <filesystem>
#include <string>
using namespace test;
using std::string;
int main(int argc,char** argv){
    REQUIRE_GAME(argc>=2);
    std::filesystem::create_directories(argv[1]);
    const string mode=argc>2?argv[2]:"all";
    const int w=mode=="album"?1920:1440,h=w*9/16;
    REQUIRE_GAME(!SDL_Init(SDL_INIT_VIDEO));
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,5);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window=SDL_CreateWindow("Tideline details",0,0,w,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    REQUIRE_GAME(window);
    auto context=SDL_GL_CreateContext(window);
    REQUIRE_GAME(context);
    SDL_GL_SetSwapInterval(0);
    {
        DriveGame g;Hud ui;Renderer renderer;
        renderer.load("Linux");
        REQUIRE_GAME(g.load(file("Islands"))&&g.loadWalks(Reader(file("Walks")))&&ui.load(Reader(file("Type"))));
        g.startRoam();g.profile.cfg.quality=2;
        auto shot=[&](string key,bool hud=false){
            renderer.draw(g,hud?ui.draw(g,w,h):Frame{},w,h);
            renderer.capture(string(argv[1])+"/"+key+".ppm",w,h);
            std::fprintf(stderr,"Captured %s\n",key.c_str());
        };
        auto look=[&](V p,V target,float fov){
            V d=target-p;
            g.camera={p,d.angle(),std::atan2(d.z,d.xy().length()),fov};
        };
        if(mode=="islands"){
            g.setCompanion(true);
            for(int place:{0,54,66,77,78}){
                g.menu(Page::PinPoint,place);
                shot("map-"+std::to_string(place),true);
                if(place==66){
                    Input zoom;zoom.zoom=-1;
                    for(int k=0;k<4;++k)g.tick(.02f,zoom);
                    shot("region",true);
                }
                button(g,Action::Back);
            }
            for(int id=districtStart;id<placeCount;++id){
                g.menu(Page::PinPoint,id);
                button(g,Action::Accept);
                REQUIRE_GAME(g.live()&&g.profile.lastPlace==id);
                ticks(g,21);
                shot("landmark-"+std::to_string(id),true);
            }
            for(int id:{54,68,77,81,89,5}){
                g.profile.cfg.light=2;
                g.startRoam(id);ticks(g,21);
                shot("night-"+std::to_string(id),true);
            }
        }else if(mode=="companion"){
            REQUIRE_GAME(g.load(file("Islands"))&&g.loadWalks(Reader(file("Walks"))));
            g.profile.cfg.quality=2;
            g.setCompanion(true);ticks(g,60);g.selected=7;
            shot("title-nora",true);
            g.startRoam();ticks(g,14);shot("both",true);
            g.pause();g.selected=7;shot("companion",true);
            g.menu(Page::PinPoint,13);shot("pin-point",true);
            button(g,Action::Use);Input zoom;zoom.zoom=1;
            for(int i=0;i<4;++i)g.tick(.016f,zoom);
            shot("pin-zoom",true);
            button(g,Action::Accept);
            g.startRoam(1);ticks(g,8);
            const auto closeup=[&](float angle,string name){
                auto& a=g.nora.actor;
                const V mid=a.p+up(.455f);
                look(mid+dir(a.yaw+angle)*1.83f+up(.19f),mid,32);
                shot(name);
            };
            for(int level:{2,1,0}){
                g.profile.cfg.quality=level;
                closeup(-.3f,"nora-"+std::to_string(level));
            }
            g.profile.cfg.quality=2;
            button(g,Action::Wave);ticks(g,66);
            closeup(.15f,"nora-wave");
            const V mid=(g.hero.p+g.nora.actor.p)*.5f+up(.99f);
            look(mid+dir(g.hero.yaw+.32f)*3.58f+up(.27f),mid,36);
            shot("pair");
            Input move;move.forward=1;move.sprint=true;
            ticks(g,51,move);shot("following",true);
            closeup(.52f,"running");
            g.startRoam();
            button(g,Action::Use);
            for(int k=0;k<180&&g.interaction();++k){
                ticks(g,1);
                if(k%15==0){
                    const auto& c=g.cars[g.ride()];
                    look(c.local(-4.35f,4.0f,1.98f),c.local(-.6f,.24f,.72f),32);
                    shot("boarding-"+std::to_string(k));
                }
            }
            REQUIRE_GAME(g.drivingNow()&&g.nora.seated);
            auto& c=g.car();
            look(c.local(2.62f,1.21f,1.23f),c.local(0,0,.89f),21);
            shot("passenger");
            look(c.local(1.08f,2.96f,1.38f),c.local(.12f,.26f,.76f),25);
            shot("passenger-side");
            c.door=1;c.openSide=1;
            look(c.local(.15f,1.79f,.79f),c.local(.03f,.4f,.69f),39);
            shot("passenger-open");
            c.door=0;
            ticks(g,60,move);shot("drive",true);
        }else if(mode=="faces"){
            for(unsigned style:{13,14,20,25,27,57,213,95,81594,323084,2199167,4234211}){
                pairUp(g,1.4f,style);ticks(g,11);
                const auto& walker=g.people.front();
                V face=walker.p+up(1.55f);
                look(face+dir(walker.yaw+.36f)*1.25f+up(.081f),face,31);
                shot("citizen-"+std::to_string(style));
            }
        }else if(mode=="streets"){
            auto snap=[&](string label,bool hud=false){
                const V forward=dir(g.hero.yaw);
                V center=(g.hero.p+g.people.front().p)*.5f+up(.99f);
                look(center-forward.right()*3.65f+forward*.65f+up(.21f),center,38);
                shot(label,hud);
            };
            shot("start",true);
            for(int style:{13,14,20,25,27,57}){
                pairUp(g,1.4f,style);ticks(g,9);
                V face=g.people.front().p+up(1.18f);
                look(face-dir(g.hero.yaw)*2.4f+dir(g.hero.yaw).right()*1.21f+up(.24f),face,36);
                shot("citizen-"+std::to_string(style));
            }
            pairUp(g);button(g,Action::Wave);ticks(g,64);snap("wave");
            pairUp(g);button(g,Action::Strike);ticks(g,9);snap("jab",true);
            ticks(g,10);button(g,Action::Strike);ticks(g,24);snap("cross");
            ticks(g,26);button(g,Action::Kick);ticks(g,21);snap("kick",true);
            ticks(g,32);snap("fall");ticks(g,110);snap("rise");
            pairUp(g);button(g,Action::Strike);ticks(g,32);Input block;block.focus=true;
            ticks(g,31,block);snap("windup",true);ticks(g,20,block);snap("cover");
            ticks(g,10,block);shot("guard",true);
            atWheel(g);ticks(g,90);shot("radio",true);
            for(int i=0;i<5;++i){
                button(g,Action::Time);
                shot(td::daylight[g.profile.cfg.light]);
            }
            button(g,Action::Next);shot("next",true);
            g.menu(Page::Help);shot("help",true);g.resume();
            g.menu(Page::Settings,4);shot("options",true);g.resume();
            int vehicle=approachCar(g,17.f,pi*.5f,.89f);
            ticks(g,9);
            look(g.car().local(-3.f,-7.2f,2.57f),(g.car().p+g.cars[vehicle].p)*.5f+up(.78f),41);
            shot("contact");
            approachPerson(g,12);
            ticks(g,19);
            look(g.car().local(4.8f,-5.1f,1.8f),g.car().local(1.95f,0,.95f),41);
            shot("bump");
        }else if(mode=="hero"){
            g=DriveGame{};
            REQUIRE_GAME(g.load(file("Islands"))&&g.loadWalks(Reader(file("Walks"))));g.profile.cfg.quality=2;
            ticks(g,6);shot("title",true);
            g.startRoam();g.profile.cfg.traffic=0;ticks(g,20);shot("walk",true);
            auto portrait=[&](float angle,float distance,float level,float fov){
                const auto target=g.hero.p+up(level);
                look(target+dir(g.hero.yaw+angle)*distance+up(.014f),target,fov);
            };
            portrait(.2f,1.32f,1.58f,26);shot("portrait");
            portrait(-.5f,4.4f,.94f,29);shot("suit");
            Input wave;wave.press(Action::Wave);ticks(g,1,wave);ticks(g,57);
            portrait(-.35f,3,1.23f,33);shot("wave");
            for(int model:{0,1,5,8,9,11,12}){
                g.startRoam();g.cars[g.world.lots.size()].kind=model;
                button(g,Action::Use);ticks(g,82);REQUIRE_GAME(g.drivingNow());
                const auto& c=g.car();
                look(c.local(1.13f,-3.2f,1.29f),c.local(.06f,-.41f,c.spec().tallRoof()?1.15f:.88f),33);
                shot("car-"+std::to_string(model));
            }
        }
        if(mode=="album"){
            g.profile.cfg.traffic=0;
            for(int stop:{8,7,3}){
                const int k=stop==8?0:stop==7?1:5;
                const auto& e=g.world.entrances[k];
                const string title=k==0?"reception":k==1?"boutik":"galleria";
                g.profile.cfg.light=k==1?2:0;
                g.startRoam(stop);
                ticks(g,3);g.hero.fade=0;
                look(e.position(k==5?25:19,k==0?7.3f:-4.7f,2.09f),e.position(-1.5f,0,k==5?7.5f:4.45f),45);
                shot(title+"-outside");
                Input walk;walk.forward=1;walk.sprint=true;
                g.hero.fade=1;
                for(int i=0;i<185&&e.local(g.hero.p).x>.85f;++i)ticks(g,1,walk);
                ticks(g,60);
                REQUIRE_GAME(g.doors[k].open>.98f);
                look(e.position(8.2f,2.03f,1.67f),e.position(-1.46f,-.59f,2.35f),41);
                shot(title+"-approach");
                g.hero.fade=0;
                look(e.position(5.51f,k==0?-.27f:.45f,1.64f),e.position(-1.25f,0,2.004f),45);
                shot(title);
            }
            g.profile.cfg.light=0;g.startRoam();
            button(g,Action::Garage);
            for(int k:{8,9,10,11,12,13}){
                while(g.selected!=k)button(g,Action::Down);
                g.pageTime=.35f;ticks(g,1);shot("garage-"+std::to_string(k),true);
            }
            button(g,Action::Up);g.profile.garage|=1u<<12;button(g,Action::Accept);
            button(g,Action::Flight);ticks(g,158);Input climb;climb.sprint=true;climb.forward=1;
            ticks(g,194,climb);climb.sprint=false;climb.steer=.23f;ticks(g,19,climb);
            REQUIRE_GAME(g.flying());
            shot("pilot",true);
            const auto& c=g.car();
            look(c.local(-6.33f,5.17f,2.18f),c.p+up(.83f),35);g.profile.cfg.light=1;
            shot("air");
            g.profile.cfg.light=2;shot("night-air");
        }
        if(mode=="all"||mode=="doors"){
            int n=0;
            for(const auto& site:g.world.entrances){
                string key="site"+std::to_string(n++);
                V f=site.outward(),s=f.right();
                g.profile.cfg.light=0;
                g.warp(n==1?8:n==2?7:3);
                ticks(g,3);
                if(n<4)shot(key+"-entry",true);
                g.hero.fade=0;
                look(site.p+f*16+s*2.8f+up(2),site.p+up(3),43);shot(key);
                look(site.p+f*28-s*6.f+up(3.25f),site.p+up(7.25f),48);shot(key+"-far");
                look(site.p+f*8.5f+up(1.76f),site.p+up(1.86f),50);shot(key+"-near");
                g.profile.cfg.light=2;shot(key+"-night");
                g.profile.cfg.light=0;
                g.hero.p=site.position(1.5f);
                ticks(g,55);g.hero.fade=0;
                look(site.position(4.05f,.37f,1.63f),site.position(-2.1f,0,1.57f),58);shot(key+"-open");
                look(site.position(-.4f,-.25f,1.61f),site.position(-2.56f,0,1.538f),68);shot(key+"-inside");
            }
        }
        if(mode=="all"||mode=="cars"){
            g.profile.cfg.light=0;
            g.startRoam();
            button(g,Action::Garage);
            for(int k=8;k<int(models.size());++k){
                while(g.selected!=k)button(g,Action::Down);
                g.pageTime=.12f;ticks(g,1);
                auto key="car"+std::to_string(k);
                shot(key,true);
                g.pageTime=8.43f;ticks(g,1);
                shot(key+"-side");
                g.pageTime=15.f;ticks(g,1);
                shot(key+"-rear");
            }
            button(g,Action::Back);
            for(int k:{12,13}){
                auto key="fly"+std::to_string(k);
                g.startRoam();g.profile.garage|=1u<<k;
                button(g,Action::Garage);
                while(g.selected!=k)button(g,Action::Down);
                button(g,Action::Accept);
                button(g,Action::Flight);ticks(g,160);
                REQUIRE_GAME(g.flying());
                Input in;in.sprint=true;in.forward=1;
                ticks(g,199,in);
                in.sprint=false;in.steer=.24f;ticks(g,21,in);
                shot(key+"-pilot",true);
                look(g.car().local(6,-5.4f,2.43f),g.car().p+up(.7f),30);
                shot(key+"-sky");
                g.profile.cfg.light=1;
                look(g.car().local(-6,4.69f,1.83f),g.car().p+up(.8f),33);shot(key+"-dusk");
                g.profile.cfg.light=2;shot(key+"-night");
                g.profile.cfg.light=0;
            }
        }
    }
    SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();
}
