// Static, diffuse surface transfer. This is an offline art tool. Neither
// player build links Embree, needs RTX support or runs a path tracer.
#include "Renderer.h"
#include <embree4/rtcore.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <stdexcept>
#include <omp.h>

using namespace td;
namespace {
constexpr int size=4096, width=size/2, samples=96;
constexpr int lightCount=3;
constexpr int presets[lightCount]={0,1,3};
struct Lamp { V source; float power,radius; };
struct Triangle { V a,b,c; float albedo; };
struct Pixel { V access{1,1,0},transfer{.65f,.65f,.65f}; float height=0; };
struct SceneData {
    RTCDevice device{};
    RTCScene scene{};
    std::vector<Lamp> lamps;
    std::vector<float> reflectance;
    std::array<V,lightCount> direct{};
    struct Index {unsigned a,b,c;};
    SceneData(){
        std::ifstream input(".work/maryah-scene.bin",std::ios::binary);
        uint32_t nl=0,nt=0;
        input.read(reinterpret_cast<char*>(&nl),4);
        input.read(reinterpret_cast<char*>(&nt),4);
        if(!input||nl>10000||nt>16000000||!nt)throw std::runtime_error("Invalid bake geometry");
        lamps.resize(nl);
        std::vector<Triangle> triangles(nt);
        static_assert(sizeof(Lamp)==20&&sizeof(Triangle)==40);
        input.read(reinterpret_cast<char*>(lamps.data()),nl*sizeof(Lamp));
        input.read(reinterpret_cast<char*>(triangles.data()),nt*sizeof(Triangle));
        if(!input)throw std::runtime_error("Truncated bake geometry");
        for(int i=0;i<lightCount;++i){
            auto s=suns[presets[i]];
            direct[i]=dir(s.yaw*deg,s.pitch*deg);
        }
        device=rtcNewDevice(nullptr);
        scene=rtcNewScene(device);
        auto mesh=rtcNewGeometry(device,RTC_GEOMETRY_TYPE_TRIANGLE);
        auto xyz=(V*)rtcSetNewGeometryBuffer(mesh,RTC_BUFFER_TYPE_VERTEX,0,RTC_FORMAT_FLOAT3,sizeof(V),3*nt);
        auto indices=(Index*)rtcSetNewGeometryBuffer(mesh,RTC_BUFFER_TYPE_INDEX,0,RTC_FORMAT_UINT3,sizeof(Index),nt);
        reflectance.resize(nt);
        for(unsigned i=0;i<nt;++i){
            const auto& t=triangles[i];
            xyz[3*i]=t.a;xyz[3*i+1]=t.b;xyz[3*i+2]=t.c;
            indices[i]={3*i,3*i+1,3*i+2};
            reflectance[i]=t.albedo;
        }
        rtcCommitGeometry(mesh);
        rtcAttachGeometry(scene,mesh);
        rtcReleaseGeometry(mesh);
        rtcCommitScene(scene);
        if(rtcGetDeviceError(device)!=RTC_ERROR_NONE)throw std::runtime_error("Embree geometry error");
        std::printf("%d emitters, %d triangles, %d threads\n",nl,nt,omp_get_max_threads());
        std::fflush(stdout);
    }
    ~SceneData(){rtcReleaseScene(scene);rtcReleaseDevice(device);}
    RTCRay ray(V p,V r,float length)const{
        RTCRay t{};
        t.org_x=p.x;t.org_y=p.y;t.org_z=p.z;t.tnear=.007f;
        t.dir_x=r.x;t.dir_y=r.y;t.dir_z=r.z;t.tfar=length;
        t.mask=~0u;
        return t;
    }
    RTCRayHit surface(V p,V r,float length)const{
        RTCRayHit hit{};
        hit.ray=ray(p,r,length);
        hit.hit.geomID=RTC_INVALID_GEOMETRY_ID;
        rtcIntersect1(scene,&hit);
        return hit;
    }
    bool visible(V p,V r,float length)const{
        RTCRay test=ray(p,r,length);
        rtcOccluded1(scene,&test);
        return test.tfar>=0;
    }
};
inline uint32_t hash(uint32_t x){
    x=(x^(x>>16))*0x7feb352du;x=(x^(x>>15))*0x846ca68bu;
    return x^(x>>16);
}
struct Hemispheres {
    std::array<std::array<V,samples>,256> direction;
    Hemispheres(){
        for(int i=0;i<256;++i){
            float angle=tau*i/256.f;
            for(int j=0;j<samples;++j){
                const float a=angle+j*2.39996323f;
                const float d=(j+.5f)/samples;
                direction[i][j]=V(std::cos(a)*std::sqrt(d),std::sin(a)*std::sqrt(d),std::sqrt(1-d));
            }
        }
    }
};
V point(int x,int y){
    bool top=x>=width;
    float u=(x%width+.5f)/width,v=(y+.5f)/size;
    if(top)return V(-176+576*u,-352+1440*v,10.348f);
    float along=v<.3125f?-1408+1088*v/.3125f:v<.75f?-320+640*(v-.3125f)/.4375f:320+832*(v-.75f)*4;
    return V(-208+784*u,along,2.72f);
}
Pixel bake(const SceneData& scene,const Hemispheres& samplesByAngle,const std::vector<Lamp>& lamps,int x,int y){
    V p=point(x,y);
    auto floor=scene.surface(p,{0,0,-1},.86f);
    if(floor.hit.geomID==RTC_INVALID_GEOMETRY_ID)return {};
    p.z+=.043f-floor.ray.tfar;
    float open=0,nearby=0,local=0;
    float transfer[lightCount]{};
    const auto key=hash(x+size*y);
    const auto& rays=samplesByAngle.direction[key&255u];
    // Low discrepancy cosine-weighted sampling with a per-texel rotation.
    // Keep near contact separate from building-scale skylight occlusion.
    for(int j=0;j<samples;++j){
        V r=rays[j];
        const auto hit=scene.surface(p,r,350);
        if(hit.hit.geomID==RTC_INVALID_GEOMETRY_ID){
            open+=1;nearby+=1;continue;
        }
        const float d=hit.ray.tfar;
        nearby+=1-1.f/(1.f+d*(.38f+d*.086f));
        float rho=scene.reflectance[hit.hit.primID];
        open+=.21f*rho+(.72f-.21f*rho)*sat(d/335.f);
        // Interleave the three bounce estimates. The denoiser below never
        // filters across deck boundaries or the edge of a raised planter.
        int k=(j+(key>>8))%lightCount;
        V n=V(hit.hit.Ng_x,hit.hit.Ng_y,hit.hit.Ng_z).unit();
        if(n.dot(r)>0)n=-n;
        float incidence=n.dot(scene.direct[k]);
        if(incidence>.006f&&scene.visible(p+r*d+n*.019f,scene.direct[k],510))
            transfer[k]+=incidence*rho;
    }
    for(int k=0;k<lightCount;++k){
        // Top 65% of the range is direct irradiance. The bottom 35%
        // retains the diffuse return from the nearest illuminated wall.
        float sun=scene.visible(p,scene.direct[k],600.f)?1.f:0.f;
        transfer[k]=.65f*sun+std::min(.35f,transfer[k]*(lightCount*1.57f/samples));
    }
    for(const auto& lamp:lamps){
        V to=lamp.source-p;
        const float d2=to.len2();
        if(to.z<=.04f||d2>=sq(lamp.radius))continue;
        float d=std::sqrt(d2);
        if(scene.visible(p,to/d,d-.23f)){
            const float a=to.z/d;
            local+=lamp.power*sq(1-d2/sq(lamp.radius))*a*a;
        }
    }
    return {{nearby/samples,open/samples,std::sqrt(sat(local))},{transfer[0],transfer[1],transfer[2]},p.z};
}
void write(const std::vector<Pixel>& data,bool transfer){
    Bytes rgb(size*size*3);
    #pragma omp parallel for schedule(static)
    for(int y=0;y<size;++y)for(int x=0;x<size;++x){
        const int i=x+size*y;
        const auto& center=data[i];
        V sum{};
        float weight=0;
        const int r=transfer?3:1;
        const float sigma=transfer?.27f:.8f;
        // Keep hard sun edges separate from soft indirect light.
        for(int dy=-r;dy<=r;++dy)for(int dx=-r;dx<=r;++dx){
            if((x+dx)/width!=x/width||x+dx<0||x+dx>=size||y+dy<0||y+dy>=size)continue;
            const auto& p=data[i+dy*size+dx];
            float w=std::exp(-(dx*dx+dy*dy)*sigma-8.f*sq(center.height-p.height)-5.f*sq(center.access.x-p.access.x));
            if(transfer){
                const auto removeSun=[](V v){
                    return V(v.x>.5f?.65f:0,v.y>.5f?.65f:0,v.z>.5f?.65f:0);
                };
                sum+=(p.transfer-removeSun(p.transfer)+removeSun(center.transfer))*w;
            }else sum+=p.access*w;
            weight+=w;
        }
        V result=sum/weight;
        if(!transfer)result.x=mix(result.x,center.access.x,.64f);
        rgb[3*i]=std::lround(sat(result.x)*255);
        rgb[3*i+1]=std::lround(sat(result.y)*255);
        rgb[3*i+2]=std::lround(sat(result.z)*255);
    }
    Renderer::writePNG(transfer?"Raw/Maryah/T_AMI_Transfer.png":"Raw/Maryah/T_AMI_Access.png",size,size,rgb,false);
}
}
int main(){
    auto start=std::chrono::steady_clock::now();
    const SceneData scene;
    const Hemispheres samplesByAngle;
    std::vector<Pixel> data(size*size);
    constexpr int edge=32,n=size/edge;
    #pragma omp parallel for schedule(dynamic,1)
    for(int tile=0;tile<n*n;++tile){
        const int x0=tile%n*edge,y0=tile/n*edge;
        V origin=point(x0+edge/2,y0+edge/2);
        std::vector<Lamp> lamps;
        for(auto l:scene.lamps)if(distance2(origin,l.source)<sq(l.radius+22))lamps.push_back(l);
        for(int y=y0;y<y0+edge;++y)for(int x=x0;x<x0+edge;++x)
            data[x+size*y]=bake(scene,samplesByAngle,lamps,x,y);
        if(!(tile%1024)){
            auto elapsed=std::chrono::duration<float>(std::chrono::steady_clock::now()-start);
            std::printf("Tile %d / %d   %.1f s\n",tile,n*n,elapsed.count());std::fflush(stdout);
        }
    }
    write(data,false);
    write(data,true);
    std::printf("Finished in %.1f seconds\n",std::chrono::duration<float>(std::chrono::steady_clock::now()-start).count());
}
