#include "Ink.h"
#include "RoadFX.h"
#include "Boulevard.h"
#include "Maryah.h"

namespace td {
using namespace style;

bool Hud::project(V p,V& screen) const{
    const auto& cam=game->camera;
    const V d=p-cam.eye,f=dir(cam.yaw,cam.pitch),right=dir(cam.yaw).right();
    const float z=d.dot(f);
    if(z<.16f)return false;
    const float pixels=h*.5f/(z*std::tan(cam.fov*deg*.5f));
    screen={w*.5f+pixels*right.dot(d),h*.5f-pixels*f.cross(right).dot(d),pixels};
    return screen.x>-w&&screen.x<w*2&&screen.y>-h&&screen.y<h*2;
}
void Hud::worldMarker(V target,float height,unsigned col,bool gate){
    V screen;
    if(!project(target+up(height),screen))return;
    const auto& trial=game->race;
    const bool finish=gate&&trial.next+1==int(trial.gates.size());
    if(gate) {
        const V right=dir(game->track().along(trial.gates[trial.next]).yaw).right();
        const float radius=game->drivingNow()?6.f:2.9f;
        for(float side:{-1.f,1.f}){
            V base,top;
            V p=target+right*(side*radius);
            if(!project(p,base)||!project(p+up(height),top))continue;
            const float dx=clamp(base.z*.18f,2.f,17.f);
            line(base,top,dx*3.6f,fade(col,.2f));line(base,top,dx,col);
            const float offset=-side*dx;
            for(float t:{.41f,.59f}){
                auto at=mix(base,top,t);
                V a={at.x+offset,at.y-dx*1.45f},b={at.x+offset*2.2f,at.y},c={a.x,at.y+dx*1.45f};
                line(a,b,dx*.6f,col);line(b,c,dx*.6f,col);
            }
        }
    }
    const float d=distance(target,game->center());
    float y=screen.y-18-3*std::sin(game->uiTime*3.3f);
    const float x=screen.x;
    if(x<60||x>w-60||y<85||y>h*.75f)return;
    if(gate&&(trial.countdown>0||trial.seconds<.74f))return;
    if(y<177&&(std::abs(x-w*.5f)<175||x<minX+420||x>w-minX-385))return;
    const string name=finish?"FINISH":distanceText(d,game->profile.cfg.units);
    const float dx=std::max(82.f,width(name,16,strong)+28);
    slant(x-dx*.5f-3,y-43,dx,33,0xd0041725,6);
    text(name,x,y-35,16,col,strong,.5f);
    poly({x-9,y-6},{x+9,y-6},{x,y+4},col);
}
void Hud::direction(){
    auto& r=game->race;
    const bool trial=r.active(),drive=game->drivingNow();
    V goal=game->destination();
    const bool finish=trial&&r.next+1==int(r.gates.size());
    const bool routed=game->guided()||game->courierDriving();
    if(game->guided()){
        const auto& nav=game->gps;
        if(nav.remaining()<65.f)worldMarker(goal,5.3f,gold,false);
        const float ahead=nav.error>18.f?6.f:clamp(std::abs(game->car().speed)*1.62f+16.f,23.f,69.f);
        goal=nav.road.at(nav.progress+ahead);
    }
    bool turnShown=false;
    if(trial||routed){
        auto turn=nextCorner(*game);
        const float error=trial?r.error:game->job.active()?game->job.error:game->gps.error;
        if(drive&&r.countdown==0&&error<16&&std::abs(turn.radians)>.21f&&std::abs(wrap((goal-game->center()).angle()-game->camera.yaw))<=.64f){
            turnShown=true;
            float side=signum(turn.radians);
            V pos{w*.5f-71,81};
            const unsigned hue=turn.brake?coral:std::abs(turn.radians)>.92f?gold:mint;
            slant(pos.x-32,pos.y-36,202,66,0xe6041522,12);
            V end=pos+V(17*side,-18);
            line(pos+V(-12*side,18),pos+V(-12*side,-3),5,hue);
            line(pos+V(-12*side,-3),pos+V(4*side,-18),5,hue);
            line(pos+V(3*side,-18),end,5,hue);
            poly(end+V(10*side,0),end+V(-3*side,-9),end+V(-3*side,9),hue);
            text(turn.brake?"BRAKE":side<0?"LEFT":"RIGHT",pos.x+49,pos.y-24,14,hue,strong,0,1);
            text(turn.distance>9?distanceText(turn.distance,game->profile.cfg.units):"Now",pos.x+49,pos.y+1,17,paper,strong);
        }
    }
    if(trial){
        worldMarker(goal,drive?6.1f:3.25f,finish?foam:gold,true);
        if(r.error>(drive?16:7)&&r.countdown<=0){
            slant(w*.5f-180,h*.26f,346,44,0xd4061724);
            text(game->usingPad?"Off course    /    Down to reset":"Off course    /    R to reset",w*.5f,h*.26f+14,16,coral,strong,.5f);
        }
    }else if(game->job.active()){
        if(game->courierDriving()){
            if(distance2(game->center(),game->job.park)<sq(85.f))worldMarker(game->job.park,4.25f,gold,false);
        }else worldMarker(goal,game->job.stage==ParcelStage::Transit?2.1f:1.92f,gold,false);
    }else if(!game->guided())worldMarker(goal,5.3f,gold,false);
    if(trial&&(r.countdown>0||r.seconds<.72f))return;
    float yaw=wrap((goal-game->center()).angle()-game->camera.yaw);
    V label{w*.5f,76},f=dir(yaw-pi*.5f),s=f.right();
    if(!turnShown&&(std::abs(yaw)>.64f||!trial)){
        const auto name=distanceText(routed?std::max(game->remainingRoute(),distance(goal,game->center())):distance(goal,game->center()),game->profile.cfg.units);
        float tw=width(name,18,strong);
        label.x-=tw*.5f+11;
        slant(label.x-25,label.y-25,tw+82,50,0xe5061926);
        poly(label+f*15,label-f*9+s*11,label-f*4,gold);
        poly(label+f*15,label-f*9-s*11,label-f*4,gold);
        text(name,label.x+32,label.y-10,18,paper,strong);
    }
}

void Hud::dial(){
    const Car& c=game->car();
    const bool imperial=game->profile.cfg.units!=0;
    const int km=int(std::abs(c.speed)*(imperial?2.236936f:3.6f)+.5f);
    const auto& m=game->motor;
    const V origin={w-minX-178,h-151};
    const float x=origin.x,y=origin.y;
    circle(origin,109,0x5504121f,64);
    circle(origin,102,0x9304121f,64);
    arc(origin,106,143*deg,397*deg,2,0x92f3ffff,70);
    for(int i=0;i<33;++i){
        float a=(145+7.53f*i)*deg;
        bool live=(i+.45f)<m.rpm*33;
        unsigned active=c.spec().electric()?(m.regen>.24f?0xff80ceff:mint):i>27?coral:i>23?gold:mint;
        if(c.spec().electric()&&m.regen>.24f)live=i<m.regen*33;
        arc(origin,116,a,a+5.6f*deg,live?11.f:7.f,live?active:0x85b8c6c9,3);
    }
    const float size=km>99?53.f:59.f;
    const string value=to_string(km);
    text(value,x-3,y-32,size,foam,numbers,.5f,-1,true);
    text(imperial?"MPH":"KM/H",x,y+41,13,paper,strong,.5f,1.3f,true);
    const bool air=game->flying();
    slant(x-25,y-79,45,32,c.spec().electric()?mint:gold,6);
    const string gear=air?"AIR":m.gear<0?"R":c.spec().electric()?"D":to_string(m.gear);
    text(gear,x,y-71,air?14:17,ink,strong,.5f);
    if(air){
        const string mode=m.mode==AirMode::Launch?"LIFT":m.mode==AirMode::Landing?"LANDING":std::abs(m.vertical)>1?(m.vertical>0?"CLIMB":"DESCENT"):km>3?"CRUISE":"HOVER";
        const auto alt=to_string(int(m.clearance*(imperial?3.28084f:1.f)+.5f))+(imperial?" FT":" M");
        slant(x-108,y-191,208,49,0xdb071824,9);
        text(mode,x-87,y-173,14,mint,strong,0,.67f);
        text(alt,x+84,y-176,19,paper,numbers,1);
    }else if(c.spec().electric()){
        const bool generated=m.regen>.24f;
        text(generated?"REGEN":"EV",x,y+70,12,generated?0xff80ceff:mint,strong,.5f,1.4f,true);
    }
    text(c.spec().name,x,h-45,15,paper,strong,.5f,.25f,true);
    if(c.lamps){
        const V lamp{x-53,y-57};
        arc(lamp,9,-pi*.5f,pi*.5f,2.6f,mint,14);
        box(lamp.x-3,lamp.y-9,2.5f,18,mint);
        for(int i=-1;i<=1;++i)box(lamp.x-15,lamp.y+6*i-1,9,2,mint);
    }
}
void Hud::overlay(){
    const auto& r=game->race;
    const bool race=r.active(),drive=game->drivingNow(),pad=game->usingPad;
    const float x=minX+60,rx=w-minX-60;
    if(game->motor.impact>.035f){
        const float damage=game->motor.impact;
        grad(0,0,w*.22f,h,fade(coral,.42f*damage),fade(coral,0));
        grad(w*.78f,0,w*.22f,h,fade(coral,0),fade(coral,.42f*damage));
    }
    if(game->assignment()||game->mapPin>=0)direction();
    grad(0,h-185,w,185,0x00041724,0x84041724,true);
    radar();
    if(drive&&!game->interaction())dial();
    const auto& tuner=game->radio;
    if(drive&&game->music&&game->profile.cfg.music&&tuner.banner>0&&!game->interaction()){
        const auto& song=playlist[tuner.song];
        alpha=sat(tuner.banner*2.6f);
        const float ly=game->assignment()?192.f:119.f;
        const float lx=rx-302+(1-alpha)*12;
        slant(lx,ly,293,80,0xe3081b28,10);
        for(int i=0;i<5;++i){
            float height=5+18*sq(std::sin(game->uiTime*(4+i*.44f)+i*2));
            box(lx+20+i*5,ly+26-height*.5f,3,height,mint);
        }
        text(song.title,lx+57,ly+15,18,paper,strong);
        text(song.artist,lx+18,ly+47,14,muted,sans);
        text(pad?"RIGHT  NEXT":"[  ]  TRACK",lx+274,ly+48,12,gold,strong,1,.35f);
        box(lx+10,ly+77,272,3,0x55a3bccc);
        box(lx+10,ly+77,std::max(3.f,tuner.progress*272),3,mint);
        alpha=1;
    }
    const auto& fight=game->fight;
    if(!drive&&!game->interaction()&&fight.active()){
        const auto* npc=game->opponent();
        const float at=h-174;
        if(fight.hit>.02f&&!fight.covered){
            grad(0,0,w*.22f,h,fade(coral,fight.hit*.58f),fade(coral,0));
            grad(w*.78f,0,w*.22f,h,fade(coral,0),fade(coral,fight.hit*.58f));
        }
        if(npc&&npc->duel>0){
            V point;
            if(project(npc->p+up(npc->size*1.97f),point)){
                const bool cue=npc->windup>.255f;
                slant(point.x-49,point.y-9,95,13,0xd2071824,4);
                box(point.x-43,point.y-5,86*sat(npc->balance),5,cue?coral:gold);
                if(cue||fight.flash>0){
                    const string value=cue?"GUARD":fight.covered?"BLOCK":game->attack==Motion::Cross?"CROSS":
                        game->attack==Motion::Kick?"KICK":"JAB";
                    text(value,point.x,point.y-37,16,cue?coral:paper,strong,.5f,1,true);
                }
            }
        }
        slant(w*.5f-171,at,332,52,0xdc071824,10);
        text("BALANCE",w*.5f-148,at+9,12,paper,strong,0,.82f);
        text("STAMINA",w*.5f+9,at+9,12,paper,strong,0,.82f);
        for(int i=0;i<2;++i){
            float left=w*.5f-148+i*157;
            box(left,at+31,135,6,0x5e8ba1ab);
            box(left,at+31,135*(i?fight.energy:fight.balance),6,i?gold:mint);
        }
    }
    if(game->job.active()){courierOverlay();return;}
    if(race) {
        slant(x,49,327,103,0xdf061723,19);
        slant(x,49,6,103,gold,19);
        text(caps(r.info().title),x+35,65,15,gold,strong,0,.9f);
        text(clockText(r.seconds),x+25,98,35,paper,numbers);
        slant(rx-238,49,223,75,0xdf061723,15);
        text("GATES",rx-203,66,13,muted,strong,0,1);
        text(two(r.next)+" / "+two(int(r.gates.size())),rx-29,62,21,paper,numbers,1);
        box(rx-209,100,176,5,0x6dbbd1db);
        box(rx-209,100,176*sat(r.progress/game->eventLength(r.id)),5,mint);
        if(r.countdown>0||r.seconds<.76f){
            float seconds=r.countdown>0?std::fmod(r.countdown,1.f):1-r.seconds;
            float z=1-smooth(seconds*3.f);
            const float size=98+z*26;
            const string counter=r.countdown>0?to_string(std::min(3,int(std::ceil(r.countdown)))):"GO";
            text(counter,w*.5f-4,h*.30f-size*.5f,size,r.countdown>0?paper:gold,numbers,.5f,0,true);
            if(r.countdown>0){
                slant(w*.5f-132,h*.30f+86,250,34,0xde061724,8);
                text("GOLD    "+clockText(r.info().gold,false),w*.5f,h*.30f+94,17,gold,strong,.5f,1);
            }
        }else if(r.next&&r.seconds-r.lastSplit<1.08f){
            alpha=sat((1.08f-r.seconds+r.lastSplit)*3);
            slant(rx-204,134,184,37,0xd9061926,8);
            text("GATE   "+two(r.next),rx-108,143,17,mint,display,.5f,1);alpha=1;
        }
    } else {
        const bool street=!drive&&!fight.active()&&!game->showNora()&&maryah::weight(game->hero.p)>.5f;
        if(game->showNora()&&(drive||game->interaction())){
            const float top=game->toastTime>0||game->mapPin>=0?112.f:51.f;
            const string status=game->leaving?"Getting out":game->nora.seated?"Passenger":"Getting in";
            slant(x,top,222,35,0xdd071824,7);
            circle({x+23,top+17.5f},4,mint);
            text("NORA",x+36,top+11,13,mint,strong,0,1);
            text(status,x+204,top+10,14,paper,strong,1);
        }
        if(game->toastTime>0){
            alpha=sat(game->toastTime*3.5f);
            const auto value=caps(game->toast);
            const int destination=maryah::arrival(game->toast);
            if(street&&destination>=0){
                // Keep the view ahead clear as each place name comes up.
                const float left=x-12,top=h-355;
                box(left,top+7,35,2,gold);
                text(destination==5?"ABU DHABI":"AL MARYAH ISLAND",left+48,top,13,gold,strong,0,3.6f,true);
                text(destination==5?"AL MARYAH BOULEVARD":value,left,top+22,22,paper,display,0,.9f,true);
            }else{
                float tw=width(value,20,display,.25f);
                slant(x,51,tw+56,54,0xdd071824,11);
                slant(x,51,6,54,gold,11);
                text(value,x+30,67,20,paper,display,0,.25f);
            }
            alpha=1;
        }else if(game->mapPin>=0){
            const auto label=caps(game->mapName(game->mapPin));
            const float tw=width(label,16,strong,.35f);
            slant(x,51,tw+57,51,0xde061824,10);
            slant(x,51,6,51,mint,10);
            text(label,x+29,68,16,paper,strong,0,.35f);
        }
        if(!drive&&!fight.active()&&!game->interaction()&&game->available>=0&&game->hero.grounded){
            const string value=string("Drive  ")+game->cars[game->available].spec().name;
            float dx=width(value,18,strong)+100;
            float tx=street?rx-dx-11:(w-dx)*.5f,ty=h-(street&&game->freeTime>=11?95:152);
            slant(tx,ty,dx,54,0xee071824,11);
            slant(tx,ty,5,54,gold,11);
            key(pad?"Y":"F",tx+30,ty+12,30);
            text(value,tx+73,ty+16,18,paper,strong);
        }
        const float timer=drive?game->carTime:game->freeTime;
        const bool pilot=drive&&game->car().spec().canFly();
        if(!drive&&!game->interaction()&&(fight.active()||(timer>5&&timer<11))){
            const float a=street?rx-443:w*.5f-221;
            slant(a,h-91,432,51,0xd0071824,11);
            prompt(pad?"RT":"LMB","Punch",a+31,h-78);
            prompt(pad?"B":"X","Kick",a+197,h-78);
            prompt(pad?"LT":"RMB","Guard",a+298,h-78);
        }else if((timer<11||pilot)&&!game->interaction()){
            alpha=pilot?1.f:sat(11-timer);
            const float a=street?rx-486:w*.5f-241;
            slant(a,h-91,475,51,0xbc071824,11);
            if(game->flying()){
                prompt(pad?"RB":"T",game->motor.mode==AirMode::Landing?"Cancel":"Land",a+22,h-78);
                prompt(pad?"A":"SHIFT","Climb",a+154,h-78);
                prompt(pad?"B":"CTRL","Descend",a+307,h-78);
            }else if(pilot){
                prompt(pad?"RT":"W","Drive",a+28,h-78);
                prompt(pad?"RB":"T","Take off",a+165,h-78);
                prompt(pad?"Y":"F","Exit car",a+337,h-78);
            }else if(drive) {
                prompt(pad?"RT":"W","Drive",a+28,h-78);prompt(pad?"X":"SPACE","Handbrake",a+140,h-78);
                prompt(pad?"Y":"F","Exit car",a+351,h-78);
            }else{
                prompt(pad?"LS":"WASD","Move",a+28,h-78);prompt(pad?"A":"SHIFT","Run",a+190,h-78);
                prompt(pad?"X":"SPACE","Jump",a+323,h-78);
            }
            if(timer>=11){alpha=1;return;}
            slant(rx-305,54,295,48,0xbc071824,10);
            prompt(pad?"VIEW":"M","Map",rx-281,65);prompt(pad?(drive?"UP":"RIGHT"):"TAB",pad&&drive?"Radio":"Time trials",rx-163,65);
            alpha=1;
        }
    }
}
} // namespace td
