#pragma once
#include "DriveTypes.h"

namespace td {
constexpr int gridSize=8;
constexpr float circuitLength=5281.f;
constexpr int circuitPlace=66;
using Grid=std::array<int,gridSize>;
constexpr Grid driverIds{0,1,2,3,4,5,6,7};
constexpr Grid awards{15,12,10,8,6,4,2,1};
constexpr std::array<const char*,gridSize> drivers{"Abdeljalil","S. Haddad","L. Costa","M. Aziz",
                                                  "K. Ito","Y. Nasser","A. Silva","R. Noor"};
constexpr std::array<const char*,3> rounds{"Opening sprint","Reverse grid","Grand final"};
constexpr std::array<const char*,3> numbersOnCars{"07","22","41"};
constexpr float gridCountdown=4.f;
inline int gridLights(float remaining){
    return remaining<=0?0:std::min(5,1+int((gridCountdown-remaining)/.7f));
}
struct CircuitPoint {
    V p;
    float yaw=0,pitch=0,bend=0,left=0,right=0,pace=0;
    V offset(float lateral) const {return p+dir(yaw).right()*lateral;}
};
// Distances are measured from the chequered stripe. Negative values are on
// the grid and any number of laps can be sampled across the timing line.
CircuitPoint marinaPoint(float metres);
int marinaTurn(float metres,float& until);

struct Tournament {
    int choice=-1,round=0;
    Grid points{},order=driverIds;
    float bestLap=0;
    int bestFinish=0,titles=0;
    bool assist=true;
    bool pending() const {return choice>=0&&round<int(rounds.size());}
    bool valid() const;
    Grid standings() const;
};
struct Racer {
    float metres=0,offset=0,lateral=0,steer=0,target=0,energy=1;
    float lapStart=0,lastLap=0,fastest=0,finishTime=0,pace=1,reaction=0;
    int laps=0;
    float planIn=0;
    bool boosting=false,charging=false;
};
struct GrandPrix {
    int round=-1,laps=1;
    double seconds=0;
    float countdown=gridCountdown,reset=0,lapBanner=0;
    float brakeHint=0,wallTime=0;
    bool best=false,fullMap=false;
    Grid order=driverIds;
    std::array<Racer,gridSize> field{};
    bool active() const {return round>=0;}
    bool cleared(int id) const {
        return id&&field[id].finishTime>0&&field[id].metres>=circuitLength*laps+170;
    }
    int rank(int id=0) const {return int(std::find(order.begin(),order.end(),id)-order.begin())+1;}
};
}
