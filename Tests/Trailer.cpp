// Cinematic trailer capture. Renders the scripted reel in Trailer.h with the
// OpenGL companion renderer at a fixed step. Movie mode writes bottom-up RGB
// frames to stdout, game sound to sound.pcm, the title theme to music.pcm and
// shot timings to timeline.tsv. Stills mode writes one PPM a second instead.
#include "Checks.h"
#include "Trailer.h"
#include "Renderer.h"
#include "Mixer.h"
#include <SDL2/SDL.h>
#include <GL/glcorearb.h>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>

using namespace test;
using std::string;
namespace fs=std::filesystem;

namespace {
// Smooth value noise for the closing cloud layer.
struct Noise {
    std::array<float,256*256> grid{};
    Noise(){
        unsigned x=2463534242u;
        for(auto& v:grid){x^=x<<13;x^=x>>17;x^=x<<5;v=float(x&0xffff)/65535.f;}
    }
    float at(int i,int j) const {return grid[(j&255)*256+(i&255)];}
    float value(float x,float y) const {
        const int i=int(std::floor(x)),j=int(std::floor(y));
        float fx=x-i,fy=y-j;
        fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);
        const float a=at(i,j),b=at(i+1,j),c=at(i,j+1),d=at(i+1,j+1);
        return a+(b-a)*fx+(c-a)*fy+(a-b-c+d)*fx*fy;
    }
    float fbm(float x,float y) const {
        float sum=0,amp=.5f;
        for(int k=0;k<5;++k){sum+=amp*value(x,y);x=x*2.03f+17.3f;y=y*2.03f-9.1f;amp*=.5f;}
        return sum/.97f;
    }
};
}

struct Capture {
    DriveGame game,theme;
    Renderer renderer;
    Hud ui;
    Mixer mixer,music;
    int w=1920,h=1080;
    SDL_Window* win=nullptr;
    SDL_GLContext context=nullptr;
    fs::path folder;
    std::ofstream audio,score,timeline;
    std::vector<std::uint8_t> pixels,previous;
    std::vector<float> cover;
    Noise noise;
    int fade=0,fadeLength=0;
    float cloudClock=0;
    bool movie=false;

    void start(const string& dir,bool recording){
        folder=dir;movie=recording;fs::create_directories(folder);
        REQUIRE_GAME(!SDL_Init(SDL_INIT_VIDEO));
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,5);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
        win=SDL_CreateWindow("Tideline trailer",0,0,w,h,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
        REQUIRE_GAME(win&&(context=SDL_GL_CreateContext(win))!=nullptr);
        SDL_GL_SetSwapInterval(0);
        renderer.load("Linux");
        REQUIRE_GAME(game.load(file("Islands"))&&game.loadWalks(Reader(file("Walks"))));
        REQUIRE_GAME(theme.load(file("Islands")));
        REQUIRE_GAME(ui.load(Reader(file("Type"))));
        REQUIRE_GAME(mixer.load(Reader(file("Sound"))));
        REQUIRE_GAME(music.load(Reader(file("Sound"))));
        // The title screen plays the Island Breeze theme. Keep its shore quiet.
        theme.profile.cfg.music=10;theme.profile.cfg.sound=0;
        pixels.resize(size_t(w)*h*3);previous=pixels;
        if(movie){
            audio.open(folder/"sound.pcm",std::ios::binary);
            score.open(folder/"music.pcm",std::ios::binary);
        }
        timeline.open(folder/"timeline.tsv");
    }
    void crossfade(){
        if(fade>=fadeLength)return;
        const float k=float(fade+1)/(fadeLength+1);
        const float a=k*k*(3-2*k);
        for(size_t i=0;i<pixels.size();++i)pixels[i]=std::uint8_t(previous[i]+(pixels[i]-previous[i])*a+.5f);
        ++fade;
    }
    void paintClouds(float amount){
        if(amount<=0)return;
        cloudClock+=1.f/Trailer::rate;
        // Quarter resolution density, then a bilinear upsample.
        const int cw=w/4+1,ch=h/4+1;
        cover.resize(size_t(cw)*ch*2);
        const float zoom=1.f/(1+cloudClock*.22f);
        const float threshold=1.02f-amount*1.12f;
        for(int y=0;y<ch;++y)for(int x=0;x<cw;++x){
            // Rows are bottom-up. Clouds rush towards the camera from the centre.
            const float u=(float(x)/cw-.5f)*1.78f,v=float(y)/ch-.5f;
            const float sx=u*zoom*3.2f+cloudClock*.05f,sy=v*zoom*3.2f-cloudClock*.12f;
            const float n=noise.fbm(sx+40,sy+40);
            const float edge=n-threshold+.16f*(1-std::min(1.f,std::sqrt(u*u+v*v)*1.4f))*amount;
            const float d=std::clamp(edge/.18f,0.f,1.f);
            cover[(size_t(y)*cw+x)*2]=d*d*(3-2*d);
            cover[(size_t(y)*cw+x)*2+1]=noise.fbm(sx*1.7f+3,sy*1.7f-5);
        }
        for(int y=0;y<h;++y){
            const float fy=float(y)/4;const int y0=std::min(int(fy),ch-2);const float ty=fy-y0;
            for(int x=0;x<w;++x){
                const float fx=float(x)/4;const int x0=std::min(int(fx),cw-2);const float tx=fx-x0;
                auto sample=[&](int c){
                    const float a=cover[(size_t(y0)*cw+x0)*2+c],b=cover[(size_t(y0)*cw+x0+1)*2+c];
                    const float d=cover[(size_t(y0+1)*cw+x0)*2+c],e=cover[(size_t(y0+1)*cw+x0+1)*2+c];
                    return (a+(b-a)*tx)+((d+(e-d)*tx)-(a+(b-a)*tx))*ty;
                };
                const float d=sample(0);
                if(d<=0)continue;
                const float shade=sample(1);
                const float light=.82f+.2f*shade+.06f*float(y)/h;
                const float rgb[3]={252*light,244*light,238*light};
                std::uint8_t* px=&pixels[(size_t(y)*w+x)*3];
                for(int c=0;c<3;++c)px[c]=std::uint8_t(std::clamp(px[c]+(rgb[c]-px[c])*d,0.f,255.f));
            }
        }
    }
    void frame(const Trailer& reel,int index){
        if(reel.newShot){
            const auto& shot=Trailer::shots[reel.section];
            timeline<<index<<'\t'<<shot.name<<'\t'<<shot.title<<'\t'<<shot.subtitle<<'\n';
            timeline.flush();
            std::cerr<<index/Trailer::rate<<"s "<<shot.name<<" at "<<game.center().x<<","<<game.center().y<<","<<game.center().z<<std::endl;
            if(movie&&reel.blend>0&&index>0){fade=0;fadeLength=reel.blend;previous=pixels;}
        }
        const bool still=index%Trailer::rate==Trailer::rate/2;
        if(!movie&&!still&&!(reel.newShot&&reel.blend))return;
        renderer.draw(game,Frame{},w,h);
        glPixelStorei(GL_PACK_ALIGNMENT,1);
        glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
        crossfade();
        paintClouds(reel.clouds);
        if(still){
            const string path=std::to_string(10000+index).substr(1)+"-"+reel.name+".ppm";
            std::ofstream out(folder/path,std::ios::binary);
            out<<"P6\n"<<w<<' '<<h<<"\n255\n";
            for(int y=h-1;y>=0;--y)out.write(reinterpret_cast<const char*>(&pixels[size_t(y)*w*3]),w*3);
        }
        if(movie)REQUIRE_GAME(std::fwrite(pixels.data(),1,pixels.size(),stdout)==pixels.size());
    }
    void run(){
        Trailer reel;
        std::array<std::int16_t,Showcase::samplesPerFrame> bed{};
        int index=0;
        while(reel.advance(game,mixer)){
            frame(reel,index);
            if(movie){
                audio.write(reinterpret_cast<const char*>(reel.samples.data()),sizeof(reel.samples));
                constexpr int half=Mixer::hz/(Trailer::rate*2);
                for(int j=0;j<2;++j){
                    theme.tick(1.f/60,{});music.update(theme);music.render(bed.data()+j*2*half,half);
                }
                score.write(reinterpret_cast<const char*>(bed.data()),sizeof(bed));
            }
            ++index;
        }
        timeline<<index<<"\tend\t\t\n";
        std::cerr<<"Finished "<<index<<" frames, "<<float(index)/Trailer::rate<<" seconds."<<std::endl;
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
    if(argc>4){capture.w=std::atoi(argv[3]);capture.h=std::atoi(argv[4]);}
    capture.start(argc>1?argv[1]:".work/trailer-stills",argc>2&&string(argv[2])=="movie");
    capture.run();
}catch(const std::exception& ex){std::cerr<<ex.what()<<std::endl;return 1;}
