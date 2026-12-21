// Offscreen capture of the real game at fixed time steps. Movie mode writes bottom-up RGB to stdout.
// The driver only sends game controls. Scene changes cut between regular game locations.
#include "Checks.h"
#include "Showcase.h"
#include "Highlights.h"
#include "StreetReel.h"
#include "CompanionReel.h"
#include "IslandsReel.h"
#include "MarinaReel.h"
#include "Renderer.h"
#include "Mixer.h"
#include <SDL2/SDL.h>
#include <GL/glcorearb.h>
#include <iostream>
#include <filesystem>
#include <string>

using namespace test;
using std::string;
namespace fs=std::filesystem;

struct Capture {
    DriveGame game;
    Renderer renderer;
    Hud ui;
    Mixer mixer;
    int w=1280,h=720;
    static constexpr int rate=Showcase::rate;
    SDL_Window* win=nullptr;
    SDL_GLContext context=nullptr;
    fs::path folder;
    std::ofstream audio;
    std::vector<std::uint8_t> pixels;

    bool movie=false;
    void start(const string& dir,bool recording){
        folder=dir;movie=recording;fs::create_directories(folder);
        REQUIRE_GAME(!SDL_Init(SDL_INIT_VIDEO));
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,5);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
        win=SDL_CreateWindow("Tideline capture",0,0,w,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
        REQUIRE_GAME(win&&(context=SDL_GL_CreateContext(win))!=nullptr);
        SDL_GL_SetSwapInterval(0);
        renderer.load("Linux");
        REQUIRE_GAME(game.load(file("Islands"))&&game.loadWalks(Reader(file("Walks"))));
        REQUIRE_GAME(ui.load(Reader(file("Type"))));
        REQUIRE_GAME(mixer.load(Reader(file("Sound"))));
        pixels.resize(w*h*3);
        game.profile.cfg.quality=2;game.profile.cfg.music=5;
        if(movie)audio.open(folder/"sound.pcm",std::ios::binary);
    }
    template<class Reel> void frame(const Reel& reel,bool hud){
        const int count=reel.frames-1;
        const auto& samples=reel.samples;
        const string stage=reel.name;
        bool still=count%rate==rate/2;
        if(movie||still){
            renderer.draw(game,hud?ui.draw(game,w,h):Frame{},w,h);
            if(still){
                string path=std::to_string(10000+count).substr(1)+"-"+stage;
                renderer.capture((folder/(path+".ppm")).string(),w,h);
                std::cerr<<count/rate<<"s "<<stage<<" at "<<game.center().x<<","<<game.center().y<<","<<game.center().z<<" gate "<<game.race.next<<std::endl;
            }
            if(movie){
                glPixelStorei(GL_PACK_ALIGNMENT,1);
                glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
                REQUIRE_GAME(std::fwrite(pixels.data(),1,pixels.size(),stdout)==pixels.size());
                audio.write(reinterpret_cast<const char*>(samples.data()),sizeof(samples));
            }
        }
    }
    template<class Reel> void run(Reel reel){
        while(reel.advance(game,mixer)){
            if constexpr(!std::is_same_v<Reel,Showcase>)frame(reel,reel.hud);
            else frame(reel,true);
        }
        if(reel.error)throw std::runtime_error(string("Playthrough failed in ")+reel.name+" at "+reel.error);
        std::cerr<<"Finished "<<reel.frames<<" frames, "<<float(reel.frames)/rate<<" seconds."<<std::endl;
    }
    ~Capture(){
        if(context)SDL_GL_DeleteContext(context);
        if(win)SDL_DestroyWindow(win);
        SDL_Quit();
    }
};
int main(int argc,char** argv)try{
    std::cout.rdbuf(std::cerr.rdbuf());
    Capture capture;
    capture.start(argc>1?argv[1]:".work/stills",argc>2&&string(argv[2])=="movie");
    if(argc>3&&string(argv[3])=="collection")capture.run(Highlights{});
    else if(argc>3&&string(argv[3])=="streets")capture.run(StreetReel{});
    else if(argc>3&&string(argv[3])=="nora")capture.run(CompanionReel{});
    else if(argc>3&&string(argv[3])=="islands")capture.run(IslandsReel{});
    else if(argc>3&&string(argv[3])=="marina")capture.run(MarinaReel{});
    else capture.run(Showcase{});
}catch(const std::exception& ex){std::cerr<<ex.what()<<std::endl;return 1;}
