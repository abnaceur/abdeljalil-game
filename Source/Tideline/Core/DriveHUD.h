#pragma once
#include "DriveGame.h"
#include <string_view>

namespace td {
struct Vertex2 {
    float x,y,u,v;
    std::uint32_t color;
};
struct Layer {
    int texture=0;
    int first=0,count=0;
};
struct Glyph {float x,y,w,h,left,top,advance;};
struct Frame {
    std::vector<Vertex2> vertices;
    std::vector<Layer> layers;
};
enum class Font {Sans,Strong,Display,Numbers};
class Hud {
    std::array<Glyph,384> glyphs{};
    std::array<float,4> cap{};
    Frame frame;
    DriveGame* game=nullptr;
    float w=1600,h=900,scale=1,alpha=1,minX=0;
    int texture=0;
    void tri(Vertex2 a,Vertex2 b,Vertex2 c);
    void quad(float x,float y,float width,float height,unsigned color,float u,float v,float du,float dv);
    void box(float x,float y,float width,float height,unsigned color);
    void slant(float x,float y,float width,float height,unsigned col,float cut=10);
    void grad(float x,float y,float width,float height,unsigned a,unsigned b,bool vertical=false);
    void poly(V a,V b,V c,unsigned col);
    void line(V a,V b,float weight,unsigned col);
    void arc(V center,float r,float a,float b,float weight,unsigned col,int count);
    void circle(V center,float radius,unsigned col,int n=24);
    float width(std::string_view text,float size,Font font,float spacing=0) const;
    void text(std::string_view value,float x,float y,float size,unsigned col,Font font=Font::Sans,float align=0,float spacing=0,bool shade=false);
    void key(std::string_view label,float x,float y,float size=24);
    void area(float x,float y,float width,float height,int id);
    void emblem(float x,float y,float radius,unsigned color);
    void title();
    void panel();
    void garage();
    void choices();
    void eventPage();
    void jobsPage();
    void delivered();
    void courierOverlay();
    void routePreview(const Route& r,float d,float cx,float y);
    void mapPage();
    void controls();
    void options();
    void result();
    void overlay();
    void dial();
    void radar();
    void direction();
    void chart(float x,float y,float size,V center,float span,float angle,bool round,bool detail);
    void routeLine(int event,V origin,float size,V center,float span,float angle,bool round);
    void pathLine(const Route& t,float total,float progress,V origin,float size,V center,float span,float angle,bool round);
    void selection(int id,float x,float y,float length,float height,std::string_view value);
    void companionToggle(float x,float y,float length,float height);
    void missionRow(float x,float y,float length,float height);
    void raceFlag(float x,float y,float size,unsigned color);
    void circuitDiagram(float x,float y,float span,bool live);
    void missions();
    void standings();
    void marinaOverlay();
    void prompt(std::string_view button,std::string_view label,float x,float y);
    void worldMarker(V target,float startZ,unsigned color,bool gate);
    bool project(V p,V& screen) const;
public:
    bool load(Reader data);
    const Frame& loading(int width,int height,float progress,std::string_view status);
    const Frame& draw(DriveGame& game,int width,int height);
};
}
