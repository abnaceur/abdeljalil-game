#include "Checks.h"
#include "Showcase.h"
#include <set>

using namespace test;
int main(){
    DriveGame game;
    Mixer audio;
    REQUIRE_GAME(game.load(file("Islands")));
    REQUIRE_GAME(audio.load(Reader(file("Sound"))));
    Showcase reel;
    std::set<std::string> scenes;
    int peak=0;
    std::uint64_t samples=0;
    while(reel.advance(game,audio)){
        REQUIRE_GAME(game.center().finite()&&game.camera.eye.finite()&&game.camera.fov>0);
        REQUIRE_GAME(reel.frames<=4200);
        scenes.insert(reel.name);
        samples+=reel.samples.size();
        for(const auto value:reel.samples)peak=std::max(peak,std::abs(int(value)));
    }
    if(reel.error)std::fprintf(stderr,"Failed at %s, %s\n",reel.name,reel.error);
    REQUIRE_GAME(!reel.error&&reel.frames>=2600&&reel.frames<=3200);
    REQUIRE_GAME(scenes.count("gold")&&scenes.count("delivered")&&scenes.count("after-dark"));
    REQUIRE_GAME(samples*reel.rate==2ull*Mixer::hz*reel.frames);
    REQUIRE_GAME(peak>5000&&peak<32767&&game.guided());
    std::printf("Playthrough passed: %d frames in %zu scenes, %.2fs of stereo, peak %d.\n",
                reel.frames,scenes.size(),double(reel.frames)/reel.rate,peak);
}
