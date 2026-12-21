#include "Ink.h"

namespace td {
using namespace style;
namespace {
constexpr unsigned teamColors[]={0xffff5052,0xff23e8ca,0xffffba32};
constexpr const char* specialties[]={"Top speed","Cornering grip","Acceleration"};
constexpr unsigned night=0xf0061421;
constexpr unsigned dash=0xe1071927;
constexpr unsigned rule=0x62b2cbd7;
unsigned driverColor(const DriveGame& game,int id){
    return id?0xff000000|game.gridCar(id).spec().paint:gold;
}
}
void Hud::raceFlag(float x,float y,float size,unsigned color){
    for(int i=0;i<6;++i)for(int j=0;j<4;++j)if((i+j)%2==0)
        slant(x+(i+.19f*(3-j))*size,y+j*size,size,size,color,.19f*size);
}
void Hud::missionRow(float x,float y,float length,float height){
    selection(8,x,y,length,height,"Missions");
    const bool active=game->selected==8;
    const float mid=y+.5f*height;
    const float left=x+length-149;
    slant(left,mid-12,105,24,active?ink:mint,5);
    raceFlag(left+9,mid-7,3.5f,active?mint:ink);
    text(game->profile.tournament.pending()?"RESUME":"RACE",left+68,mid-6,12,active?mint:ink,strong,.5f,.9f);
}
void Hud::circuitDiagram(float x,float y,float span,bool live){
    // Orient the long straight across the screen. Keep the geometry and
    // the vehicle dots on the very same centreline as the race.
    auto at=[=](float metres){
        V p=marinaPoint(metres).p;
        return V{x+(p.y-40.f)*span/1665.f,y+(22727.f-p.x)*span/1665.f};
    };
    const float weight=span>500?5.5f:span>300?4.3f:3.4f;
    for(int pass=0;pass<2;++pass){
        V last=at(0);
        for(int i=1;i<=424;++i){
            V next=at(circuitLength*i/424);
            const unsigned col=!pass?0xc0031019:live?0xffb8d0d7:mint;
            const V overlap=(next-last).unit()*.45f;
            line(last-overlap,next+overlap,weight+(pass?0:4),col);last=next;
        }
    }
    const V start=at(0);
    line(start+V{-7,-3},start+V{7,3},3.2f,gold);
    if(live){
        for(int i=gridSize-1;i>=0;--i){
            if(game->gp.cleared(i))continue;
            const V p=at(game->gp.field[i].metres);
            const float radius=i?(span>500?6.f:3.1f):(span>500?8.f:5);
            circle(p,radius+1.75f,ink,12);
            circle(p,radius,driverColor(*game,i),12);
            if(!i)arc(p,radius+4,0,tau,1.6f,gold,24);
        }
    }else{
        V dot=at(std::fmod(game->uiTime*250,circuitLength));
        circle(dot,8,ink);circle(dot,5,paper);
        circle(start,8,ink);circle(start,5,gold);
        raceFlag(start.x-33,start.y-15,3.5f,gold);
    }
}
void Hud::missions(){
    const auto& cup=game->profile.tournament;
    const bool picking=game->page==Page::Formula,pad=game->usingPad;
    const float x=minX+90,y=h*.5f-450,right=w-minX-90;
    const float span=487;
    const float mid=x+span;
    // A broad fade leaves the model and the actual pit straight visible.
    grad(0,0,mid-14,h,0xff041522,0xf3091c2d);
    grad(mid-14,0,326,h,0xf3091c2d,0x00071a29);
    grad(0,0,w,y+250,0xdd050f1d,0x00091b2b,true);
    grad(0,h-y-301,w,y+301,0x00031928,0xff031423,true);
    raceFlag(x,y+63,6.6f,gold);
    text(picking?"MISSIONS   /   MARINA CIRCUIT":"MISSIONS",x+68,y+69,15,gold,strong,0,2.4f);
    slant(right-151,y+53,141,50,dash,12);
    prompt(pad?"B":"ESC","Back",right-126,y+65);
    area(right-166,y+42,180,74,-1);
    if(!picking){
        text("MARINA CIRCUIT",x-3,y+122,49,paper,display,0,-.9f);
        text("TOURNAMENT",x-3,y+186,49,paper,display,0,-.9f);
        text("YAS ISLAND     /     ABU DHABI",x+1,y+259,14,mint,strong,0,2);
        box(x,y+309,span,186,0xb1112f42);
        for(int j=0;j<16;++j)box(x+13+30*j,y+310,1,184,0x1085b7c8);
        for(int j=0;j<6;++j)box(x,y+326+30*j,span,1,0x1085b7c8);
        circuitDiagram(x+21,y+329,280,false);
        box(x+319,y+330,1.5f,145,rule);
        text(game->profile.cfg.units?"3.282 MI":"5.281 KM",x+341,y+347,17,paper,strong);
        text("16 TURNS",x+341,y+394,17,paper,strong);
        text("8 DRIVERS",x+341,y+441,17,paper,strong);
        text("THREE ROUNDS",x,y+521,13,gold,strong,0,1.8f);
        for(int i=0;i<3;++i){
            float row=y+554+33*i;
            const bool done=cup.pending()&&i<cup.round;
            text(two(i+1),x,row,16,done?mint:subdued,numbers);
            text(rounds[i],x+48,row,17,done?mint:paper,strong);
            text(done?"Complete":i==2?"2 laps":"1 lap",mid-1,row,16,done?mint:muted,strong,1);
        }
        if(cup.pending()){
            selection(0,x,y+667,span-10,56,game->gp.active()?"Resume race":"Resume round "+to_string(cup.round+1));
            selection(1,x,y+727,span-10,54,"New tournament");
        }else{
            selection(0,x,y+684,span-10,66,"Choose Formula");
            // The mission itself is also clickable, including its track card.
            area(x,y+114,span,531,0);
        }
        const float info=right-507;
        grad(info-50,y+692,565,118,0x52071422,0xe8071521);
        text(cup.pending()?caps(formulas[cup.choice].name)+"    /    "+to_string(cup.points[0])+" PTS":
            cup.bestFinish?"BEST FINISH   P"+to_string(cup.bestFinish)+"    /    "+to_string(cup.titles)+(cup.titles==1?" TITLE":" TITLES"):"FORMULA SERIES",
            right-20,y+708,17,gold,strong,1,1.8f,true);
        text("Score the most points across all three rounds.",right-20,y+746,17,paper,strong,1,0,true);
        text(cup.bestLap?"Best lap    "+clockText(cup.bestLap):"Progress saves after each round.",right-20,y+778,15,muted,strong,1);
        prompt(pad?"D-PAD":"W / S","Navigate",x,y+813);
        prompt(pad?"A":"ENTER","Select",x+192,y+813);
        return;
    }
    text("CHOOSE FORMULA",x-3,y+128,45,paper,display,0,-1.1f);
    text("Pick one car for the full tournament.",x,y+202,18,muted,strong);
    const int chosen=game->selected;
    for(int i=0;i<3;++i){
        const auto& spec=formulas[i];
        const unsigned paint=teamColors[i];
        const bool active=i==chosen;
        const float yy=y+264+119*i;
        area(x-8,yy,span+18,105,i);
        slant(x-7,yy,span,105,active?paper:0xe8153041,17);
        slant(x-7,yy,9,105,paint,17);
        text(numbersOnCars[i],x+34,yy+32,39,active?ink:paint,numbers,0,-1.2f);
        box(x+108,yy+24,1.5f,59,active?0x40233f50:rule);
        text(spec.name,x+136,yy+22,24,active?ink:paper,display);
        text(specialties[i],x+137,yy+64,16,active?slate:muted,strong);
        if(active){
            const float ax=x+span-46;
            circle({ax,yy+52},17,ink);
            line({ax-8,yy+52},{ax-2,yy+58},3.3f,paint);
            line({ax-3,yy+58},{ax+8,yy+46},3.3f,paint);
        }
    }
    if(cup.pending())text("Joining starts over and resets this tournament's points.",x,y+636,14,gold,strong);
    else if(game->profile.cfg.showCompanion)text("Single seater   /   Nora will rejoin you in free roam.",x,y+636,15,muted,strong);
    slant(x-5,y+686,span,67,gold,14);
    text("Join tournament",x+26,y+707,23,ink,strong);
    key(pad?"A":"ENTER",mid-(pad?63:92),y+706,26);
    area(x-5,y+682,span+14,76,-5);
    prompt(pad?"D-PAD":"W / S","Choose car",x,y+813);
    const auto& model=formulas[chosen];
    const float stats=right-612;
    grad(stats-14,y+678,645,144,0xc4061724,night);
    box(stats-14,y+678,645,3,teamColors[chosen]);
    const string labels[]={"TOP SPEED","ACCELERATION","GRIP"};
    const float meter[]={model.topSpeed/96.f,model.power/17.95f,model.grip/1.14f};
    const bool imperial=game->profile.cfg.units;
    const string statsText[]={to_string(int(std::round(model.topSpeed*(imperial?2.23694f:3.6f))))+(imperial?" MPH":" KM/H"),
                              to_string(int(meter[1]*100+.5f))+" / 100",to_string(int(meter[2]*100+.5f))+" / 100"};
    for(int i=0;i<3;++i){
        const float dx=stats+14+i*207;
        text(labels[i],dx,y+707,13,muted,strong,0,1.25f);
        text(statsText[i],dx,y+745,21,paper,strong);
        box(dx,y+790,161,6,0xff314354);
        box(dx,y+790,161*meter[i],6,teamColors[chosen]);
    }
}


void Hud::standings(){
    const auto& gp=game->gp;
    const auto& cup=game->profile.tournament;
    const Grid order=cup.standings();
    const bool final=!cup.pending(),won=final&&!order[0],pad=game->usingPad;
    const int finish=int(std::find(order.begin(),order.end(),0)-order.begin())+1;
    const float x=minX+92,y=h*.5f-450,right=w-minX-92;
    const float table=right-751;
    box(0,0,w,h,0xc9061420);
    grad(0,0,w*.63f,h,0xee041624,0x00071629);
    grad(w*.54f,0,w*.46f,h,0x0012293a,0xdf021621);
    raceFlag(x,y+67,7,gold);
    text("MARINA CIRCUIT   /   ROUND "+to_string(gp.round+1)+" OF 3",x+72,y+73,16,gold,strong,0,2);
    text(won?"CHAMPION":final?"FINAL RESULT":"ROUND RESULT",x-3,y+137,49,paper,display,0,-1.2f);
    text(final?"TOURNAMENT POSITION":caps(rounds[gp.round]),x,y+247,17,muted,strong,0,1.9f);
    const string position="P"+to_string(final?finish:gp.rank());
    text(position,x-5,y+290,110,won?gold:mint,display,0,-3);
    const float pointsX=x+width(position,110,display,-3)+40;
    text(final?to_string(cup.points[0]):"+"+to_string(awards[gp.rank()-1]),pointsX,y+323,40,gold,numbers);
    text(final?"TOTAL POINTS":"ROUND POINTS",pointsX,y+381,13,paper,strong,0,1.6f);
    box(x,y+449,456,1.5f,rule);
    const string labels[]={"Race time","Fastest lap","Personal best"};
    const auto& r=gp.field[0];
    const float clocks[]={r.finishTime,r.fastest,cup.bestLap};
    for(int i=0;i<3;++i){
        const float yy=y+479+i*41;
        text(labels[i],x,yy,17,muted,strong);
        text(clockText(clocks[i]),x+455,yy-2,20,i==2&&gp.best?mint:paper,numbers,1);
    }
    if(!final)text("Up next    /    "+string(rounds[cup.round]),x,y+628,16,mint,strong);
    else text(won?"You won the Marina Circuit Tournament.":string(drivers[order[0]])+" wins the tournament.",x,y+628,16,gold,strong);
    selection(0,x-5,y+679,455,62,final?"Race again":"Next round");
    selection(1,x-5,y+746,455,62,"Free roam");
    prompt(pad?"A":"ENTER","Select",x,y+833);
    prompt(pad?"B":"ESC","Free roam",x+188,y+833);
    area(x+170,y+817,166,58,-1);
    text("CHAMPIONSHIP",table,y+144,30,paper,display);
    text(final?"FINAL":"AFTER ROUND "+to_string(cup.round),right,y+152,14,mint,strong,1,1.65f);
    box(table,y+213,751,39,0xff193343);
    const float lineY=y+226;
    text("POS",table+23,lineY,13,muted,strong);
    text("DRIVER",table+95,lineY,13,muted,strong);
    text("FINISH",table+371,lineY,13,muted,strong,1);
    text("TIME",table+513,lineY,13,muted,strong,1);
    text("GAIN",table+601,lineY,13,muted,strong,1);
    text("PTS",right-26,lineY,13,muted,strong,1);
    for(int rank:driverIds){
        const int id=order[rank];
        const int place=gp.rank(id);
        const float yy=y+255+63*rank;
        const unsigned color=id?paper:ink;
        box(table,yy,751,60,id?dash:gold);
        box(table+68,yy+14,5,32,id?driverColor(*game,id):ink);
        text(to_string(rank+1),table+37,yy+20,20,color,numbers,.5f);
        text(drivers[id],table+96,yy+20,19,color,strong);
        if(!id)text("YOU",table+254,yy+23,13,ink,strong,0,1.1f);
        text("P"+to_string(place),table+371,yy+20,19,color,strong,1);
        const float time=gp.field[id].finishTime;
        text(time>0?clockText(time):"DNF",table+513,yy+22,16,color,numbers,1);
        text("+"+to_string(awards[place-1]),table+601,yy+21,18,id?mint:ink,strong,1);
        text(to_string(cup.points[id]),right-26,yy+19,21,color,numbers,1);
    }
    text("Ties go to the better finish in the latest race.",table,y+788,15,muted,strong);
}

void Hud::marinaOverlay(){
    const auto& gp=game->gp;
    const auto& cup=game->profile.tournament;
    const auto& r=gp.field[0];
    const auto& c=game->car();
    const auto& m=game->motor;
    const bool pad=game->usingPad,imperial=game->profile.cfg.units;
    const float x=minX+44,right=w-minX-44,mid=w*.5f;
    const float top=35;
    // Timing tower. The same colours follow each driver around the map.
    slant(x,top,261,52,night,10);
    box(x+9,top+52,251,3,gold);
    text("P"+to_string(gp.rank()),x+24,top+11,27,gold,display);
    text("/ 8",x+85,top+20,16,muted,strong);
    text("LAP "+to_string(r.laps+1)+" / "+to_string(gp.laps),x+237,top+17,18,paper,strong,1);
    for(int i:driverIds){
        const int id=gp.order[i];
        const float yy=top+59+32*i;
        box(x+9,yy,251,30,id?0xcd051826:gold);
        text(to_string(i+1),x+27,yy+8,14,id?paper:ink,numbers,.5f);
        box(x+44,yy+5,4,20,id?driverColor(*game,id):ink);
        text(id?drivers[id]:"You",x+61,yy+7,15,id?paper:ink,strong);
        const auto& other=gp.field[id];
        const float distanceMetres=other.metres-r.metres;
        string label;
        if(!id)label="P"+to_string(gp.rank());
        else if(other.finishTime)label="FIN";
        else if(gp.countdown<=0)label=std::abs(distanceMetres)<.5f?"LEVEL":
            (distanceMetres>=0?"+":"-")+distanceText(std::abs(distanceMetres),imperial);
        text(label,x+246,yy+9,13,id?muted:ink,strong,1);
    }
    slant(right-299,top,291,94,dash,14);
    text("ROUND "+to_string(gp.round+1)+" / 3",right-266,top+16,14,gold,strong,0,1.15f);
    text("RACE",right-21,top+16,13,muted,strong,1,1.4f);
    text(clockText(float(gp.seconds)),right-21,top+43,30,paper,numbers,1);
    float until=0;
    const int corner=marinaTurn(r.metres,until);
    // A few of the GP04 turn markers lie on a brief straight at the apex.
    constexpr int directions[]={-1,-1,1,-1,-1,-1,1,-1,-1,1,1,1,-1,-1,1,1};
    const float angle=float(directions[corner-1]);
    const bool brake=c.speed>12&&(cup.assist?m.braking>.12f:gp.brakeHint>.52f);
    slant(right-253,top+101,245,42,brake?0xfbe64e36:dash,9);
    const V tip={right-223+signum(angle)*8,top+122};
    line(tip,tip+V{-signum(angle)*9,-9},3,paper);
    line(tip,tip+V{-signum(angle)*9,9},3,paper);
    text(brake?(cup.assist?"BRAKING":"BRAKE"):"TURN "+to_string(corner),right-200,top+115,14,paper,strong);
    text(brake?"T"+to_string(corner):distanceText(until,imperial),right-20,top+115,14,brake?paper:mint,strong,1);
    if(gp.fullMap){
        const float sx=mid-352,sy=h*.5f-229;
        box(sx,sy,704,446,0xe8051826);
        raceFlag(sx+30,sy+32,4.6f,gold);
        text("YAS MARINA CIRCUIT",sx+85,sy+31,18,paper,display);
        text(pad?"VIEW   /   CLOSE":"M   /   CLOSE",sx+673,sy+34,13,muted,strong,1,1);
        circuitDiagram(sx+46,sy+91,612,true);
    }else{
        grad(0,h-279,x+312,279,0xc5041421,0x00041421);
        circuitDiagram(x+17,h-216,267,true);
        text(pad?"VIEW    CIRCUIT MAP":"M    CIRCUIT MAP",x+14,h-54,13,paper,strong,0,1.35f,true);
    }
    // Gear, rev strip and the recoverable boost reserve.
    const float panel=right-329,yy=h-207;
    slant(panel,yy,307,167,dash,24);
    for(int i=0;i<19;++i){
        const unsigned hue=i<12?mint:i<16?gold:coral;
        slant(panel+38+i*14.1f,yy+19,11,8,m.rpm>(i+.35f)/19?hue:0xff304253,2);
    }
    slant(panel+33,yy+41,63,57,ink,9);
    text(to_string(m.gear),panel+69,yy+51,35,gold,numbers,.5f);
    text(to_string(int(c.speed*(imperial?2.23694f:3.6f)+.5f)),panel+229,yy+45,47,paper,numbers,1,-1);
    text(imperial?"MPH":"KM/H",panel+289,yy+76,13,muted,strong,1);
    text(pad?"A":"SHIFT",panel+28,yy+113,13,paper,strong);
    text(r.charging?"CHARGING":"BOOST",panel+88,yy+113,13,r.boosting?gold:mint,strong,0,1.1f);
    text(to_string(int(r.energy*100+.5f))+"%",panel+285,yy+113,13,paper,numbers,1);
    slant(panel+26,yy+139,257,8,0xff34495a,3);
    if(r.energy>.005f)slant(panel+26,yy+139,257*r.energy,8,r.boosting?gold:mint,3);
    const float footer=h-76;
    if(gp.countdown>0||gp.seconds<4){
        slant(mid-373,footer-16,738,58,dash,12);
        prompt(pad?"RT":"W","Throttle",mid-338,footer);
        prompt(pad?"LS":"A / D","Steer",mid-190,footer);
        prompt(pad?"LT":"S","Brake",mid-57,footer);
        prompt(pad?"A":"SHIFT","Boost",mid+65,footer);
        prompt(pad?"Y":"F",cup.assist?"Assist on":"Assist off",mid+216,footer);
    }else{
        slant(mid-198,footer-10,386,46,dash,9);
        prompt(pad?"Y":"F",cup.assist?"Assist on":"Assist off",mid-176,footer);
        prompt(pad?"L3":"V","View",mid-33,footer);
        prompt(pad?"DOWN":"R","Reset",mid+74,footer);
    }
    if(gp.countdown>0){
        slant(mid-217,43,420,119,night,14);
        text(caps(rounds[gp.round]),mid,62,16,paper,strong,.5f,1.9f);
        const int count=gridLights(gp.countdown);
        for(int i=0;i<5;++i){
            V lamp={mid+(i-2)*71,120};
            if(i<count)circle(lamp,29,0x40ff2412);
            circle(lamp,23,black);
            circle(lamp,19,i<count?0xffff3728:0xff283442);
            if(i<count)circle(lamp+V{-4,-5},9,0xffff6751);
        }
    }else if(gp.seconds<1.3){
        slant(mid-134,56,252,74,mint,16);
        text("GO",mid,71,42,ink,display,.5f);
    }else if(gp.reset>0||game->toastTime>0||gp.lapBanner>0){
        const string message=gp.reset>0?"Resetting   /   "+decimal(gp.reset):game->toastTime>0?game->toast:
            string(gp.best?"Personal best    ":"Lap    ")+clockText(r.lastLap);
        const float length=width(message,18,strong)+63;
        slant(mid-length*.5f-5,54,length,49,night);
        text(message,mid,69,18,mint,strong,.5f);
    }
}
}

