// Compile the upper hemisphere only. Keep the measured sky and the game sun
// together, including in the vehicle paint and curtain wall reflections.
#include "Renderer.h"
#include <filesystem>
#include <iostream>
#include <algorithm>
#include <memory>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_HDR
#include <stb_image.h>

using namespace td;
namespace {
struct Sky {
    int w=0,h=0;
    std::unique_ptr<float,decltype(&stbi_image_free)> pixels{nullptr,stbi_image_free};
    int sx=0,sy=0;
    float median=0,peak=0;
    V texel(int x,int y)const{
        auto p=pixels.get()+((x+w)%w+std::clamp(y,0,h/2-1)*w)*3;
        return {p[0],p[1],p[2]};
    }
    V sample(float u,float v)const{
        float x=u*w-.5f,y=v*h-.5f;
        int i=int(std::floor(x)),j=int(std::floor(y));
        return mix(mix(texel(i,j),texel(i+1,j),x-i),mix(texel(i,j+1),texel(i+1,j+1),x-i),y-j);
    }
    explicit Sky(const char *path){
        int c=0;
        pixels.reset(stbi_loadf(path,&w,&h,&c,3));
        if(!pixels || w!=2*h)throw std::runtime_error(std::string("Invalid radiance panorama ")+path);
        std::vector<float> values;
        for(int y=h/8;y<h/2-1;++y)for(int x=0;x<w;++x){
            float l=texel(x,y).dot({.2126,.7152,.0722});
            if(l>peak){sx=x;sy=y;peak=l;}
            if(y>=h/4&&y<h*7/16)values.push_back(l);
        }
        auto m=values.begin()+values.size()/2;
        std::nth_element(values.begin(),m,values.end());
        median=std::max(.000001f,*m);
    }
};
}
int main(int argc,char** argv){
    if(argc!=6){
        std::cerr<<"usage: maryah-sky input.hdr output.png preset width medianRadiance\n";
        return 1;
    }
    Sky sky(argv[1]);
    const int mode=std::stoi(argv[3]),w=std::stoi(argv[4]),h=w/4;
    auto sun=suns.at(std::max(0,mode));
    const float measuredYaw=360.f*((sky.sx+.5f)/sky.w-.5f);
    const float measuredPitch=180.f*(.5f-(sky.sy+.5f)/sky.h);
    std::printf("%s  sun %+.2f %+.2f  median %.5f  peak/median %.2f\n",argv[1],measuredYaw,measuredPitch,sky.median,sky.peak/sky.median);
    float offset=mode<0?0:(measuredYaw-sun.yaw)/360;
    float gain=std::stof(argv[5])/sky.median;
    // Fit the exposure range of each sky to an 8-bit, non-sRGB channel.
    // Linear filtering takes place before applying the inverse curve.
    const float shoulder=mode==2?.045f:.74f;
    auto encode=[&](float radiance,float dither){
        float v=std::max(gain*radiance,0.f);
        float y=v/(v+shoulder);
        if(mode<0)y=std::pow(sat(v*(2.51f*v+.03f)/(v*(2.43f*v+.59f)+.14f)),1.f/2.2f);
        return uint8_t(clamp(255*y+.5f+dither,0.f,254.f));
    };
    Bytes image(w*h*3);
    for(int y=0;y<h;++y){
        const float zenith=(y+.5f)*90.f/h;
        float t=zenith;
        if(mode>=0&&sky.peak>sky.median*4.f){
            const float r=90.f-sun.pitch;
            // Piecewise angular remapping keeps the horizon level.
            t=zenith<r?zenith*(90-measuredPitch)/r:90-(90-zenith)*measuredPitch/sun.pitch;
        }
        for(int x=0;x<w;++x){
            V color=sky.sample((x+.5f)/w+offset,t/180.f);
            auto p=image.data()+(y*w+x)*3;
            uint32_t seed=(y*w+x)*0x9e3779b9u;
            seed=(seed^(seed>>16))*0x7feb352du;
            float n=float(seed>>16)/65536.f-.5f;
            p[0]=encode(color.x,n);p[1]=encode(color.y,n);p[2]=encode(color.z,n);
        }
    }
    Renderer::writePNG(argv[2],w,h,image,false);
}
