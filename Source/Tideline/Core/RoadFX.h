#pragma once
#include "DriveGame.h"
namespace td {
struct FXPoint {V p,color;float alpha;};
static_assert(sizeof(FXPoint)==28);

struct Corner {
    float distance=0,radians=0,pace=0;
    bool brake=false;
};
Corner nextCorner(const DriveGame& game);
class RoadFX {
    void strip(V a,V b,V side,V rgb,float nearAlpha,float farAlpha);
    void billow(V center,V x,V y,V rgb,float alpha);
public:
    std::vector<FXPoint> triangles;
    void gather(const DriveGame& game);
};
}
