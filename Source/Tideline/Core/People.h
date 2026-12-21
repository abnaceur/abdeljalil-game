#pragma once
#include "Islands.h"

namespace td {
struct Walkway {Route path;V center;float radius=0;};
// One persistent entry per active lane. The renderer receives a snapshot,
// never a second set of guessed positions.
struct Pedestrian {
    V p;
    float yaw=0,size=1,phase=0,pace=1;
    unsigned style=0;
    int lane=-1;
    float time=0,guard=0,punch=0,flinch=0,fall=0,wave=0,run=0,look=0,phone=0;
    float balance=1,duel=0,windup=0,cooldown=0,down=0,hurt=0,scare=0,greet=0;
    float floorZ=0,vertical=0,spin=0,unsteady=0;
    V velocity{};
    bool fallen() const {return down>0;}
};
struct Fight {
    int target=-1;
    float focus=0,flash=0,hit=0,combo=0,energy=1,balance=1;
    float elapsed=0,lock=0,recovery=0,guard=0;
    bool alternate=false,connected=false,covered=false;
    int queued=0;
    float buffer=0;
    bool active() const {return focus>0||lock>0;}
};
}
