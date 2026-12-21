#pragma once
#include "DriveGame.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#define REQUIRE_GAME(expr) do { if(!(expr)){ std::fprintf(stderr,"%s:%d  Failed: %s\n",__FILE__,__LINE__,#expr);std::exit(1); } } while(0)

namespace test {
using namespace td;
inline Bytes file(const char* name){
    std::ifstream in(std::string("Content/DriveData/")+name+".td",std::ios::binary|std::ios::ate);
    REQUIRE_GAME(in);
    Bytes bytes(size_t(in.tellg()));in.seekg(0);
    REQUIRE_GAME(in.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size())));
    return bytes;
}
inline void button(DriveGame& game,Action a){
    Input in;in.press(a);game.tick(1/60.f,in);
}
inline void ticks(DriveGame& game,int frames,const Input& in={}){
    for(int i=0;i<frames;++i){
        game.tick(1/60.f,in);
        REQUIRE_GAME(game.center().finite()&&game.camera.eye.finite());
    }
}
inline bool heard(DriveGame& g,Sfx value){
    for(const auto& effect:g.sounds)if(effect.which==value)return true;
    return false;
}
}
