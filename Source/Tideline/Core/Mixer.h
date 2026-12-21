#pragma once
#include "DriveGame.h"

namespace td {
// Stereo 44.1 kHz sound, fed to an Unreal procedural sound wave or an SDL output queue.
class Mixer {
    struct Sample {std::vector<std::int16_t> wave;int channels=1;};
    struct Voice {
        int clip=-1;
        double phase=0;
        float gain=0,rate=1,pan=0;
        bool loop=false;
    };
    static constexpr int firstLoop=int(Sfx::Size);
    enum Loop { Engine,Skid,Wind,PassLeft,Shore,Theme,Radio,V8,V12,Electric,Regen,Fan,Thrust,
                Tread,Reverse,Foyer,PassRight,Scrape,Freeway,AllNight,HotRoad,EVLeft,EVRight,Reprise,loopCount };
    // Passing EVs share the motor recording and have separate playback heads.
    static constexpr int bankLoops=EVLeft;
    std::array<Sample,firstLoop+bankLoops> samples;
    std::array<Voice,32> voices;
    std::array<Voice,loopCount> loops;
    std::array<float,loopCount> level{},pitch{},balance{};
    float master=0,effects=0;
    int tuned=-1;
    unsigned lastTune=0;
public:
    static constexpr int hz=44100;
    bool load(Reader data);
    void update(DriveGame& game);
    void render(std::int16_t* dest,int frames);
};
}
