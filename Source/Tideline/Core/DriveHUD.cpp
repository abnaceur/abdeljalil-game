#include "DriveHUD.h"
#include "Ink.h"

namespace td {
using namespace style;
static constexpr float square=7.f/2048.f;

bool Hud::load(Reader data){
    if(!data.tag("TDT1"))return false;
    for(int k=0;k<4;++k){
        if(!data.read(glyphs.data()+96*k,96*sizeof(Glyph)))return false;
        cap[k]=data.get<float>();
        if(!(cap[k]>0&&cap[k]<512))return false;
    }
    return data.done();
}
void Hud::tri(Vertex2 a,Vertex2 b,Vertex2 c) {
    if(frame.layers.empty()||texture!=frame.layers.back().texture)
        frame.layers.push_back({texture,int(frame.vertices.size()),0});
    frame.layers.back().count+=3;
    for(Vertex2 p:{a,b,c}){
        p.x*=scale;p.y*=scale;
        if(alpha<1)p.color=fade(p.color,alpha);
        frame.vertices.push_back(p);
    }
}
void Hud::quad(float x,float y,float dx,float dy,unsigned c,float u,float v,float du,float dv) {
    const Vertex2 a{x,y,u,v,c},b{x+dx,y,u+du,v,c},d{x,y+dy,u,v+dv,c},e{x+dx,y+dy,u+du,v+dv,c};
    tri(a,b,e);tri(a,e,d);
}
void Hud::box(float x,float y,float dx,float dy,unsigned c) {
    quad(x,y,dx,dy,c,square,square,0,0);
}
void Hud::slant(float x,float y,float dx,float dy,unsigned col,float cut) {
    poly({x+cut,y},{x+dx+cut,y},{x+dx,y+dy},col);
    poly({x+cut,y},{x+dx,y+dy},{x,y+dy},col);
}
void Hud::grad(float x,float y,float dx,float dy,unsigned a,unsigned b,bool vertical){
    const Vertex2 tl{x,y,square,square,a},tr{x+dx,y,square,square,vertical?a:b},
        bl{x,y+dy,square,square,vertical?b:a},br{x+dx,y+dy,square,square,b};
    tri(tl,tr,br);tri(tl,br,bl);
}
void Hud::poly(V a,V b,V c,unsigned col) {
    if((b-a).cross2(c-a)<0)std::swap(b,c);
    tri({a.x,a.y,square,square,col},{b.x,b.y,square,square,col},{c.x,c.y,square,square,col});
}
void Hud::line(V a,V b,float weight,unsigned col) {
    const V n=(b-a).right().unit()*(weight*.5f);
    poly(a-n,b-n,b+n,col);poly(a-n,b+n,a+n,col);
}
void Hud::circle(V c,float r,unsigned col,int n) {
    V prev={r,0};
    for(int i=1;i<=n;++i){
        V v=dir(tau*i/n)*r;
        poly(c,c+prev,c+v,col);prev=v;
    }
}
void Hud::arc(V center,float r,float start,float end,float weight,unsigned col,int n) {
    V prev=dir(start);
    for(int i=1;i<=n;++i){
        V ray=dir(mix(start,end,float(i)/n));
        const float left=r-weight*.5f,right=r+weight*.5f;
        poly(center+prev*left,center+prev*right,center+ray*left,col);
        poly(center+prev*right,center+ray*right,center+ray*left,col);
        prev=ray;
    }
}
float Hud::width(string_view s,float size,Font font,float spacing) const {
    float sum=0;
    for(unsigned char c:s)if(c>=32&&c<=127)sum+=glyphs[int(font)*96+c-32].advance*size+spacing;
    return std::max(0.f,sum-spacing);
}
void Hud::text(string_view s,float x,float y,float size,unsigned col,Font font,float align,float spacing,bool shade) {
    if(shade)text(s,x+1,y+std::max(2.f,size*.049f),size,0x8e03111d,font,align,spacing);
    if(align)x-=width(s,size,font,spacing)*align;
    const float d=size/cap[int(font)];
    for(unsigned char c:s) {
        if(c<32||c>127)continue;
        const auto& g=glyphs[int(font)*96+c-32];
        if(c!=' ')quad(x+g.left*size,y+g.top*size,g.w*d,g.h*d,col,
                        g.x/2048.f,g.y/2048.f,g.w/2048.f,g.h/2048.f);
        x+=g.advance*size+spacing;
    }
}
void Hud::area(float x,float y,float dx,float dy,int id){
    game->targets.push_back({x/w,y/h,(x+dx)/w,(y+dy)/h,id});
}
void Hud::key(string_view label,float x,float y,float size){
    const float dx=std::max(size,width(label,size*.47f,strong)+size*.56f);
    box(x,y+2,dx,size,0xa9030c17);
    box(x,y,dx,size,paper);
    text(label,x+dx*.5f,y+size*.262f,size*.47f,ink,strong,.5f);
}
void Hud::prompt(string_view button,string_view label,float x,float y) {
    key(button,x,y,26);
    text(label,x+std::max(26.f,width(button,12.22f,strong)+14.56f)+11,y+6,14,paper,strong,0,.15f,true);
}
void Hud::emblem(float x,float y,float r,unsigned c) {
    // Three cuts across the same sloping edge as the title.
    slant(x+.21f*r,y,r*1.63f,r*.26f,c,r*.08f);
    slant(x+.06f*r,y+r*.37f,r*1.19f,r*.21f,c,r*.07f);
    slant(x+.54f*r,y+r*.68f,r*.48f,r*.32f,c,r*.11f);
    slant(x+r*1.36f,y+r*.37f,r*.29f,r*.21f,c,r*.07f);
}
const Frame& Hud::loading(int widthPx,int heightPx,float progress,string_view status){
    frame.vertices.clear();frame.layers.clear();
    if(widthPx<1||heightPx<1)return frame;
    alpha=1;texture=0;game=nullptr;
    scale=std::min(widthPx/1536.f,heightPx/900.f);
    w=widthPx/scale;h=heightPx/scale;
    const float left=std::max(103.f,(w-1450)*.5f);
    const float mid=h*.5f;
    const float side=std::max(h,w);
    texture=1;
    quad((w-side)*.5f,(h-side)*.5f,side,side,0xffeedddd,.024f,.015f,.72f,.72f);
    texture=0;
    grad(0,0,w,h,0xff041521,0x24071929);
    grad(0,0,w,h,0x18091828,0xbb081924,true);
    const float x=w*.733f;
    for(int i=1;i<4;++i)arc({x,mid},99.f*i,0,tau,1.25f,0x4cb3d1d7,144);
    for(int j=0;j<60;++j){
        const V offset=dir(tau*j/60);
        const bool mainTick=j%5==0;
        line(V{x,mid}+offset*(mainTick?272:288),V{x,mid}+offset*297,mainTick?2.f:1.f,mainTick?0x99e3f0ee:0x77e3f0ee);
    }
    arc({x,mid},306,-pi*.5f,-pi*.5f+tau*progress,5,gold,144);
    circle({x,mid},24,0x55ffce2d);
    circle({x,mid},10,gold);
    circle({x,mid},4,ink);
    emblem(left+8,mid-124,25,gold);
    text("ABU DHABI",left+75,mid-120,17,gold,strong,0,5.9f);
    text("TIDELINE",left-5,mid-65,108,paper,display,0,-1.9f);
    text("AL MARYAH   /   AL REEM   /   MINA ZAYED",left+3,mid+97,15,muted,strong,0,3.8f);
    const float bottom=h-117;
    // The native platform displays a static bitmap before loading the map.
    if(status.empty()){
        text("Map data (c) OpenStreetMap contributors   /   openstreetmap.org/copyright",left,bottom,12,muted);
        return frame;
    }
    text(status,left,bottom-49,20,paper,strong);
    text(to_string(int(progress*100+.5f))+"%",w-left,bottom-51,24,gold,numbers,1,.7f);
    box(left,bottom,w-2*left,4,0x40b5c7cc);
    box(left,bottom,(w-2*left)*progress,4,gold);
    text("Map data (c) OpenStreetMap contributors   /   openstreetmap.org/copyright",left,bottom+37,11,muted);
    return frame;
}
const Frame& Hud::draw(DriveGame& state,int widthPx,int heightPx){
    frame.vertices.clear();frame.layers.clear();state.targets.clear();
    if(widthPx<1||heightPx<1)return frame;
    game=&state;texture=0;alpha=1;
    scale=std::min(widthPx/1536.f,heightPx/900.f);
    w=widthPx/scale;h=heightPx/scale;
    minX=std::max(0.f,(w-1760)*.5f);
    if(game->page==Page::World){
        if(game->gp.active())marinaOverlay();
        else overlay();
    }
    else if(game->gridPreview())missions();
    else if(game->page==Page::Standings)standings();
    else if(game->page==Page::Photo){
        if(game->pageTime<3.6f) {
            alpha=sat((3.6f-game->pageTime)*2);
            const float x=w*.5f-341;
            slant(x,h-97,682,55,0xdd071824);
            prompt(game->usingPad?"RS":"MOUSE","Orbit",x+35,h-83);
            prompt(game->usingPad?"LT / RT":"WHEEL","Zoom",x+186,h-83);
            prompt(game->usingPad?"X":"F12","Save photo",x+332,h-83);
            prompt(game->usingPad?"B":"ESC","Resume",x+523,h-83);
            alpha=1;
        }
    } else if(game->page==Page::Title)title();
    else if(game->page==Page::Garage)garage();
    else panel();
    if(game->photoTime>0&&(game->live()||game->page==Page::Photo)) {
        const float span=width(game->photoStatus,16,strong)+62;
        alpha=sat(game->photoTime*3);
        slant((w-span)*.5f,122,span,50,0xdd071824);
        text(game->photoStatus,w*.5f,138,16,paper,strong,.5f);
        alpha=1;
    }
    return frame;
}
} // namespace td
