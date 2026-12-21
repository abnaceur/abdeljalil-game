#include "StreetLife.h"
#include "Presentation.h"

namespace td {
namespace {
V pigment(unsigned rgb){
    auto channel=[rgb](int shift){return std::pow(float((rgb>>shift)&255)/255,2.2f);};
    return V(channel(16),channel(8),channel(0));
}

// Clothes and features are formed from elliptical sections in the local
// frame of each limb. The two renderers consume the same lit triangle data.
// Minimal rotation from one bone axis to another, with length compensation
// along that axis. Blend adjacent segments across the elbow and knee seams.
struct Segment {
    V from,origin,axis;
    Basis rotation;
    float length=1;
    void align(V a,V b,V dest,V end){
        from=a;origin=dest;
        axis=(b-a).unit();
        V direction=(end-dest).unit();
        V normal=axis.cross(direction);
        const float c=clamp(axis.dot(direction),-1,1);
        length=clamp(distance(dest,end)/std::max(distance(a,b),.01f),.68f,1.42f);
        if(c<-.9998f){
            V side=axis.cross(std::abs(axis.x)<.8f?V(1,0):V(0,1)).unit();
            auto reverse=[=](V v){return side*(2*side.dot(v))-v;};
            rotation={{},reverse({1,0}),reverse({0,1}),reverse(up())};
        }else{
            auto rotate=[=](V v){return v+normal.cross(v)+normal.cross(normal.cross(v))/(1+c);};
            rotation={{},rotate({1,0}),rotate({0,1}),rotate(up())};
        }
    }
    V point(V p) const {
        V delta=p-from;
        return origin+rotation.rotate(delta+axis*((length-1)*delta.dot(axis)));
    }
};
struct Tailor {
    std::vector<CommuterVertex>& vertices;
    Basis frame;
    float size;
    int sides;
    V place(V p) const {return frame.point(p*size);}
    void ring(V a,V b,V radiusA,V radiusB,V color,bool axial=false,int detail=0) {
        const int n=detail?detail:sides;
        const V axis=axial?(b-a).unit():up(1.f);
        V x=(V(1,0,0)-axis*axis.x).unit();
        if(x.len2()<.01f)x={0,1,0};
        const V y=axis.cross(x);
        const auto point=[&](float phase,V pos,V radius) {
            return place(pos+x*(std::cos(phase)*radius.x)+y*(std::sin(phase)*radius.y));
        };
        V prev=point(0,a,radiusA),top=point(0,b,radiusB);
        for(int i=1;i<=n;++i){
            const float phase=tau*i/n;
            const V q=point(phase,a,radiusA),r=point(phase,b,radiusB);
            V normal=(q-prev+r-top).cross(top-prev).unit();
            if(normal.len2()<.9f)normal=frame.rotate(axis);
            V n0=normal,n1=normal;
            if(n>=8&&radiusA.x>0&&radiusB.x>0){
                const float middle=phase-pi/n;
                const float amount=std::tan(pi/n)*std::sqrt(sat(1-sq(frame.rotate(axis).dot(normal))));
                V along=frame.rotate(y*std::cos(middle)-x*std::sin(middle))*amount;
                n0=(normal-along).unit();n1=(normal+along).unit();
            }
            if(radiusA.x>.0001f)vertices.insert(vertices.end(),{{prev,n0,color},{q,n1,color},{r,n1,color}});
            if(radiusB.x>.0001f)vertices.insert(vertices.end(),{{prev,n0,color},{r,n1,color},{top,n0,color}});
            prev=q;top=r;
        }
    }
    // Angle runs around a garment, row runs from hem to crown. Sample the
    // tangent in each direction so the folds stay smooth as the wearer moves.
    template<int Columns,class Surface>
    void fabric(int rows,V color,Surface point) {
        std::array<CommuterVertex,Columns+1> last,row;
        for(int i=0;i<=rows;++i){
            const float v=float(i)/rows;
            for(int j=0;j<=Columns;++j){
                const float u=float(j)/Columns;
                const V p=point(u,v);
                const auto tangent=point(u+.001f,v)-point(u-.001f,v);
                const auto rise=point(u,v+.001f)-point(u,v-.001f);
                V n=tangent.unit().cross(rise.unit());
                if(n.len2()<.01f)n=up();
                row[j]={place(p),frame.rotate(n.unit()),color};
                if(i&&j)vertices.insert(vertices.end(),{last[j-1],last[j],row[j],last[j-1],row[j],row[j-1]});
            }
            last=row;
        }
    }
    void drape(bool scarf,V cloth,V cord,float lift,float turn){
        // The upper edge sits under the crown. The two lower panels widen
        // over the shoulders and gradually follow the torso as the head turns.
        const auto mesh=[&](float u,float v){
            const float t=1-v;
            const float gap=scarf?.43f+.38f*smooth(t*4.4f)-.74f*smooth((t-.46f)*3.36f):
                .5f+.38f*smooth(t*4.1f)-.35f*smooth((t-.48f)*2.f);
            const float a=gap+u*(tau-2*gap);
            const float dip=std::cos(a);
            const float sweep=t*t;
            const float fold=std::cos(a*10+lift*1.33f+t)*(.002f+.009f*t)
                            +std::sin(6*a-t*.65f)*(.002f+.004f*t);
            const float gather=scarf?.007f*std::sin(pi*t):0;
            const float rx=.138f+fold+sweep*.052f-gather;
            const float ry=.115f+fold+sweep*.071f-gather;
            const float x=-.019f+dip*rx-.028f*sweep;
            const float y=std::sin(a)*ry;
            const float z=(scarf?.096f:.117f)-t*((scarf?.327f:.394f)+.019f*dip)
                          -sweep*(.084f*sq(dip)+.011f*std::sin(a*3+lift));
            const V forward=dir(-turn*sweep*.82f);
            return forward*x+forward.right()*y+up(z);
        };
        fabric<40>(12,cloth,mesh);
        for(float side:{0.f,1.f}){
            V previous=mesh(side,0);
            for(int i=1;i<=12;++i){
                V end=mesh(side,i/12.f);
                ring(previous,end,{.0045f,.0045f},{.0045f,.0045f},cloth*.87f,true,6);
                previous=end;
            }
        }
        ellipsoid({-.018f,0,.084f},{.15f,.13f,.084f},cloth,10,24);
        if(!scarf){
            for(float height:{.101f,.119f})
                fabric<28>(6,cord,[=](float u,float v){
                    float thick=.0098f*std::cos(v*tau);
                    return V(-.017f+(.153f+thick)*std::cos(u*tau),(.133f+thick)*std::sin(u*tau),
                        height+.0098f*std::sin(v*tau)-.011f*std::cos(u*tau));
                });
        }else{
            fabric<32>(4,cloth*.91f,[](float u,float v){
                const float r=1-.041f*v*v;
                return V(-.018f+.151f*r*std::cos(u*tau),.131f*r*std::sin(u*tau),
                         .065f+.023f*v+.013f*std::sin(u*tau));
            });
            // A continuous outer wrap eases from below the jaw over the collar.
            fabric<32>(21,cloth,[=](float u,float v){
                const float a=tau*u,side=std::sin(a),front=std::cos(a);
                const float t=1-v;
                const float fold=.008f*std::sin(17*v+2*side)*std::sin(pi*v);
                const float rx=.112f+.03f*smooth(t)+fold;
                const float ry=.10f+.036f*smooth(t)+fold;
                const float z=-.097f-.139f*t-.065f*t*front+.012f*side-.024f*front;
                return V(-.033f+rx*front,ry*side,z);
            });
        }
    }
    void sleeve(V a,V b,float ra,float rb,V color) {
        const V offset=(b-a).unit()*.024f;
        ring(b+offset,b+offset*1.4f,{rb,rb},{},color,true);
        ring(a-offset,b+offset,{ra,ra},{rb,rb},color,true);
        ring(a-offset*1.4f,a-offset,{},V(ra,ra),color,true);
    }
    void ellipsoid(V p,V radii,V color,int rows,int edges) {
        auto z=[&](float v){return p+up(radii.z*std::sin(v));};
        auto r=[&](float v){return radii*std::max(0.f,std::cos(v));};
        const size_t first=vertices.size();
        float a=-pi*.5f;
        for(int i=1;i<=rows;++i){
            const float b=pi*i/rows-pi*.5f;
            ring(z(a),z(b),r(a),r(b),color,false,edges);
            a=b;
        }
        if(edges>=8){
            const V center=place(p);
            for(size_t i=first;i<vertices.size();++i){
                auto& v=vertices[i];
                V d=v.position-center;
                v.normal=frame.rotate({d.dot(frame.front)/sq(radii.x),d.dot(frame.right)/sq(radii.y),d.dot(frame.top)/sq(radii.z)}).unit();
            }
        }
    }
};
}

bool StreetLife::loadFaces(Reader input){
    static_assert(sizeof(FaceVertex)==44);
    if(!input.tag("TDF2")||input.count(8)!=8)return false;
    std::vector<Face> library(8);
    for(auto& face:library){
        const int count=input.count(6000),indices=input.count(33000);
        face.eye=input.vec();
        if(!input.ok||count<100||indices<300||indices%3)return false;
        face.mesh.resize(count);face.corners.resize(indices);
        if(!input.read(face.mesh.data(),count*sizeof(FaceVertex))||!input.read(face.corners.data(),indices*2))return false;
        for(auto i:face.corners)if(i>=count)return false;
        for(const auto& v:face.mesh){
            if(!v.position.finite()||v.position.len2()>.2f||!v.normal.finite()||v.normal.len2()<.98f||
                !v.tint.finite()||!std::isfinite(v.beard)||!std::isfinite(v.scalp))return false;
        }
    }
    static_assert(sizeof(Outfit::Vertex)==40);
    std::vector<Outfit> clothes(input.count(6));
    if(clothes.size()!=6)return false;
    for(auto& outfit:clothes){
        const int count=input.count(16000),indices=input.count(92000);
        if(!input.ok||count<600||indices<2100||indices%3)return false;
        for(auto& joint:outfit.joints)joint=input.vec();
        outfit.mesh.resize(count);outfit.binding.resize(count);outfit.corners.resize(indices);
        if(!input.read(outfit.mesh.data(),count*sizeof(Outfit::Vertex))||
           !input.read(outfit.binding.data(),count*3)||!input.read(outfit.corners.data(),indices*2))return false;
        for(auto i:outfit.corners)if(i>=count)return false;
        for(const auto& b:outfit.binding)if(b[0]>=14||b[1]>=14||b[2]>=4)return false;
        for(const auto& v:outfit.mesh)
            if(!v.point.finite()||v.point.len2()>6||!v.normal.finite()||v.normal.len2()<.98f||
                !v.tint.finite()||!std::isfinite(v.blend)||v.blend<0||v.blend>1)return false;
    }
    if(!input.done())return false;
    wardrobe.swap(clothes);faces.swap(library);
    return true;
}

void StreetLife::gather(const DriveGame& g){
    walkers.clear();triangles.clear();
    if(g.page==Page::Title||g.page==Page::Garage||g.gridPreview()||g.gp.active()||!g.profile.cfg.traffic)return;
    const V eye=g.camera.eye;
    const V forward=dir(g.camera.yaw);
    const float range=g.profile.cfg.quality==0?66.f:100.f;
    for(const Pedestrian& person:g.people){
        const V p=person.p;
        const float dist=distance(p,eye);
        if(dist>range||(dist>18&&forward.dot(p-eye)<.08f*dist))continue;
        if(distance2(eye,p+up(1.f))<.88f)continue;
        walkers.push_back(person);
        // The path clock pauses during a conversation. Keep the face alive.
        auto display=person;
        display.time=g.simTime;
        drawPerson(display,dist);
    }
}
void StreetLife::drawPerson(Pedestrian w,float metres){
    const unsigned id=w.style;
    const bool close=metres<14.f,far=metres>32.f;
    const int edges=far?5:close?12:8;
    const float fall=smooth(w.fall);
    const size_t first=triangles.size();
    // Roll about the hips while falling. A final contact pass puts the lowest
    // point of the folded silhouette on the floor during the get-up, too.
    Basis pose=Basis::make(w.p+up(.009f),w.yaw,1.53f*fall,.17f*std::sin(w.fall*pi));
    pose.origin+=dir(w.yaw)*(.61f*fall*w.size);
    Tailor cut{triangles,pose,w.size,edges};
    constexpr unsigned colors[]={0xf7f4e7,0xe18c59,0x128780,0x427291,0x786098,0xe6c495,0x283847,0x984254,0x477968,0xa5dbe2,0xe5ab48,0x435186};
    constexpr unsigned fabric[]={0x263854,0x36383d,0x486882,0x997c5d,0xc3b699,0x263a41};
    constexpr unsigned tones[]={0x995a3d,0x8c4931,0xe4af83,0xd59067,0x713c2c,0xbd7959};
    constexpr unsigned hairColors[]={0x241b1a,0x372824,0x483127,0x161820,0x574139,0x27221e};
    const V skin=pigment(tones[(id>>1)%6]),hair=pigment(hairColors[(id>>22)%6]);
    const V accent=pigment(colors[(id>>11)%12]);
    const V ivory=pigment(0xf2e9dc),ink=pigment(0x192430),shoe=id&16?ink:ivory;
    const bool tunic=id%13==0,scarf=id%13==1,robe=tunic||scarf;
    const bool jacket=!robe&&id%8==2;
    const bool bag=!robe&&id%4==1,cap=!robe&&id%6==3;
    const bool longHair=!robe&&!cap&&id%7<3;
    const bool bun=longHair&&id%7==1;
    const bool longSleeve=robe||jacket||(id&128);
    const V pants=pigment(fabric[(id>>17)%6]);
    const V shirt=tunic?ivory:scarf?ink:jacket?pants:accent;
    const float width=.87f+.045f*((id>>5)%6);
    const float phase=w.phase*tau;
    const float pace=w.pace*(1-fall);
    const float sway=.024f*std::sin(phase)*pace;
    const float braced=w.guard*(1-fall);
    const float breathe=std::sin(w.time*3.2f+id%11)*.005f;
    const float rise=-.018f*std::cos(phase*2)*pace-.057f*braced-.046f*w.flinch-.095f*std::sin(w.fall*pi);
    const V pelvis{0,sway,.88f+rise};
    const V chest=pelvis+V(.023f+.064f*w.run-.133f*w.flinch+.059f*w.punch,-sway*.38f,.478f+breathe);
    const bool detailed=close&&!faces.empty();
    const int variant=int((id/7)%4)*2+int(scarf||longHair);
    const bool clothed=detailed;
    const Outfit* outfit=clothed?&wardrobe[robe?0:longHair?5:(id/9)%5]:nullptr;
    std::array<Segment,14> bones{};
    if(clothed){
        const auto& j=outfit->joints;
        bones[0].align(j[0],j[1],pelvis,chest+up(.115f));
        bones[1].from=j[0];bones[1].origin=pelvis;
    }
    if(robe&&close){
        // The hem swings with the step. Vertical creases widen near the ankle.
        const auto skirt=[&](float u,float v){
            const float a=tau*u,side=std::sin(a),front=std::cos(a);
            const float t=1-v;
            const float crease=t*(.011f*std::sin(11*a+phase*.19f*pace)+.006f*std::sin(7*a+t*.66f));
            const float x=.009f+.037f*t*std::cos(phase)*pace+.13f*t*v+.084f*fall;
            const float z=.244f-.96f*t+.51f*crease+.019f*side*std::cos(phase)*pace*t;
            const float rx=.125f+t*(.071f+.16f*pace)+crease;
            const float ry=width*(.168f+.069f*smooth(t*2))+.06f*fall+crease;
            return pelvis+V(x+front*rx,side*ry,z);
        };
        cut.fabric<36>(9,shirt,skirt);
        cut.fabric<36>(1,shirt*.8f,[&](float u,float v){
            return skirt(u,v*.019f)-up(.01f)+dir(u*tau)*.0018f;
        });
        if(tunic){
            V collar=chest+V(0,0,.079f);
            cut.ring(collar,collar+up(.041f),{.096f,.109f},{.085f,.091f},ivory*.92f);
            V end=chest+V(.159f,.006f+.023f*std::sin(phase)*pace,-.071f);
            cut.sleeve(collar+V(.092f,0,.006f),end,.006f,.004f,ivory*.66f);
            cut.ring(end-up(.064f),end,{.012f,.011f},{.005f,.006f},ivory*.76f);
        }
    }else if(robe){
        V hem=pelvis+V(.024f+.043f*std::cos(phase)*pace,0,-.69f);
        V knee=pelvis+V(.084f+.08f*fall,0,-.32f);
        V hip=pelvis+V(.008f,0,.018f);
        V size{.204f+.149f*pace,.217f+.069f*fall};
        cut.ring(hem-up(.024f),hem,size,size,shirt*.79f);
        cut.ring(hem,knee,size,{.206f+.09f*pace,.216f},shirt*.94f);
        cut.ring(knee,hip,{.206f+.09f*pace,.216f},{.156f,.203f*width},shirt);
        cut.ring(hip,pelvis+up(.207f),{.156f,.203f*width},{.143f,.171f*width},shirt);
    }else if(!clothed){
        cut.ring(pelvis-up(.06f),pelvis+up(.14f),{.105f,.152f*width},{.117f,.154f*width},pants);
        cut.ring(pelvis-up(.065f),pelvis-up(.058f),{},{.109f,.153f*width},pants);
    }
    const auto belt=pelvis+up(.081f),waist=pelvis+up(.235f);
    if(!clothed){
        cut.ring(belt,waist,{.143f,.18f*width},{.127f,.159f*width},shirt*.93f);
        cut.ring(waist,chest,{.127f,.159f*width},{.14f,.208f*width},shirt);
        cut.ring(chest,chest+up(.073f),{.14f,.208f*width},{.113f,.19f*width},shirt);
        cut.ring(chest+up(.073f),chest+up(.112f),{.113f,.19f*width},{.075f,.076f},shirt);
    }
    cut.ring(chest+up(.052f),chest+up(.242f),{.063f,.058f},{.05f,.054f},skin);
    if(!far){
        if(!clothed)cut.ring(belt-up(.015f),belt,{.143f,.18f*width},{.144f,.182f*width},shirt*.7f);
        if(!clothed)cut.ring(chest+up(.09f),chest+up(.121f),{.101f,.162f*width},{.081f,.088f},shirt*.78f);
        if(bag){
            cut.ellipsoid(chest+V(-.169f,0,-.139f),{.118f,.183f,.251f},ink,6,edges);
            cut.ellipsoid(chest+V(-.238f,0,-.19f),{.073f,.149f,.111f},pants,5,edges);
            for(float side:{-1.f,1.f}){
                cut.sleeve(chest+V(-.112f,.137f*side,.07f),chest+V(.113f,.134f*side,.031f),.023f,.023f,ink);
                cut.sleeve(chest+V(.115f,.133f*side,.034f),pelvis+V(.053f,.163f*side,.226f),.023f,.021f,ink);
            }
        }
        if(jacket&&!clothed){
            const auto base=waist+V(.128f,0);
            for(float side:{-1.f,1.f}){
                cut.sleeve(chest+V(.121f,.071f*side,.044f),base,.022f,.011f,jacket?ivory:shirt*.76f);
            }
        }
    }
    Basis face=pose.combine(Basis::make((chest+V(.036f,-sway*.36f,.284f)-up(.014f*braced))*w.size,
                                        w.look,-.18f*w.phone-.15f*braced+.27f*w.flinch));
    Tailor head{triangles,face,w.size,edges};
    const bool beard=!scarf&&!longHair&&id%4==0;
    const bool glasses=!scarf&&id%7==4;
    if(detailed){
        const Face& templateFace=faces[variant];
        const float period=2.89f+.193f*((id>>4)%9);
        const float since=std::abs(std::remainder(w.time+.43f+float(id%71)*.17f,period));
        const float blink=std::max(smooth(1-since/.102f),smooth((w.flinch-.32f)*1.7f));
        const V brow=variant>=6?hair*1.65f:hair;
        posed.resize(templateFace.mesh.size());
        for(size_t i=0;i<templateFace.mesh.size();++i){
            const auto& v=templateFace.mesh[i];
            const V tint{skin.x*v.tint.x,skin.y*v.tint.y,skin.z*v.tint.z};
            const float coverage=std::max(v.scalp,beard?.88f*v.beard:0.f);
            V p=v.position;
            if(blink>0&&p.x>templateFace.eye.x){
                const float across=std::abs(std::abs(p.y)-templateFace.eye.y);
                const float lid=smooth((.022f-across)/.008f)*smooth((.016f-std::abs(p.z))/.01f)*blink;
                p.z=mix(p.z,-.002f,lid);
                p.x+=.0017f*lid;
            }
            posed[i]={head.place(p+V(.016f,0,0)),face.rotate(v.normal),mix(tint,brow,coverage)};
        }
        for(auto i:templateFace.corners)triangles.push_back(posed[i]);
        const auto eye=templateFace.eye;
        for(float sign:{-1.f,1.f}){
            V pupil=V(eye.x+.016f,eye.y*sign,-.002f*blink);
            const float open=1-.95f*blink;
            head.ellipsoid(pupil,{.017f,.017f,.017f*open},ivory*.81f,6,10);
            const float gaze=clamp(w.look*.004f,-.0024f,.0024f);
            head.ellipsoid(pupil+V(.016f,gaze,0),{.0021f,.0073f,.0073f*open},hair,5,10);
            head.ellipsoid(pupil+V(.018f,gaze-.002f,.0027f*open),{.001f,.0014f,.0014f*open},ivory,3,6);
        }
    }else{
        head.ellipsoid({-.005f,0,.014f},{.121f,.099f,.132f},skin,far?4:7,edges+2);
        head.ellipsoid({.027f,0,-.057f},{.076f,.082f,.079f},beard?hair:skin,5,edges);
    }
    if(robe&&detailed){
        const V cloth=scarf?mix(accent,ink,.62f):ivory;
        head.drape(scarf,cloth,ink,sway*10,w.look);
    }else if(robe){
        V cloth=scarf?accent*.79f:ivory;
        head.ellipsoid({-.021f,0,.09f},{.153f,.127f,.098f},cloth,5,edges);
        head.ellipsoid({-.097f,0,-.055f},{.076f,.14f,.223f},cloth,5,edges);
        if(tunic)head.ring({-.015f,0,.103f},{-.015f,0,.129f},{.158f,.133f},{.155f,.127f},ink);
        if(!far)for(float side:{-1.f,1.f})
            head.ellipsoid({-.019f,.106f*side,-.082f},{.098f,.03f,.217f},cloth,5,edges);
    }else{
        if(!detailed)head.ellipsoid({-.022f,0,.085f},{.133f,.114f,.089f},hair,far?3:6,edges);
        if(!far){
            if(!detailed||longHair)head.ellipsoid({-.086f,0,.013f},{.062f,.102f,.117f},hair,5,edges);
            if(longHair&&!bun){
                head.ellipsoid({-.114f,0,-.062f},{.068f,.096f,.187f},hair,7,edges);
                for(float side:{-1.f,1.f})head.ellipsoid({-.027f,.08f*side,-.056f},{.068f,.031f,.172f},hair,6,edges);
            }
            if(cap){
                head.ellipsoid({-.011f,0,.104f},{.151f,.124f,.085f},pants,5,edges);
                head.ellipsoid({.123f,0,.072f},{.117f,.114f,.013f},pants,4,edges);
            }else if(bun){
                head.ellipsoid({-.13f,0,.097f},{.071f,.072f,.074f},hair,5,edges);
            }else if(close&&id%3==0&&!longHair){
                for(int k=-2;k<=2;++k)
                    head.ellipsoid({.077f-.009f*k*k,.038f*k,.122f},{.047f,.045f,.043f},hair,5,8);
            }
        }
    }
    if(!far){
        if(!detailed)head.ellipsoid({.113f,0,-.019f},{.019f,.016f,.032f},skin*.96f,5,8);
        if(!detailed)head.ellipsoid({.106f,0,-.067f},{.009f,.031f,.007f},pigment(0x83433a),4,8);
        for(float side:{-1.f,1.f}){
            const V eye{detailed?.099f:.108f,side*.042f,.006f};
            if(!detailed&&!scarf)head.ellipsoid({-.011f,side*.103f,-.008f},{.021f,.017f,.03f},skin,4,edges);
            if(!detailed)head.ellipsoid(eye+up(.024f),{.009f,.027f,.0058f},hair,3,8);
            if(glasses){
                head.ellipsoid(eye+V(.009f,0,0),{.015f,.043f,.024f},ink,5,edges);
                head.ellipsoid(eye+V(-.036f,.044f*side,.01f),{.059f,.009f,.005f},ink,3,6);
            }else if(!detailed){
                if(close)head.ellipsoid(eye,{.008f,.018f,.008f},ivory,4,8);
                head.ellipsoid(eye+V(.006f,0,0),{.006f,.009f,.008f},hair,4,8);
            }
        }
    }
    for(int k=0;k<2;++k){
        const float sign=k?1.f:-1.f;
        const float step=std::fmod(w.phase+.5f*k,1.f);
        const float flight=sat((step-.58f)/.42f);
        const float footX=(step<.58f?.29f-step:.58f*(smooth(flight)-.5f))*1.19f*pace;
        const float lift=(.136f+.103f*w.run)*std::sin(flight*pi)*pace;
        const V hip=pelvis+V(.028f*std::cos(phase)*sign*pace,sign*.092f*width,0);
        const V ankle{footX-sign*.164f*braced+.064f*sign*fall,sign*(.102f+.039f*braced+.085f*fall),.099f+lift+.105f*fall*k};
        const V axis=(ankle-hip).unit();
        const V bend=(V(1,0)-axis*axis.x).unit();
        const V knee=mix(hip,ankle,.507f)+bend*std::sqrt(std::max(.001f,sq(.423f)-.25f*distance2(hip,ankle)));
        if(!clothed){
        if(!robe){
            cut.sleeve(hip,knee,.1f,.073f,pants);
            cut.sleeve(knee,ankle+up(.026f),.076f,.059f,pants*.93f);
        }else cut.sleeve(knee,ankle+up(.02f),.064f,.055f,shirt*.94f);
        const V sole=ankle+V(.058f,0,-.09f);
        cut.ring(sole,sole+up(.025f),{.136f,.062f},{.139f,.066f},ivory*.87f);
        cut.ring(sole+up(.025f),ankle,{.139f,.066f},{.081f,.06f},shoe);
        cut.ring(ankle,ankle+up(.035f),{.081f,.06f},{},shoe);
        }
        V shoulder=chest+V(-.043f*sign*std::cos(phase)*pace,sign*.2f*width,.028f);
        const float swing=-(.49f+.25f*w.run)*std::cos(step*tau-.18f)*pace;
        V elbow=shoulder+V(.317f*std::sin(swing-.11f),sign*.052f,-.317f*std::cos(swing-.11f));
        V wrist=elbow+V(.266f*std::sin(swing+.36f+w.run),sign*-.026f,-.266f*std::cos(swing+.36f+w.run));
        const float waving=k?w.wave:0.f,phone=k?0.f:w.phone;
        const float guard=std::max(braced,w.flinch*.71f)*(1-fall);
        const float hand=k?w.punch:0.f;
        float wind=k?smooth((w.windup-.52f)/.17f):0.f;
        elbow=mix(elbow,shoulder+V(.103f,.247f,.131f),waving);
        wrist=mix(wrist,shoulder+V(.131f,.267f+.093f*std::sin(w.greet*15),.425f),waving);
        elbow=mix(elbow,shoulder+V(.087f,-.05f,-.289f),phone);
        wrist=mix(wrist,shoulder+V(.167f,.104f,-.052f),phone);
        elbow=mix(elbow,shoulder+V(.153f-.169f*wind+.137f*hand,sign*.05f,-.264f+.301f*hand),guard);
        wrist=mix(wrist,shoulder+V(.247f-.153f*wind+.334f*hand,-sign*(.088f+.087f*hand),.05f+.064f*hand),guard);
        elbow=mix(elbow,shoulder+V(.043f,sign*.28f,-.18f),fall);
        wrist=mix(wrist,shoulder+V(.032f,sign*.44f,-.4f),fall);
        if(clothed){
            const auto& j=outfit->joints;
            const int i=2+k*6;
            bones[i].align(j[i],j[i+1],shoulder,elbow);
            bones[i+1].align(j[i+1],j[i+2],elbow,wrist);
            bones[i+2]=bones[i+1];bones[i+2].from=j[i+2];bones[i+2].origin=wrist;
            bones[i+2].length=1;
            bones[i+3].align(j[i+3],j[i+4],hip,knee);
            bones[i+4].align(j[i+4],j[i+5],knee,ankle);
            bones[i+5].from=j[i+5];bones[i+5].origin=ankle+up(j[i+5].z-.099f);
        }else{
            cut.sleeve(shoulder,elbow,.079f,longSleeve?.059f:.057f,shirt);
            cut.sleeve(elbow,wrist,.056f,.037f,longSleeve?shirt*.92f:skin);
        }
        const V center=wrist+(wrist-elbow).unit()*.057f;
        const V handSize=mix(V(.044f,.036f,.072f),V(.058f,.049f,.05f),guard);
        if(!clothed)cut.ellipsoid(center,handSize,skin,far?3:5,edges);
        if(!far){
            if(!clothed)cut.ellipsoid(shoulder,{.086f,.078f,.083f},shirt,5,edges);
            if(close){
                if(!clothed)cut.ellipsoid(center+V(.024f,-sign*.03f,.011f),{.023f,.02f,.036f},skin*.93f,4,8);
                if(k&&id%3==1)cut.sleeve(wrist,wrist+(elbow-wrist)*.038f,.042f,.042f,ink);
                if(phone>.6f){
                    cut.ellipsoid(center+V(.004f,.009f,.054f),{.019f,.049f,.093f},ink,4,8);
                    cut.ellipsoid(center+V(-.01f,.009f,.064f),{.008f,.037f,.067f},pigment(0x74a3c1),3,8);
                }
            }
        }
    }
    if(outfit){
        const V tint[]={shirt,robe?shirt:pants,{1,1,1},skin};
        posed.resize(outfit->mesh.size());
        for(size_t i=0;i<outfit->mesh.size();++i){
            const auto& v=outfit->mesh[i];
            const auto& binding=outfit->binding[i];
            const auto& primary=bones[binding[0]];
            const auto& secondary=bones[binding[1]];
            const V dye=tint[binding[2]];
            V point=v.point;
            // Curl the fingers toward the palm as a guard closes.
            if((binding[0]==4||binding[0]==10)&&binding[2]==3){
                V d=point-primary.from;
                float amount=std::max(braced,w.flinch)*smooth((d.length()-.065f)/.08f)*.54f;
                point-=d*amount;
            }
            V p=primary.point(point),n=primary.rotation.rotate(v.normal);
            if(v.blend>.0001f){
                p=mix(p,secondary.point(point),v.blend);
                V blend=mix(n,secondary.rotation.rotate(v.normal),v.blend);
                if(blend.len2()>.001f)n=blend.unit();
            }
            const V cloth=robe&&binding[2]<2?mix(v.tint,V(1,1,1),.78f):v.tint;
            posed[i]={cut.place(p),pose.rotate(n),{cloth.x*dye.x,cloth.y*dye.y,cloth.z*dye.z}};
        }
        const auto& indices=outfit->corners;
        for(size_t i=0;i<indices.size();i+=3){
            // The full-length robe replaces the trousers. Retain cuffs at the
            // ankles so a long step does not expose a gap above the shoes.
            const auto a=indices[i],b=indices[i+1],c=indices[i+2];
            if(robe&&outfit->binding[a][2]==1&&outfit->binding[b][2]==1&&outfit->binding[c][2]==1&&
               std::max({outfit->mesh[a].point.z,outfit->mesh[b].point.z,outfit->mesh[c].point.z})>.205f)continue;
            triangles.insert(triangles.end(),{posed[a],posed[b],posed[c]});
        }
    }
    if(fall>0||clothed){
        float minZ=w.p.z+4;
        for(size_t i=first;i<triangles.size();++i)minZ=std::min(minZ,triangles[i].position.z);
        for(size_t i=first;i<triangles.size();++i)triangles[i].position.z+=w.p.z+.014f-minZ;
    }
}
}
