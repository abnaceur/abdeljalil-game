#pragma once
#include "Mixer.h"

namespace td {
// A private, fixed-step playthrough shared by both renderers. The game remains
// responsible for movement, camera, traffic, sound, parking and scorekeeping.
class Showcase {
    int section=0,tick=0;
public:
    static constexpr int rate=30;
    static constexpr int samplesPerFrame=2*Mixer::hz/rate;
    std::array<std::int16_t,samplesPerFrame> samples{};
    int frames=0;
    const char* name="title";
    const char* error=nullptr;
    bool advance(DriveGame& game,Mixer& mixer);
};
}
