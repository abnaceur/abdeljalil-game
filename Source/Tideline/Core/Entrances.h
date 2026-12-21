#pragma once
#include "DriveTypes.h"

namespace td {
// The Waterfront level supplies both panel transforms in UE world coordinates.
struct Panel {
    std::string mesh;
    V closed,open;
    V position(float fraction) const {return mix(closed,open,smooth(fraction));}
};
struct Entrance {
    V p;
    float yaw=0,halfWidth=0,height=0;
    std::array<Panel,2> leaves;
    V outward() const {return dir(yaw);}
    V position(float x,float y=0,float z=0) const {
        V f=outward();return p+f*x+f.right()*y+up(z);
    }
    V local(V point) const {
        V f=outward(),d=point-p;return {d.dot(f),d.dot(f.right()),d.z};
    }
};
constexpr size_t entranceCount=13;
struct DoorState {
    float open=0,hold=0;
    bool approached=false,inside=false;
};
}
