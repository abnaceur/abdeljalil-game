// Offline spherical light field for curtain walls, metal and vehicles.
// Pack sixteen captures per time of day with a two-sided seam and guard band.
#include "MaryahProbes.h"
#include "Renderer.h"
#include "../Tests/Checks.h"
#include <SDL2/SDL.h>
#include <zlib.h>
#include <filesystem>

using namespace test;
namespace {
constexpr int faceSize=512, width=1024, height=width/2, atlas=4096, guard=4;
struct Face {
    V forward,right,top;
    std::vector<V> data;
    V bilinear(V direction,float projected) const {
        auto coordinate=[&](V basis){
            return clamp((direction.dot(basis)/projected+1)*(.5f*faceSize)-.5f,0.f,faceSize-1.f);
        };
        const float u=coordinate(right),v=coordinate(top);
        const int i=std::min(int(u),faceSize-2),j=std::min(int(v),faceSize-2);
        const V* row=data.data()+i+j*faceSize;
        return mix(mix(row[0],row[1],u-i),mix(row[faceSize],row[faceSize+1],u-i),v-j);
    }
};

void bake(DriveGame& game,Renderer& renderer,Bytes& image,int preset,int index) {
    game.profile.cfg.light=preset;
    std::array<Face,6> cube;
    for(int i=0;i<6;++i){
        float yaw=i<4?i*.5f*pi:0.f;
        float pitch=i<4?0.f:(i==4?.5f:-.5f)*pi;
        game.camera={maryah::probes[index],yaw,pitch,90.f};
        auto& f=cube[i];
        f.forward=dir(yaw,pitch);f.right=dir(yaw).right();f.top=f.forward.cross(f.right);
        renderer.draw(game,{},faceSize,faceSize);
        f.data=renderer.radiance(faceSize,faceSize);
    }
    const float gray=preset==0?.53f:.157f;
    auto encode=[&](float c) {
        c=clamp(c,0,17);
        return std::uint8_t(std::round(255*c/(c+gray)));
    };
    const int ox=(index%4)*width,oy=(index/4+(preset?4:0))*height;
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        V color;
        for(int j=0;j<2;++j)for(int i=0;i<2;++i){
            const float yaw=tau*((x+.25f+.5f*i-guard)/(width-guard*2)-.5f);
            const float pitch=pi*(.5f-sat((y+.25f+.5f*j-guard)/(height-guard*2)));
            const V ray=dir(yaw,pitch);
            const Face* best=&cube[0];
            float distance=ray.dot(best->forward);
            for(auto& f:cube){
                float dot=ray.dot(f.forward);
                if(dot>distance){distance=dot;best=&f;}
            }
            color+=best->bilinear(ray,distance)*.25f;
        }
        REQUIRE_GAME(color.finite());
        auto* p=image.data()+((y+oy)*atlas+x+ox)*3;
        p[0]=encode(color.x);p[1]=encode(color.y);p[2]=encode(color.z);
    }
    std::printf("Al Maryah reflection %d / 32\n",(preset?16:0)+index+1);
    std::fflush(stdout);
}
}
int main(){
    DriveGame game;
    REQUIRE_GAME(game.load(file("Islands"))&&game.loadWalks(Reader(file("Walks"))));
    game.startRoam(5);
    game.profile.cfg.quality=2;
    game.profile.cfg.traffic=false;
    game.available=-1;
    game.hero.fade=0;
    for(auto& c:game.cars)c.p.z=-500;
    game.people.clear();
    REQUIRE_GAME(!SDL_Init(SDL_INIT_VIDEO));
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,5);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window=SDL_CreateWindow("Al Maryah probes",0,0,faceSize,faceSize,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    REQUIRE_GAME(window);
    auto context=SDL_GL_CreateContext(window);
    REQUIRE_GAME(context);
    {
        Renderer renderer;
        renderer.load("Linux",nullptr,nullptr,true);
        Bytes image(atlas*atlas*3);
        for(int lighting:{0,2})
            for(size_t i=0;i<maryah::probes.size();++i)bake(game,renderer,image,lighting,int(i));
        Renderer::writePNG(".work/T_AMI_Probes.png",atlas,atlas,image,false);
        std::filesystem::rename(".work/T_AMI_Probes.png","Raw/Maryah/T_AMI_Probes.png");
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
}
