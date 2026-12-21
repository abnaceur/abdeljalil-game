#include "Ink.h"

namespace td {
using namespace style;
void DriveGame::openGarage(){
    if(race.active()||interaction())return;
    int which=drivingNow()?car().kind:available>=0?cars[available].kind:5;
    showroom={camera,hero,cars[loaner],driving,available};
    menu(Page::Garage,which);
    driving=-1;hero.fade=0;available=loaner;
    garageView();
}
void DriveGame::garageView(){
    Car& displayCar=cars[loaner];
    displayCar={};displayCar.p=world.starts[0].p;displayCar.kind=selected;
    displayCar.lamps=profile.cfg.light==2;
    displayCar.yaw=1.27f+pageTime*.21f;
    if(displayCar.spec().canFly()){
        displayCar.deploy=smooth(.55f-.64f*std::cos(pageTime*.91f));
        displayCar.p.z+=displayCar.deploy*(.58f+.04f*std::sin(pageTime*2.76f));
        displayCar.wheel=pageTime*19.f*displayCar.deploy;
    }
    // Fixed waterfront camera with a slowly turning vehicle.
    V f=dir(1.27f);
    camera.eye=displayCar.p+f*5.95f-f.right()*5.85f+up(1.56f);
    V delta=displayCar.p+f*1.25f+f.right()*.68f+up(.85f)-camera.eye;
    camera.yaw=delta.angle();camera.pitch=std::atan2(delta.z,delta.xy().length());camera.fov=33.5f;
}
void DriveGame::closeGarage(){
    camera=showroom.camera;hero=showroom.avatar;cars[loaner]=showroom.vehicle;
    driving=showroom.driving;available=showroom.available;
    showPage(previousMenu,previousSelection);
}
void DriveGame::pickVehicle(){
    const int kind=selected;
    const bool unlocked=(profile.garage&(1u<<kind))!=0;
    closeGarage();
    const V from=center();
    // Use a real parked car. Visiting a new model never adds it to the collection until entry.
    if(!unlocked){
        if(page==Page::Title)startRoam();
        int best=-1;
        float d=1.e12f;
        Pose spot;
        for(int i=0;i<loaner;++i){
            const auto& c=cars[i];
            if(c.kind!=kind||distance2(c.p,from)>=d||c.p.z<.25f||std::abs(c.speed)>1)continue;
            Pose door;
            if(!exitSpot(c,i,door,-1)&&!exitSpot(c,i,door,1))continue;
            if(nearby(door.p)!=i)continue;
            d=distance2(c.p,from);best=i;spot=door;
        }
        if(best<0){showPage(Page::World);notify("No clear door. Try again in a moment");return;}
        returnAircraft();driving=-1;hero={};hero.p=spot.p;
        hero.yaw=(cars[best].p-spot.p).angle();
        showPage(Page::World);resetMotion();setView();
        available=nearby(hero.p);mapPin=-1;freeTime=0;
        notify(string(models[kind].name)+"   /   "+paints[kind]);
        sound(Sfx::Confirm);
        return;
    }
    startRoam();
    driving=int(world.lots.size());
    car().kind=kind;car().lamps=profile.cfg.light==2;
    settle(car());resetMotion();setView();
    carTime=0;entered=true;startMotor();
    notify(string(models[kind].name)+"   /   "+paints[kind]);
}

void Hud::garage(){
    const float x=minX+83,y=h*.5f-450,right=w-minX-87;
    grad(0,0,x+355,h,0xfe061724,0xe5061724);
    grad(x+355,0,294,h,0xe5061724,0x00061724);
    grad(0,h-239,w,239,0x00071622,0xf2071622,true);
    grad(0,0,w,216,0xac051622,0x00051622,true);
    emblem(x,y+55,17,gold);text("TIDELINE",x+50,y+54,16,paper,display,0,1.3f);
    text("GARAGE",x-3,y+87,46,paper,display);
    int unlockedCount=0;
    for(int i=0;i<int(models.size());++i){
        const auto& spec=models[i];
        const bool chosen=game->selected==i;
        const float yy=y+173+43*i;
        const bool unlocked=(game->profile.garage&(1u<<i))!=0;
        unlockedCount+=int(unlocked);
        if(chosen)slant(x,yy,433,41,gold,9);
        else box(x+11,yy+41,416,1,0x30a7c6d6);
        circle({x+28,yy+20},11,chosen?ink:0xff9bb0b8,20);
        circle({x+28,yy+20},9,0xff000000u|spec.paint,20);
        text(spec.name,x+54,yy+13,16,chosen?ink:paper,strong);
        if(i>=8){
            const char* badge=spec.canFly()?"AIR":spec.electric()?"EV":spec.shape==4?"LUX":"V12";
            text(badge,x+260,yy+15,12,chosen?ink:spec.electric()?mint:gold,strong,1,1.0f);
        }
        text(paints[i],x+388,yy+14,13,chosen?ink:muted,sans,1);
        if(unlocked){
            const V p{x+409,yy+21};
            const unsigned c=chosen?ink:mint;
            line(p+V(-6,-2),p+V(-2,3),3,c);
            line(p+V(-3,3),p+V(7,-7),3,c);
        }
        area(x,yy,436,42,i);
    }
    text(to_string(unlockedCount)+" / "+to_string(models.size())+"   DRIVEN",x+309,y+111,13,mint,strong,0,1.f);
    const auto& car=models[game->selected];
    const bool unlocked=(game->profile.garage&(1u<<game->selected))!=0;
    const bool mph=game->profile.cfg.units!=0;
    auto speed=[&](float v){return to_string(int(v*(mph?2.236936f:3.6f)+.5f))+(mph?" MPH":" KM/H");};
    const char* type=car.canFly()?"ELECTRIC   /   VERTICAL TAKEOFF":car.electric()?"ELECTRIC   /   SINGLE SPEED":
        car.shape==5?"V12   /   SUPERCAR":car.shape==4?"V8   /   LUXURY SALOON":
        car.shape==2?"GT   /   SPORTS COUPE":car.shape==1?"V8   /   SUV":car.shape==3?"CITY   /   TAXI":"CITY   /   SALOON";
    text(type,right,y+58,14,car.electric()?mint:gold,strong,1,1.42f,true);
    text(caps(car.name),right,y+94,46,paper,display,1,0,true);
    string rating=speed(car.topSpeed)+(car.canFly()?"  ROAD    /    "+speed(car.flightSpeed)+"  AIR":"");
    text(rating+"     /     "+caps(paints[game->selected]),right,y+161,16,gold,strong,1,1.15f,true);
    if(car.canFly()){
        slant(right-434,y+731,428,43,0xc5071824,10);
        text(game->usingPad?"RB   Fly / land       A   Climb       B   Descend":
             "T   Fly / land       Shift   Climb       Ctrl   Descend",right-217,y+745,14,mint,strong,.5f);
    }
    prompt(game->usingPad?"B":"ESC","Back",x,y+814);
    area(x-10,y+801,140,54,-1);
    prompt(game->usingPad?"D-PAD":"W / S","Choose car",x+171,y+814);
    slant(right-434,y+789,428,67,gold,11);
    key(game->usingPad?"A":"ENTER",right-405,y+808,26);
    text(unlocked?"Drive from the boulevard":"Visit this car on foot",right-314,y+812,17,ink,strong);
    area(right-434,y+789,439,67,-5);
}
} // namespace td
