#pragma once
#include "DriveHUD.h"
#include <cstdio>

namespace td::style {
using std::string;
using std::string_view;
using std::to_string;
constexpr auto strong=Font::Strong, display=Font::Display, numbers=Font::Numbers, sans=Font::Sans;
constexpr unsigned paper=0xfff6faf6, muted=0xffb9cbd0, subdued=0xff8ca6b1, gold=0xffffd33f,
    mint=0xff56efd1, coral=0xffff6a4c, foam=0xfffaffff, ink=0xff071824, slate=0xff102939, black=0xff010711;
inline unsigned fade(unsigned col,float opacity) {
    return (col&0xffffffu) | (unsigned((col>>24)*sat(opacity)+.5f)<<24);
}
inline string two(int i) {return (i>=0&&i<10?"0":"")+to_string(i);}
inline string clockText(float elapsed,bool tenths=true){
    int ticks=int(std::round(clamp(elapsed,0,99999)*100));
    string t=two(ticks/6000)+":"+two(ticks/100%60);
    if(tenths)t+="."+two(ticks%100);
    return t;
}
inline string decimal(float value) {
    char out[40];std::snprintf(out,sizeof(out),"%.1f",double(value));return out;
}
inline string distanceText(float metres,bool imperial=false) {
    if(imperial){
        if(metres<160.93f)return to_string(int(metres*3.28084f+.5f))+" ft";
        return decimal(metres*.000621371f)+" mi";
    }
    if(metres<999.5f)return to_string(int(metres+.5f))+" m";
    return decimal(metres*.001f)+" km";
}
inline string caps(string_view val) {
    string s(val);for(auto& c:s)if(c>='a'&&c<='z')c+='A'-'a';
    return s;
}
inline float pulse(float t){return .5f+.5f*std::sin(t);}
} // namespace td::style
