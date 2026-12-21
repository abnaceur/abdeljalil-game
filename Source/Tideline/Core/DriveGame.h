#pragma once
#include "Islands.h"
#include "Entrances.h"
#include "People.h"
#include "Marina.h"

namespace td {
enum class Action : unsigned {
    Up,Down,Left,Right,Accept,Back,Pause,Use,Jump,Recover,Map,Events,Camera,Radio,
    Lights,Horn,Wave,Photo,Recenter,FullScreen,Prev,Next,Click,Garage,Snapshot,Jobs,Flight,Time,Strike,Kick,Count
};
static_assert(unsigned(Action::Count)<=32);
constexpr std::uint32_t bit(Action a) {return 1u<<static_cast<unsigned>(a);}
struct Input {
    float forward=0,steer=0,dx=0,dy=0,zoom=0;
    int travel=-1;
    float cursorX=-1,cursorY=-1; // viewport fractions
    bool sprint=false,descend=false,brake=false,holdJump=false,focus=false,lookBack=false,mouseMoved=false,pad=false;
    std::uint32_t buttons=0;
    bool pressed(Action a) const {return (buttons&bit(a))!=0;}
    void press(Action a) {buttons|=bit(a);}
};
enum class Page { Title,World,Pause,Events,Map,Settings,Help,Finish,Quit,Photo,Garage,Jobs,Delivered,PinPoint,
                  Missions,Formula,Standings };
enum class Motion { Idle,Walk,Run,Takeoff,Fly,Land,Wave,Back,Left,Right,Drive,Guard,Jab,Cross,Kick,Cover,Recoil,Recover,Count };
enum class Sfx { Select,Confirm,Cancel,StepA,StepB,Jump,Land,Open,Shut,Ignition,Horn,Crash,Count,Go,Gate,Win,Splash,Discover,Shift,Click,
                 Ready,PowerOff,Lift,Fold,Touchdown,Slide,Chime,StoneA,StoneB,Downshift,Surge,Rattle,ElectricHorn,
                 Panel,Rail,Concrete,Wood,Suspension,Bump,Swing,Punch,Kick,Block,Tumble,Size };
struct Sound {Sfx which;float volume=1,pitch=1,pan=0;};

enum class DriveType { Combustion, Electric, Air };
struct Tuning {
    const char* name;
    int shape; // Body style in the two geometry banks
    unsigned paint;
    float power,topSpeed,grip,base,tyre,halfWidth,height;
    DriveType drive=DriveType::Combustion;
    float flightSpeed=0;
    constexpr bool electric() const {return drive!=DriveType::Combustion;}
    constexpr bool canFly() const {return drive==DriveType::Air;}
    constexpr bool lowRoof() const {return shape==2||shape==5||shape==8;}
    constexpr bool tallRoof() const {return shape==1||shape==7||shape==9;}
    constexpr float halfLength() const {
        if(shape>=10)return 2.75f;
        return shape==4?2.59f:shape==5?2.42f:shape==6?2.37f:shape==7?2.50f:shape==8?2.4f:shape==9?2.51f:2.29f;
    }
};
constexpr std::array<Tuning,14> models{{
    {"Mina S",0,0xe6e8df,6.2f,50,1.00f,2.80f,.35f,.91f,1.48f},
    {"Mina Sport",0,0x305072,7.1f,54,1.05f,2.80f,.35f,.91f,1.48f},
    {"Darb V8",1,0x353e49,6.6f,48,.93f,2.92f,.393f,.96f,1.85f},
    {"Darb LX",1,0xe9e7df,5.9f,46,.94f,2.92f,.393f,.96f,1.85f},
    {"Mina Taxi",3,0xbdc4c6,5.7f,46,1.00f,2.80f,.35f,.91f,1.48f},
    {"Rimal GT",2,0xf45126,9.8f,63,1.21f,2.70f,.352f,.97f,1.32f},
    {"Rimal GT",2,0x00a5a2,9.8f,63,1.21f,2.70f,.352f,.97f,1.32f},
    {"Rimal GT",2,0xca2339,9.8f,63,1.21f,2.70f,.352f,.97f,1.32f},
    {"Sahil Royale",4,0x621c37,8.1f,62,1.10f,3.14f,.379f,.989f,1.56f},
    {"Barq V12",5,0xeab55c,12.9f,82,1.34f,2.76f,.367f,1.02f,1.28f},
    {"Luma E",6,0x81d7ef,12.2f,67,1.23f,2.91f,.365f,.975f,1.45f,DriveType::Electric},
    {"Nawa EX",7,0x00775c,10.5f,57,1.08f,3.01f,.411f,1.01f,1.82f,DriveType::Electric},
    {"Falak Aero",8,0x7944d9,11.5f,65,1.16f,2.82f,.37f,1.01f,1.34f,DriveType::Air,86},
    {"Saqr Air",9,0xeff8fa,9.5f,58,1.07f,3.03f,.407f,1.03f,1.78f,DriveType::Air,72}
}};
constexpr unsigned garageMask=(1u<<models.size())-1u;
// Single seaters are allocated to the circuit grid, never to street parking.
constexpr int firstFormula=int(models.size());
constexpr std::array<Tuning,3> formulas{{
    {"Barq 07",10,0xfa3434,16.35f,96.f,1.075f,3.40f,.358f,1.f,1.17f},
    {"Sahil 22",11,0x00ceb7,16.35f,86.f,1.14f,3.40f,.358f,1.f,1.17f},
    {"Najm 41",12,0xffae11,17.95f,89.f,1.08f,3.40f,.358f,1.f,1.17f}
}};
constexpr auto gridModels=[]{
    std::array<Tuning,formulas.size()+gridSize-1> all{};
    std::copy(formulas.begin(),formulas.end(),all.begin());
    constexpr unsigned colors[]={0x436aff,0xff6227,0x8d4ae8,0xf4f8ff,0x32ce62,0xff3790,0x26466b};
    for(size_t i=0;i<std::size(colors);++i){
        auto& t=all[i+formulas.size()];
        t=formulas[(i+1)%formulas.size()];t.paint=colors[i];
    }
    return all;
}();
constexpr const Tuning& vehicleSpec(int kind){
    return kind<firstFormula?models[kind]:gridModels[kind-firstFormula];
}
constexpr std::array<const char*,models.size()> paints{{"Pearl","Deep blue","Graphite","Shell","Silver","Ember","Lagoon","Carmine",
    "Garnet","Champagne","Glacier","Jade","Amethyst","Porcelain"}};
struct Car : Pose {
    int kind=0;
    float scale=1,speed=0,slip=0,steer=0,roll=0,pitch=0,wheel=0;
    float travel=0,cruise=0,door=0,openSide=-1,deploy=0;
    bool passengerDoor=false;
    float spin=0,loose=0,heave=0,dive=0;
    int path=-1;
    bool stopping=false,lamps=false;
    const Tuning& spec() const {return vehicleSpec(kind);}
    bool singleSeater() const {return kind>=firstFormula;}
    float tonnes() const {
        const auto& model=spec();
        return (model.tallRoof()?2.07f:model.lowRoof()?1.42f:1.64f)*scale*scale+(model.electric()?.31f:0.f);
    }
    V local(float x,float y,float z=0) const {
        const V f=dir(yaw);
        return p+(f*x+f.right()*y+up(z))*scale;
    }
};
struct ActorState : Pose {
    V velocity;
    Motion motion=Motion::Idle,previous=Motion::Idle;
    float clip=0,lastClip=0,blend=1,fade=1,blink=0;
    bool grounded=true;
    void animate(Motion state,float clock,float dt);
};
enum class AirMode { Road, Launch, Cruise, Landing };
struct VehicleState {
    float rpm=.11f,turnRate=0,skid=0,vertical=0,load=0,shiftTimer=0,impact=0,braking=0;
    float regen=0,clearance=0,hoverTarget=0,overrun=0,scrape=0,scrapeSide=0;
    float pitchRate=0,rollRate=0,springRate=0,groundRoll=0,steerRate=0,slipAngle=0;
    AirMode mode=AirMode::Road;
    int gear=1;
    bool airborne=false;
};
struct Fx {
    V p,velocity;
    float life=0,maxLife=1,size=0;
    bool spark=false;
};
struct Mark {V a,b;float age=0;};
struct Challenge {
    const char* title;
    const char* area;
    int track;
    float length; // zero uses the full track
    float gold,silver;
    int vehicle;
};
constexpr std::array<Challenge,12> events{{
    {"Bridge Sprint","Al Maryah to Al Reem",0,935,38,51,5},
    {"Garden Dash","Al Fay Park",5,0,54,66,-1},
    {"Canal Express","Shams to Central Park",2,0,111,150,1},
    {"Waterfront Run","ADGM Promenade",3,335,80,98,-1},
    {"Fountain Trail","Reem Central Park",4,0,109,128,-1},
    {"Mangrove Loop","Mangrove Place",1,0,255,339,6},
    {"Gate Circuit","The Gate Towers",0,0,290,385,7},
    {"Campus Express","ADGM to 42 Abu Dhabi",6,0,210,265,5},
    {"Harbour Run","42 to Marsa Mina",7,0,165,213,10},
    {"Through 42","42 Abu Dhabi",8,0,30,42,-1},
    {"Marsa Dash","Marsa Mina",9,0,9,12,-1},
    {"Water Garden","Al Maryah Island",10,0,30,42,-1}
}};
struct ChallengeState {
    int id=-1,next=0,medal=0;
    float progress=0,seconds=0,countdown=0,error=0,lastSplit=0,delta=0;
    bool record=false;
    std::vector<float> gates;
    bool active() const {return id>=0;}
    const Challenge& info() const {return events[id];}
};

struct CourierJob {
    const char* title;
    const char* pickup;
    const char* destination;
    const char* cargo;
    int track,vehicle;
    float start,end,express;
};
constexpr std::array<CourierJob,5> jobs{{
    {"Morning edition","Al Maryah Blvd","Market Street","First prints",0,1,55,328,31},
    {"Across the water","South Plaza","Reem Marina","Studio keys",1,2,32,609,46},
    {"Under the arches","Al Reem Street","Shams Boutik","Gallery passes",0,0,2150,3230,77},
    {"Canal side","Shams Boutik","Central Park","Film reels",2,7,40,1515,92},
    {"The last ferry","Mangrove Place","North Quay","Charts",1,6,2990,5290,131}
}};
enum class ParcelStage { Pickup,Transit,OnFoot };
struct Delivery {
    int id=-1,vehicle=-1;
    ParcelStage stage=ParcelStage::Pickup;
    V pickup,park,drop;
    float progress=0,error=0,seconds=0,routeTimer=0;
    bool parked=false,clean=true,record=false;
    bool active() const {return id>=0;}
    const CourierJob& info() const {return jobs[id];}
};
// The first three values keep the lighting indices used by existing profiles.
constexpr std::array<const char*,5> daylight{{"Day","Sunset","Night","Sunrise","Midday"}};
struct Song {const char* title;const char* artist;};
constexpr std::array<Song,5> playlist{{
    {"Freeway Fumes","Zane Little Music"},{"All Night Road","iamoneabe"},
    {"Hot Roadway","MintoDog"},{"Causeway","Tideline"},{"Island Breeze","Tideline"}
}};
struct RadioState {
    int song=0;
    float progress=0,banner=0;
    unsigned tune=0;
    void skip(int delta){
        song=(song+int(playlist.size())+delta)%int(playlist.size());
        ++tune;progress=0;banner=5.5f;
    }
};
struct Settings {
    int sound=8,music=4,sensitivity=5,quality=1,light=0,traffic=1,units=0,invert=0;
    bool showCompanion=false;
};
struct Profile {
    Settings cfg;
    Tournament tournament;
    std::array<float,events.size()> records{};
    unsigned places=0,garage=0;
    std::uint64_t islands=0;
    bool visited(int id) const {
        return isLandmark(id)&&(id<travelCount?(places&(1u<<id)):
                              (islands&(std::uint64_t(1)<<(id-districtStart))));
    }
    void visit(int id) {
        if(!isLandmark(id))return;
        if(id<travelCount)places|=1u<<id;
        else islands|=std::uint64_t(1)<<(id-districtStart);
    }
    std::array<float,jobs.size()> deliveries{};
    unsigned clean=0;
    int completedJobs() const;
    float metres=0;
    int lastPlace=5;
    Bytes encode() const;
    bool decode(const Bytes& b);
    int medals() const;
    int discovered() const;
};
struct HitArea {
    float left,top,right,bottom; // fractions
    int row;
    bool includes(float x,float y) const {return x>=left&&x<=right&&y>=top&&y<=bottom;}
};

struct PinPoint {
    V center=chartOrigin+V(chartSpan/2,chartSpan/2),cursor,landing;
    float span=chartSpan;
    bool custom=false,valid=false;
    void focus(int id){
        auto view=chartView(id);
        center=view.center;span=view.span;
        custom=valid=false;
    }
    // Distinct from the numbered destinations and tab hit areas.
    static constexpr int chart=-6,aim=-7,closer=-8,farther=-9;
};

struct Companion {
    ActorState actor;
    V stepRemainder;
    bool visible=false,seated=false;
    float stride=0,stalled=0,wave=0,seatBlend=0;
    Pose door;
    std::vector<V> trail,doorPath;
};

class DriveGame {
public:
    Islands world;
    Profile profile;
    ActorState hero;
    Companion nora;
    PinPoint pinpoint;
    Camera camera;
    std::vector<Car> cars;
    std::vector<Sound> sounds;
    std::vector<HitArea> targets;
    std::vector<Fx> particles;
    std::vector<Mark> marks;
    VehicleState motor;
    RadioState radio;
    std::vector<Walkway> walkways;
    std::vector<Pedestrian> people;
    Fight fight;
    Motion attack=Motion::Idle;
    bool loadWalks(Reader input);
    const Pedestrian* opponent() const;
    std::array<DoorState,entranceCount> doors{};
    float insideLobby() const;
    bool flying() const {return drivingNow()&&motor.mode!=AirMode::Road;}
    ChallengeState race;
    GrandPrix gp;
    Delivery job;
    std::array<Route,jobs.size()> runs;
    Guidance gps,mapPreview;
    Page page=Page::Title;
    int selected=0,driving=-1,available=-1,cameraMode=0,mapPin=-1;
    float uiTime=0,simTime=0,pageTime=0,toastTime=0,entryPhase=0,freeTime=0,carTime=0;
    // Unreal can reopen this level in the authored first-person visitor mode.
    bool visitorAvailable=false,requestVisitor=false;
    bool dirty=false,recovered=false,quit=false,music=true,fullscreen=false,usingPad=false,entered=false,leaving=false;
    std::string toast,photoStatus;
    float photoTime=0;
    void photoNotice(std::string message){
        photoStatus=std::move(message);photoTime=1.8f;sound(Sfx::Click,.76f);
    }
    bool load(const Bytes& data,const Bytes& save={},const Bytes& backup={});
    void tick(float elapsed,const Input& input);
    void startRoam(int place=5);
    void startRace(int index);
    void startJob(int index);
    int dispatchCar() const {return loaner;}
    bool assignment() const {return race.active()||job.active()||gp.active();}
    bool gridPreview() const {return page==Page::Formula||page==Page::Missions;}
    Camera view(float aspect) const {
        Camera result=camera;
        if(gridPreview()&&aspect>0&&aspect<16.f/9.f)
            result.fov=2*std::atan(std::tan(camera.fov*deg*.5f)*(16.f/9.f)/aspect)/deg;
        return result;
    }
    int gridIndex(int id) const {return id?int(savedCars.size())+id-1:loaner;}
    const Car& gridCar(int id) const {return cars[gridIndex(id)];}
    void startGrandPrix(int choice=-1);
    bool courierDriving() const {return job.active()&&job.stage==ParcelStage::Transit&&drivingNow();}
    int suggestedJob() const;
    bool inParkingZone() const;
    bool guided() const {return !assignment()&&mapPin>=0&&drivingNow()&&!flying()&&gps.active();}
    const Route& course() const {return job.active()?runs[job.id]:race.active()?track():gps.road;}
    float alongRoute() const {return job.active()?job.progress:race.active()?race.progress:gps.progress;}
    float remainingRoute() const {return (race.active()?eventLength(race.id):course().length())-alongRoute();}
    // Preserve all previous travel and GPS IDs for routes and save files.
    static constexpr int mapSections[]={0,12,travelCount,travelCount+13,travelCount+26,
                                       districtStart,districtStart+12,districtStart+24,placeCount};
    int mapTabs() const {return assignment()&&page!=Page::PinPoint?2:int(std::size(mapSections))-1;}
    int mapTab() const {
        int tab=0;
        while(tab+1<mapTabs()&&selected>=mapSections[tab+1])++tab;
        return tab;
    }
    int mapFirst() const {return mapSections[mapTab()];}
    int mapEnd() const {return mapSections[mapTab()+1];}
    std::string mapName(int id) const {
        if(id>=districtStart)return world.districts[id-districtStart].name;
        return id<travelCount?std::string(landmarks[id]):world.stops[id-travelCount].name;
    }
    void warp(int index);
    void setCompanion(bool enabled);
    bool showNora() const {return profile.cfg.showCompanion&&nora.visible&&page!=Page::Garage&&!gp.active()&&!gridPreview();}
    void recover();
    void resume();
    void pause();
    void menu(Page to,int row=0);
    void use();
    void notify(std::string msg,float duration=2.8f);
    int nearby(V p,float reach=3.65f) const;
    int nearestPlace(V p) const;
    bool drivingNow() const {return driving>=0;}
    const Car& car() const {return cars[driving];}
    Car& car() {return cars[driving];}
    V center() const {return drivingNow()?car().p:hero.p;}
    float heading() const {return drivingNow()?car().yaw:hero.yaw;}
    bool live() const {return page==Page::World;}
    bool paused() const {return page!=Page::World&&page!=Page::Title;}
    bool visible(int i) const;
    int ride() const {return drivingNow()?driving:entering;}
    bool interaction() const {return entering>=0||leaving;}
    const Pose& doorstep() const {return entryTo;}
    const Route& track() const {return world.tracks[race.info().track];}
    float eventLength(int i) const {
        const auto& e=events[i];
        return e.length?e.length:world.tracks[e.track].length();
    }
    V destination() const;
    int rows() const;
    int fleetStart() const {return trafficBegin;}
    int currentPlace() const {return nearestPlace(center());}
    void sound(Sfx fx,float vol=1,float rate=1,float pan=0);
private:
    Page previousMenu=Page::Title;
    int previousSelection=0;
    struct Showroom {
        Camera camera;
        ActorState avatar;
        Car vehicle;
        int driving=-1,available=-1;
    } showroom;
    void openGarage();
    void closeGarage();
    void pickVehicle();
    void garageView();
    void previewFormula();
    void openMissions();
    void closeMissions();
    void advanceGrid(float dt,const Input& input);
    void stepField(float dt,const Input& input);
    void finishRound();
    void recoverGrid();
    void formulaCamera(float dt,const Input& in,bool snap);
    void previewPin();
    void togglePin();
    void updatePin();
    void aimPin(V point);
    bool pinPointInput(float dt,const Input& in,int hover);
    bool landingSpot(V point,V& spot,bool custom) const;
    void teleport();
    void arrive(Pose start,int place,const std::string& label);
    std::vector<Car> savedCars;
    Pose entryFrom,entryTo;
    int trafficBegin=0,loaner=0,entering=-1,stepIndex=0;
    float stepPhase=0,coyote=0,jumpBuffer=0,airTime=0,landTime=0,waveTime=0;
    float startJump=0,carBounce=0,impactCooldown=0,resetDelay=0,worldClock=0;
    float viewYaw=0,viewPitch=-.16f,viewDistance=0,turnIdle=0,eyeHeight=0,zoom=0;
    float safeTime=0,fxDelay=0,repeat=0;
    V safePosition;
    float safeYaw=0;
    unsigned rng=1356767;
    float randomUnit();
    void placeCars();
    void showTitle();
    void settle(Car& c) const;
    bool clear(const Car& c,int ignore) const;
    bool exitSpot(const Car& c,int id,Pose& spot,float side) const;
    Contact hitCars(V foot,float radius,float height,int ignore,bool arriving=false) const;
    void simulate(float dt,const Input& in);
    void animateRide(float dt);
    void walk(float dt,const Input& in);
    void resetCompanion();
    void detourCompanion();
    void updateCompanion(float dt);
    bool companionGround(V& p,float margin=0) const;
    bool companionPath(V from,V to,float margin=0) const;
    void passengerDoor(bool boarding);
    void rideCompanion(float dt);
    void companionStep(V point,float dt,bool boarding);
    void drive(float dt,const Input& in);
    void startMotor();
    void toggleFlight();
    void fly(float dt,const Input& in);
    void updateDoors(float dt);
    void returnAircraft();
    Contact hitDoors(V p,float radius,float height) const;
    void traffic(float dt);
    std::vector<int> looseCars;
    // Reuse nearby parked vehicles across physics substeps. Any out-of-area
    // query (e.g. recovery) or query outside a tick still scans the full fleet.
    struct CarRange {
        const int* ids;
        int count;
        int operator[](int index) const {return ids?ids[index]:index;}
    };
    std::vector<int> localCars;
    V carOrigin;
    void gatherCars();
    CarRange carsNear(V p) const;
    void simulateLoose(float dt);
    void displace(int index,V velocity,float spin);
    void carContacts(int index,V& velocity,float dt);
    void crash(const Contact& hit,V point,float speed);
    float refresh=0,walkClock=0;
    void refreshPeople();
    void updatePeople(float dt);
    void movePeople(float dt);
    void pedestrianContacts(float dt);
    void beginStrike(bool kick);
    void updateFight(float dt,const Input& in);
    void heroContact();
    bool clearPath(V a,V b) const;
    void counter(Pedestrian& person);
    void greet();
    void updateCamera(float dt,const Input& in,bool snap=false);
    void setView();
    void updateRace(float dt);
    void prepareJobs();
    void updateJob(float dt);
    void resetMotion();
    void finish();
    void menuInput(float dt,const Input& in);
    void showPage(Page to,int row=0);
    void changeSetting(int direction);
    void cycleLighting(int direction);
    void discover();
    void effects(float dt);
};
}
