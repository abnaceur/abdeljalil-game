// Bake two spherical reflection maps from the actual block. The game does not
// construct cube cameras during play. Run from the project root via Make.
#include "Renderer.h"
#include "../Tests/Checks.h"
#include <SDL2/SDL.h>
#include <zlib.h>
#include <filesystem>

using namespace test;
namespace {
constexpr int faceSize=1024, width=2048, height=width/2;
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

void bake(DriveGame& game,Renderer& renderer,std::ofstream& bank,int preset) {
    game.profile.cfg.light=preset;
    std::array<Face,6> cube;
    for(int i=0;i<6;++i){
        float yaw=i<4?i*.5f*pi:0.f;
        float pitch=i<4?0.f:(i==4?.5f:-.5f)*pi;
        game.camera={{141.3f,185.5f,11.31f},yaw,pitch,90.f};
        auto& f=cube[i];
        f.forward=dir(yaw,pitch);f.right=dir(yaw).right();f.top=f.forward.cross(f.right);
        renderer.draw(game,{},faceSize,faceSize);
        f.data=renderer.radiance(faceSize,faceSize);
    }
    // Store E=L/(L+.5) in sRGB for a useful range on the existing 8-bit
    // texture path. Both materials invert the curve after sampling.
    auto encode=[](float c){
        c=clamp(c,0,8);
        const float x=c/(c+.5f);
        return std::uint8_t(std::round(255*(x<.0031308f?12.92f*x:1.055f*std::pow(x,1/2.4f)-.055f)));
    };
    Bytes image(width*height*3);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        V color;
        for(int j=0;j<2;++j)for(int i=0;i<2;++i){
            const V ray=dir(tau*((x+.25f+.5f*i)/width-.5f),pi*(.5f-(y+.25f+.5f*j)/height));
            const Face* best=&cube[0];
            float distance=ray.dot(best->forward);
            for(auto& f:cube){
                float dot=ray.dot(f.forward);
                if(dot>distance){distance=dot;best=&f;}
            }
            color+=best->bilinear(ray,distance)*.25f;
        }
        REQUIRE_GAME(color.finite());
        auto* p=image.data()+(y*width+x)*3;
        p[0]=encode(color.x);p[1]=encode(color.y);p[2]=encode(color.z);
    }
    std::string name=preset?"T_MB_Night.png":"T_MB_Day.png";
    Renderer::writePNG(".work/"+name,width,height,image,false);
    uLongf size=compressBound(image.size());
    Bytes data(size);
    REQUIRE_GAME(compress2(data.data(),&size,image.data(),image.size(),2)==Z_OK);
    const std::uint32_t header[5]={width,height,3,0,std::uint32_t(size)};
    bank.write(reinterpret_cast<const char*>(header),sizeof(header));
    bank.write(reinterpret_cast<const char*>(data.data()),size);
    REQUIRE_GAME(bank);
    std::printf("%s  %d x %d\n",name.c_str(),width,height);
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
        std::ofstream bank(".work/BoulevardLight.td",std::ios::binary);
        bank.write("TBL1",4);
        bake(game,renderer,bank,0);
        bake(game,renderer,bank,2);
        bank.close();
        REQUIRE_GAME(bank);
        for(std::string name:{"T_MB_Day.png","T_MB_Night.png"})
            std::filesystem::rename(".work/"+name,"Raw/Boulevard/Textures/"+name);
        std::filesystem::rename(".work/BoulevardLight.td","Linux/Data/BoulevardLight.td");
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
}
