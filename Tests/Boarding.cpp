// Check the poses presented to both renderers, including the passenger door
// and the change of control at the exact end of each animation.
#include "Checks.h"
#include "Renderer.h"
#include <SDL2/SDL.h>
#include <filesystem>

using namespace test;

int main(int argc,char** argv){
    constexpr int w=640,h=360;
    SDL_Window* window=nullptr;
    SDL_GLContext context=nullptr;
    std::unique_ptr<Renderer> renderer;
    if(argc>1){
        std::filesystem::create_directories(argv[1]);
        REQUIRE_GAME(!SDL_Init(SDL_INIT_VIDEO));
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,5);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
        window=SDL_CreateWindow("Door check",0,0,w,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
        REQUIRE_GAME(window&&(context=SDL_GL_CreateContext(window)));
        renderer=std::make_unique<Renderer>();
        renderer->load("Linux");
    }
    DriveGame game;
    REQUIRE_GAME(game.load(file("Islands"))&&game.loadWalks(Reader(file("Walks"))));
    game.profile.cfg.traffic=0;
    game.profile.cfg.quality=2;
    const int id=int(game.world.lots.size());
    float maxStep=0,maxTurn=0,maxResize=0;
    for(int model=0;model<int(models.size());++model)for(int side:{-1,1}){
        game.startRoam();
        auto& car=game.cars[id];
        car.kind=model;
        game.hero.p=car.local(.13f,1.55f*side);
        game.hero.p.z=game.world.floor(game.hero.p+up(.4f));
        game.hero.yaw=car.yaw;
        ticks(game,2);
        REQUIRE_GAME(game.available==id);
        for(int out:{0,1}){
            // A parking obstruction on the driver's side makes him leave
            // through the other door, just as in a tight parking bay.
            if(out&&side>0){
                auto& obstacle=game.cars[0];obstacle=car;
                obstacle.p=car.local(0,-1.92f);
            }
            HeroDraw last(game);
            float lastPhase=0;
            int blends=0,shot=0;
            for(int n=0;n<138;++n){
                Input input;
                if(n==0)input.press(Action::Use);
                game.tick(1.f/120.f,input);
                if(n==0)REQUIRE_GAME(game.interaction()&&car.openSide==side);
                HeroDraw now(game);
                maxStep=std::max(maxStep,distance(last.base.origin,now.base.origin));
                maxTurn=std::max(maxTurn,distance(last.base.front,now.base.front));
                maxResize=std::max(maxResize,std::abs(last.scale-now.scale));
                REQUIRE_GAME(now.pose.fade>.99f&&now.scale>.1f&&now.base.origin.finite());
                REQUIRE_GAME(std::abs(now.base.front.dot(now.base.top))<.0001f);
                if(now.pose.motion==Motion::Drive&&now.pose.blend>.01f&&now.pose.blend<.99f)++blends;
                const float phase=game.interaction()?game.entryPhase:1;
                if(renderer&&shot<8){
                    const float enter[]={.01f,.31f,.42f,.49f,.56f,.63f,.76f,1.f};
                    const float leave[]={.01f,.21f,.32f,.42f,.48f,.57f,.68f,1.f};
                    const float key=(out?leave:enter)[shot];
                    if(phase>=key&&lastPhase<key){
                        const V eye=car.local(-1.95f,side*5.26f,1.65f);
                        const V target=car.local(.13f,side*.68f,.98f);
                        const V d=target-eye;
                        game.camera.eye=eye;game.camera.yaw=d.angle();
                        game.camera.pitch=std::atan2(d.z,d.xy().length());game.camera.fov=27;
                        renderer->draw(game,{},w,h);
                        char name[64];
                        std::snprintf(name,sizeof(name),"%d-%c-%d-%d.png",model,side<0?'L':'R',out,shot++);
                        renderer->photograph((std::filesystem::path(argv[1])/name).string(),w,h);
                    }
                }
                lastPhase=phase;last=now;
            }
            REQUIRE_GAME(blends>=20&&!game.interaction()&&game.drivingNow()==!out);
            if(renderer)REQUIRE_GAME(shot==8);
        }
    }
    std::printf("Door poses at 120 Hz, max step %.4f m, direction change %.4f, scale change %.4f.\n",maxStep,maxTurn,maxResize);
    REQUIRE_GAME(maxStep<.14f&&maxTurn<.22f&&maxResize<.04f);
    std::puts("Continuous entry and exit through both sides of every vehicle passed.");
    if(context){
        renderer.reset();SDL_GL_DeleteContext(context);SDL_DestroyWindow(window);SDL_Quit();
    }
}
