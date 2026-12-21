#include "Ink.h"
#include "RoadFX.h"

namespace td {
using namespace style;
void Hud::jobsPage(){
    const float x=minX+100,y=h*.5f-239,end=w-minX-100,span=610;
    const auto& p=game->profile;
    const int id=game->selected;
    const auto& job=jobs[id];
    const bool units=bool(p.cfg.units);
    for(int i=0;i<int(jobs.size());++i){
        const auto& task=jobs[i];
        const bool active=id==i;
        const float top=y+102*i;
        if(active)slant(x,top,span,94,gold,19);
        else box(x+12,top+98,span-7,1,0x4d809aa8);
        const unsigned primary=active?ink:paper,secondary=active?slate:muted;
        text(two(i+1),x+34,top+23,29,active?ink:subdued,display);
        text(task.title,x+103,top+19,22,primary,strong);
        text(task.destination,x+103,top+59,15,secondary);
        text(distanceText(game->runs[i].length(),units),x+span-28,top+59,15,secondary,strong,1);
        const float best=p.deliveries[i];
        if(best){
            const unsigned tone=active?ink:best<=task.express?gold:mint;
            text(clockText(best),x+span-28,top+21,17,tone,numbers,1);
            if(p.clean&(1u<<i))circle({x+span-147,top+30},6,tone,16);
        }
        area(x,top,span+15,101,i);
    }
    const float cx=(x+span+end)*.5f+10;
    const auto& path=game->runs[id];
    routePreview(path,path.length(),cx,y);
    text(caps(job.cargo),cx,y+347,24,paper,display,.5f);
    text(string(job.pickup)+"  /  "+job.destination,cx,y+393,15,muted,strong,.5f);
    text("EXPRESS   "+clockText(job.express,false),cx,y+447,18,gold,strong,.5f,1);
    text("Map data \x7f OpenStreetMap contributors",cx,y+523,10,subdued,sans,.5f);
    text(to_string(p.completedJobs())+" / "+to_string(jobs.size())+"  DELIVERED",end,y-89,14,mint,strong,1,1.6f);
    text("Collect on foot, drive any car and park in the ring.",x+9,y+532,15,paper);
}
void Hud::delivered(){
    const auto& job=game->job;
    const auto& task=job.info();
    float x=minX+100,y=h*.5f-239;
    const bool express=job.seconds<=task.express;
    text(caps(task.title),x,y,22,muted,strong,0,1.1f);
    text(clockText(job.seconds),x-5,y+50,77,paper,numbers);
    text(job.record?"PERSONAL BEST":"BEST    "+clockText(game->profile.deliveries[job.id]),x+2,y+168,17,mint,strong,0,1.5f);
    selection(0,x,y+281,412,61,"Choose next job");
    selection(1,x,y+350,412,61,"Retry");
    selection(2,x,y+419,412,61,"Free roam");
    const V p{w-minX-407,y+126};
    const auto tone=express?gold:mint;
    circle(p,113,0xcc071824,64);
    arc(p,108,0,tau,6,tone,72);
    arc(p,96,0,tau,2,tone,72);
    line(p+V(-46,1),p+V(-11,34),13,tone);
    line(p+V(-18,36),p+V(52,-36),13,tone);
    text(express?"EXPRESS":"ON SITE",p.x,y+263,44,tone,display,.5f);
    text(job.clean?"Clean delivery":"Cargo delivered",p.x,y+345,19,paper,strong,.5f);
    text(to_string(game->profile.completedJobs())+" / "+to_string(jobs.size())+"   JOBS COMPLETE",p.x,y+394,15,muted,strong,.5f,1.3f);
}
void Hud::courierOverlay(){
    const auto& job=game->job;
    const auto& task=job.info();
    const float x=minX+60,rx=w-minX-60;
    const bool pad=game->usingPad,drive=game->drivingNow();
    const bool pickup=job.stage==ParcelStage::Pickup;
    const bool onFoot=job.stage==ParcelStage::OnFoot;
    const bool inZone=game->inParkingZone();
    const bool near=distance2(game->center(),job.park)<sq(66.f);
    const string caption=pickup?"Collect the parcel":onFoot?"Deliver the parcel on foot":
        !drive?"Choose any car":job.parked?"Get out of the car":inZone?"Stop in the delivery zone":
        near?"Park inside the ring":string("Drive to ")+task.destination;
    const float widthPlate=std::max(377.f,width(caption,20,strong)+61);
    slant(x,49,widthPlate,100,0xdf061723,19);
    slant(x,49,6,100,gold,19);
    text(caps(task.title),x+37,65,15,gold,strong,0,.9f);
    text(caption,x+30,103,20,paper,strong);
    for(int i=0;i<3;++i){
        box(x+7+i*(widthPlate+1)/3.f,157,widthPlate/3.f-4,5,
            i<int(job.stage)?mint:i==int(job.stage)?gold:0x7d061723);
    }
    slant(rx-250,49,234,98,0xdf061723,16);
    text(clockText(job.seconds),rx-34,65,26,paper,numbers,1);
    const bool fast=job.seconds<task.express;
    text(fast?"EXPRESS   "+clockText(task.express,false):"STANDARD",rx-36,110,13,fast?gold:muted,strong,1,1);
    if(!game->interaction()){
        string keyName,actionName;
        if(drive&&job.parked){keyName=pad?"Y":"F";actionName="Exit car";}
        else if(drive&&near){keyName=pad?"LT":"S";actionName="Brake";}
        else if(!pickup&&game->available>=0&&!drive&&!onFoot){
            keyName=pad?"Y":"F";actionName=string("Drive  ")+game->cars[game->available].spec().name;
        }else if(!drive){keyName=pad?"A":"SHIFT";actionName="Run";}
        if(!keyName.empty()){
            const float dx=width(actionName,14,strong)+132,mid=(w-dx)*.5f;
            slant(mid,h-104,dx,55,0xee071824,11);
            prompt(keyName,actionName,mid+36,h-89);
        }
    }
    if(game->courierDriving()&&!near&&job.error<20){
        const auto turn=nextCorner(*game);
        if(turn.distance>0){
            slant(x,184,221,50,0xce061723);
            text(turn.brake?"BRAKE":turn.radians>0?"RIGHT":"LEFT",x+24,200,16,turn.brake?coral:mint,strong);
            text(distanceText(turn.distance,game->profile.cfg.units),x+200,200,16,paper,strong,1);
        }
    }
    if(game->toastTime>0){
        const float dx=width(game->toast,16,strong)+53;
        slant((w-dx)*.5f,h-184,dx,44,0xd3071824);
        text(game->toast,w*.5f,h-171,16,paper,strong,.5f);
    }
}
} // namespace td
