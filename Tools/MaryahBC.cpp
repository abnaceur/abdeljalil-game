// Offline GPU block compression with power-of-two mipmaps. Store colour
// averages in linear light and leave radiance coefficients in their data space.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include <stb_image.h>
#include <ispc_texcomp.h>
#include <zlib.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <memory>
#include <stdexcept>
#include <string>

using Byte=std::uint8_t;
using Bytes=std::vector<Byte>;
int main(int argc,char** argv){
    if(argc!=3)throw std::runtime_error("maryah-bc input.png isColor");
    int w=0,h=0,channels=0;
    auto pixels=std::unique_ptr<Byte,decltype(&stbi_image_free)>(stbi_load(argv[1],&w,&h,&channels,4),stbi_image_free);
    // Some fabric swatches include the common seam row twice.
    if(h==1025&&w==1024)--h;
    if(!pixels||w<4||h<4||w>8192||h>8192||(w&(w-1))||(h&(h-1)))
        throw std::runtime_error(std::string("Bad size or missing texture ")+argv[1]);
    const bool srgb=std::stoi(argv[2])!=0;
    float linear[256];
    Byte curve[8193];
    for(int i=0;i<256;++i){
        float c=i/255.f;
        linear[i]=srgb?(c<.04045f?c/12.92f:std::pow((c+.055f)/1.055f,2.4f)):c;
    }
    for(int i=0;i<=8192;++i){
        float c=i/8192.f;
        curve[i]=std::lround(255*(srgb?(c<.0031308f?12.92f*c:1.055f*std::pow(c,1/2.4f)-.055f):c));
    }
    bc7_enc_settings settings{};
    GetProfile_basic(&settings);
    uint32_t info[5]={unsigned(w),unsigned(h),7,0,0};
    Bytes blocks;
    auto image=pixels.get();
    // Keep all levels down to the last complete block. No runtime mip generation.
    while(w>=4&&h>=4){
        auto offset=blocks.size();
        blocks.resize(offset+size_t(w)*h);
        ++info[3];
        #pragma omp parallel for schedule(dynamic,1)
        for(int y=0;y<h;y+=32){
            rgba_surface tile{image+y*w*4,w,std::min(32,h-y),w*4};
            auto cfg=settings;
            CompressBlocksBC7(&tile,blocks.data()+offset+y*w,&cfg);
        }
        for(int y=0;y<h/2;++y)for(int x=0;x<w/2;++x){
            auto dest=image+(y*(w/2)+x)*4;
            auto p=image+(y*w+x)*8;
            for(int k=0;k<3;++k){
                const float sum=linear[p[k]]+linear[p[k+4]]+linear[p[k+4*w]]+linear[p[k+4*w+4]];
                dest[k]=curve[int(sum*2048+.5f)];
            }
            dest[3]=255;
        }
        w/=2;h/=2;
    }
    uLongf size=compressBound(blocks.size());
    Bytes packed(size);
    if(compress2(packed.data(),&size,blocks.data(),blocks.size(),1)!=Z_OK)
        throw std::runtime_error("Block compression failed");
    info[4]=uint32_t(size);
    if(std::fwrite(info,sizeof(info),1,stdout)!=1||std::fwrite(packed.data(),1,size,stdout)!=size)return 2;
    return 0;
}
