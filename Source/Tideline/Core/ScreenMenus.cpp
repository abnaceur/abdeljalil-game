#include "Ink.h"

namespace td {
using namespace style;
void Hud::selection(int id,float x,float y,float length,float height,string_view value){
    const bool active=game->selected==id;
    area(x,y,length+12,height,id);
    if(active) {
        slant(x,y,length,height,gold,height*.23f);
        slant(x+length+7,y,5,height,gold,height*.23f);
        const float a=x+length-27+std::sin(game->uiTime*5)*2;
        line({a,y+height*.36f},{a+7,y+height*.50f},3,ink);
        line({a+7,y+height*.50f},{a,y+height*.64f},3,ink);
    }
    const float size=std::min(height*.38f,22.f);
    text(value,x+29,y+(height-size)*.5f-1,size,active?ink:paper,strong,0,-.22f,!active);
}
void Hud::companionToggle(float x,float y,float length,float height){
    const bool active=game->selected==7,on=game->profile.cfg.showCompanion;
    selection(7,x,y,length,height,"Show companion");
    const float left=x+length-149,mid=y+height*.5f;
    slant(left,mid-12,105,24,active?ink:on?mint:0xff344958,5);
    text(on?"NORA   ON":"NORA   OFF",left+55,mid-6,12,active?(on?mint:paper):on?ink:paper,strong,.5f,.8f);
}
void Hud::title(){
    const float top=h*.5f-450;
    const float x=minX+96;
    const float end=minX+980;
    grad(0,0,end*.45f,h,0xfa041621,0xdd061b2a);
    grad(end*.45f,0,end*.55f,h,0xdd061b2a,0x000b2231);
    grad(0,h-215,w,215,0x00000d1e,0x9d000b19,true);
    const float delta=1-smooth(game->pageTime/.46f);
    float left=x-32*delta;
    emblem(left+6,top+95,22,gold);
    text("ABU DHABI   /   ISLANDS",left+69,top+98,15,gold,strong,0,3.5f);
    text("TIDELINE",left-4,top+143,105,paper,display,0,-1.75f,true);
    for(int i=0;i<3;++i)slant(left+9+i*15,top+276,9,8,gold,2);
    box(left+63,top+279,337,2,0x44f0ffff);
    const char* options[]={"Free roam","Time trials","Garage","Courier jobs","Settings","Controls","Pin Point","Show companion","Missions","Waterfront tours","Quit"};
    const float step=game->visitorAvailable?45.f:49.5f;
    for(int i=0;i<game->rows();++i){
        const float y=top+311+i*step;
        if(i==7)companionToggle(left,y,404,step-4);
        else if(i==8)missionRow(left,y,404,step-4);
        else selection(i,left,y,404,step-4,i==game->rows()-1?"Quit":options[i]);
    }
    if(game->selected==6)
        text("Choose a place on the map to teleport there.",left+4,h-39,14,mint,strong);
    else if(game->selected==7)
        text("Nora follows on foot and rides with you.",left+4,h-39,14,mint,strong);
    else if(game->selected==8)
        text("Race in the Marina Circuit Tournament.",left+4,h-39,14,mint,strong);
    else if(game->visitorAvailable&&game->selected==9)
        text("H   Guide      Z   Reem to 42      Esc   Return",left+4,h-39,14,mint,strong);
    else if(!game->usingPad)
        text("6   42 Abu Dhabi      7   Computer hall",left+4,h-39,15,mint,strong);
    if(game->usingPad){
        prompt("D-PAD","Navigate",x+6,h-80);prompt("A",game->selected==7?"Toggle":"Select",x+202,h-80);
    }else{
        prompt("W / S","Navigate",x+6,h-80);prompt("ENTER",game->selected==7?"Toggle":"Select",x+187,h-80);
    }
    const float right=w-minX-80;
    text("AL MARYAH ISLAND",right,h-78,13,paper,strong,1,2.2f,true);
    text("24.50 N   /   54.39 E",right,h-53,11,muted,strong,1,2.f,true);
}
void Hud::choices() {
    const bool trial=game->race.active(),delivery=game->job.active(),gp=game->gp.active();
    const float origin=minX+100,y=h*.5f-234;
    const char* names[]={"Resume","Time trials",gp?"Circuit map":"Map",gp?"Leave round":trial?"Leave trial":delivery?"Leave job":"Recover",
                         gp?"Retry round":trial?"Retry trial":delivery?"Restart job":"Garage","Courier jobs","Pin Point","Show companion",
                         "Missions","Settings","Controls","Title screen","Quit"};
    for(int i=0;i<game->rows();++i){
        if(i==7)companionToggle(origin,y+42*i,404,39);
        else if(i==8)missionRow(origin,y+42*i,404,39);
        else selection(i,origin,y+42*i,404,39,names[i]);
    }
    const float x=w-minX-485;
    const auto& profile=game->profile;
    text(gp?"MARINA CIRCUIT":trial?"CURRENT TRIAL":delivery?"COURIER JOB":"FREE ROAM",x,y+13,15,gold,strong,0,2.3f);
    text(gp?rounds[game->gp.round]:trial?game->race.info().title:delivery?game->job.info().title:game->mapName(game->currentPlace()),x,y+53,29,paper,display);
    text(game->drivingNow()?game->car().spec().name:"Abdeljalil",x,y+103,17,muted,strong);
    box(x,y+161,365,1.5f,0x67adc3cf);
    if(gp){
        const auto& race=game->gp;
        const string labels[]={"Round","Lap","Position","Points","Race assist"};
        const string values[]={to_string(race.round+1)+" / 3",to_string(race.field[0].laps+1)+" / "+to_string(race.laps),
                               to_string(race.rank())+" / 8",to_string(profile.tournament.points[0]),profile.tournament.assist?"On":"Off"};
        for(int i=0;i<5;++i){
            text(labels[i],x,y+201+50*i,17,muted);
            text(values[i],x+363,y+201+50*i,18,paper,strong,1);
        }
        box(x,y+465,365,1.5f,0x67adc3cf);
        text(game->selected==7?"Nora rejoins you in free roam.":"Leave and retry this round from Missions.",x,y+497,15,mint,strong);
        return;
    }
    const string labels[]={"Locations","Medals","Cars driven","Distance","Deliveries"};
    int count=0;
    for(auto m=profile.garage;m;m>>=1)count+=m&1u;
    const string values[]={to_string(profile.discovered())+" / "+to_string(landmarkCount),to_string(profile.medals())+" / "+to_string(events.size()),to_string(count)+" / "+to_string(models.size()),
                           distanceText(profile.metres,profile.cfg.units),to_string(profile.completedJobs())+" / 5"};
    for(int i=0;i<5;++i){
        text(labels[i],x,y+201+54*i,17,muted);
        text(values[i],x+363,y+201+54*i,18,paper,strong,1);
    }
    if(game->selected>=6&&game->selected<=8){
        box(x,y+473,365,1.5f,0x67adc3cf);
        text(game->selected==8?"Race at Yas Marina Circuit.":game->selected==7?"Nora follows on foot and rides with you.":"Choose a place on the map to teleport.",x,y+504,15,mint,strong);
    }
}
void Hud::panel(){
    const auto page=game->page;
    const bool pad=game->usingPad;
    const float x=minX+100,y=h*.5f-450;
    const float right=w-minX-100;
    const bool bare=page==Page::Pause||page==Page::Finish||page==Page::Delivered;
    box(0,0,w,h,bare?0x90051724:0xed061724);
    grad(0,0,w*.55f,h,0xf8071824,0x00071824);
    if(bare)grad(w*.5f,0,w*.5f,h,0x00071824,0xe3071824);
    if(page==Page::Quit){
        box(0,0,w,h,0x8c020c15);
        float cx=w*.5f;
        text("QUIT TIDELINE?",cx,y+285,56,paper,display,.5f);
        text("Your records and settings are saved automatically.",cx,y+386,18,muted,sans,.5f);
        selection(0,cx-219,y+468,425,62,"Keep playing");
        selection(1,cx-219,y+535,425,62,"Quit game");
        return;
    }
    const char* heading=page==Page::Pause?"PAUSED":page==Page::Events?"TIME TRIALS":
        page==Page::Map?"ISLAND MAP":page==Page::PinPoint?"PIN POINT":page==Page::Help?"CONTROLS":
        page==Page::Finish?"FINISH":page==Page::Jobs?"COURIER JOBS":page==Page::Delivered?"DELIVERED":"SETTINGS";
    emblem(x,y+69,20,gold);
    text("TIDELINE",x+56,y+70,18,paper,display,0,.7f);
    text(heading,x-3,y+116,52,paper,display,0,-.7f);
    if(page!=Page::Finish&&page!=Page::Delivered) {
        prompt(pad?"B":"ESC",page==Page::Pause?"Resume":"Back",right-130,y+65);
        area(right-150,y+51,150,51,-1);
    }
    switch(page){
        case Page::Pause:choices();break;
        case Page::Events:eventPage();break;
        case Page::Jobs:jobsPage();break;
        case Page::Delivered:delivered();break;
        case Page::Map:mapPage();break;
        case Page::PinPoint:mapPage();break;
        case Page::Settings:options();break;
        case Page::Help:controls();break;
        case Page::Finish:result();break;
        default:break;
    }
    if(page==Page::Help)return;
    box(x,y+780,right-x,1.5f,0x4fcbdfed);
    if(page==Page::PinPoint){
        const bool custom=game->pinpoint.custom;
        prompt(pad?(custom?"LS":"D-PAD"):custom?"W A S D":"W / S",custom?"Move pin":"Navigate",x,y+810);
        prompt(pad?"Y":"F",custom?"Place list":"Free pin",x+202,y+810);
        area(x+185,y+795,161,58,PinPoint::aim);
        prompt(pad?"A":"ENTER",game->assignment()?"Leave & teleport":"Teleport",x+355,y+810);
        area(x+347,y+795,230,58,-5);
        prompt(pad?"LB / RB":"[ / ]","Zoom",x+594,y+810);
        if(!custom)prompt(pad?"LEFT / RIGHT":"A / D","Change list",x+747,y+810);
        text("Map data \x7f OpenStreetMap contributors  /  ODbL 1.0",right,y+801,11,muted,sans,1);
        text("www.openstreetmap.org/copyright",right,y+824,11,muted,sans,1);
        return;
    }
    prompt(pad?"D-PAD":"W / S","Navigate",x,y+810);
    if(page==Page::Settings)prompt(pad?"LEFT / RIGHT":"A / D","Adjust",x+206,y+810);
    else if(page==Page::Map){
        if(!game->assignment()){
            prompt(pad?"Y":"F",game->mapPin==game->selected?"Clear pin":"Pin location",x+204,y+810);
            area(x+186,y+795,191,58,-4);
        }
        prompt(pad?"LEFT / RIGHT":"A / D","Change list",x+game->assignment()*115+670,y+810);
        const char* action=game->race.active()?"Leave trial and travel":game->job.active()?"Leave job and travel":
            isLandmark(game->selected)?"Fast travel":game->mapPin==game->selected?"Stop GPS":"Start GPS";
        prompt(pad?"A":"ENTER",action,x+421,y+810);
        area(x+407,y+795,game->assignment()?304:232,58,-5);
        text("Map data \x7f OpenStreetMap contributors  /  ODbL 1.0",right,y+801,11,muted,sans,1);
        text("www.openstreetmap.org/copyright",right,y+824,11,muted,sans,1);
    } else {
        prompt(pad?"A":"ENTER",page==Page::Events?"Start trial":page==Page::Jobs?"Start job":
               page==Page::Pause&&game->selected==7?"Toggle":"Select",x+206,y+810);
        area(x+188,y+795,231,56,-5);
    }
}
void Hud::options(){
    const float x=minX+100,y=h*.5f-244;
    const float length=765;
    const auto& s=game->profile.cfg;
    const char* qualities[]={"Performance","Balanced","High"};
    const char* labels[]={"Sound effects","Music","Look sensitivity","Graphics","Time of day","Traffic","Units","Invert camera Y"};
    const string values[]={to_string(s.sound*10)+"%",to_string(s.music*10)+"%",to_string(s.sensitivity),
                         qualities[s.quality],daylight[s.light],s.traffic?"On":"Off",s.units?"Imperial":"Metric",s.invert?"On":"Off"};
    const char* descriptions[][3]={
        {"Adjust the sound of engines,","the city and movement.",""},
        {"Adjust the title theme and","in-car radio.",""},
        {"Set the camera speed for the","mouse and right stick.",""},
        {"Lower the detail level for","smoother play on slower","graphics cards."},
        {"Sunrise, day, midday, sunset","and night. Press Y in the","world to cycle through them."},
        {"Show pedestrians and moving","cars. Parked cars are always","available in free roam."},
        {"Choose kilometres and metres","or miles and feet.",""},
        {"Reverse the vertical axis of","the camera controls.",""},
        {"Changes are saved","automatically.",""}
    };
    for(int i=0;i<8;++i){
        float yy=y+59*i;
        const bool active=game->selected==i;
        unsigned color=active?ink:paper;
        if(active)slant(x,yy,length,54,gold,11);
        else box(x+17,yy+56,length-22,1,0x28ffffff);
        area(x,yy,length,58,i);
        text(labels[i],x+27,yy+17,19,color,strong);
        if(i<3){
            int v=i==0?s.sound:i==1?s.music:s.sensitivity;
            for(int k=0;k<10;++k)
                slant(x+346+k*20,yy+21,15,13,k<v?(active?ink:mint):(active?0x49021723:0x42d4e2e8),3);
        }
        text(values[i],x+632,yy+18,17,color,strong,.5f);
        for(int side:{-1,1}){
            float a=x+632+100*side;
            line({a+4*side,yy+27},{a-3*side,yy+20},3,color);
            line({a+4*side,yy+27},{a-3*side,yy+34},3,color);
            area(a-23,yy,46,54,side<0?-20-i:-30-i);
        }
    }
    selection(8,x,y+492,260,54,"Back");
    float hint=w-minX-500;
    text("PREFERENCES",hint,y+25,14,gold,strong,0,2.4f);
    for(int i=0;i<3;++i)text(descriptions[game->selected][i],hint,y+74+32*i,17,paper,sans);
}
void Hud::controls(){
    float left=minX+100,top=h*.5f-231;
    const bool pad=game->usingPad;
    text(pad?"Pause for Show companion and Pin Point. Use Y for a free pin, LB / RB to zoom and A to teleport.":
             "Pause for Show companion and Pin Point. Click on land or press F to move a pin and Enter to teleport.",
         left,top-34,15,mint,strong);
    const char* labels[][13]={
        {"Move","Run","Jump","Look around","Guard / strafe","Punch / combo","Kick","Wave","Enter / exit car","Centre camera","Change camera","Look back","Zoom"},
        {"Accelerate","Brake / reverse","Steer","Handbrake","Headlights","Horn","Radio","Change track","Time of day","Reset position","Map","Time trials","Pause"}
    };
    const char* keys[][13]={
        {"W A S D","SHIFT","SPACE","MOUSE","RMB","LMB / K","X","B","F / E","C","V","Q","WHEEL"},
        {"W","S","A / D","SPACE","L","H","N","[  /  ]","Y","R","M","TAB","P / ESC"}
    };
    const char* pads[][13]={
        {"LEFT STICK","A","X","RIGHT STICK","LT","RT","B","LEFT","Y","RB","LS","IN CAR","PHOTO MODE"},
        {"RT","LT","LEFT STICK","X","LEFT","RS","UP","RIGHT","SETTINGS","DOWN","VIEW","PAUSE MENU","MENU"}
    };
    for(int j=0;j<2;++j){
        float x=left+(w-2*left+77)*.5f*j;
        const float dx=(w-2*left-77)*.5f;
        text(j?"DRIVING & GAME":"ON FOOT & CAMERA",x,top,16,gold,strong,0,1.7f);
        for(int i=0;i<13;++i){
            float y=top+39+i*36;
            box(x,y+31,dx,1,0x38aec7d3);
            text(labels[j][i],x,y+4,16,paper);
            text(pad?pads[j][i]:keys[j][i],x+dx-10,y+5,14,mint,strong,1,.65f);
        }
    }
    text("FLYING CARS",left,top+521,14,gold,strong,0,1.65f);
    text(pad?"RB   Take off / land       A   Climb       B   Descend       X   Brake":
             "T   Take off / land       Shift   Climb       Ctrl   Descend       Space   Brake",
         left+182,top+521,15,paper,strong);
    text("FORMULA",left+823,top+521,14,gold,strong,0,1.65f);
    text(pad?"A   Boost        Y   Toggle race assist":"Shift   Boost        F   Toggle race assist",
         left+956,top+521,15,paper,strong);
    prompt(pad?"LB":"F2","Photo mode",left,top+566);
    if(!pad){
        prompt("F11","Fullscreen",left+216,top+566);
        prompt("G","Garage",left+429,top+566);
        prompt("J","Courier jobs",left+827,top+566);
    }
    prompt(pad?"X":"F12",pad?"Save in photo mode":"Save photo",left+(pad?218:595),top+566);
    prompt(pad?"A":"ENTER","Back",w-left-137,top+566);
    area(w-left-164,top+535,177,70,0);
    text(pad?"GAMEPAD":"KEYBOARD  /  MOUSE",w-left,top-86,13,muted,strong,1,2);
}
void Hud::result(){
    const auto& race=game->race;
    const int medal=std::clamp(race.medal,1,3);
    const unsigned c=medal==3?gold:medal==2?0xffcedeec:0xfff8965a;
    const float x=minX+100,y=h*.5f-231;
    text(caps(race.info().title),x,y,22,muted,strong,0,1.1f);
    text(clockText(race.seconds),x-5,y+52,80,paper,numbers);
    text(race.record?"PERSONAL BEST":"BEST    "+clockText(game->profile.records[race.id]),x+2,y+173,17,mint,strong,0,1.7f);
    selection(0,x,y+289,412,61,"Retry");
    selection(1,x,y+358,412,61,"Choose trial");
    selection(2,x,y+427,412,61,"Free roam");
    const V p={w-minX-397,y+175};
    circle(p,127,0xbb071824,64);
    arc(p,122,0,tau,9,c,80);
    arc(p,107,0,tau,2,c,80);
    emblem(p.x-55,p.y-31,62,c);
    text(medal==3?"GOLD":medal==2?"SILVER":"BRONZE",p.x,y+345,46,c,display,.5f);
    if(race.delta!=0)text(string(race.delta<0?"-":"+")+clockText(std::abs(race.delta))+"   vs previous best",p.x,y+425,18,paper,strong,.5f);
}
} // namespace td
