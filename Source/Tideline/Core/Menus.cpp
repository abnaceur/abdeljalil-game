#include "DriveGame.h"

namespace td {
void DriveGame::showPage(Page to,int row) {
    page=to;selected=row;pageTime=0;repeat=0;targets.clear();
}
void DriveGame::menu(Page to,int row) {
    previousMenu=page;previousSelection=selected;
    showPage(to,row);
    if(to==Page::Map)previewPin();
    if(to==Page::PinPoint)pinpoint.focus(selected);
    if(to!=Page::Photo)sound(Sfx::Confirm,.65f);
}
void DriveGame::pause() {
    if(!live())return;
    showPage(Page::Pause);
    dirty=true;sound(Sfx::Cancel,.68f);
}
void DriveGame::resume() {
    showPage(Page::World);
    sound(Sfx::Confirm,.7f);
}
int DriveGame::rows() const {
    switch(page) {
        case Page::Title:return visitorAvailable?11:10;
        case Page::Pause:return 13;
        case Page::Missions:return profile.tournament.pending()?2:1;
        case Page::Formula:return int(formulas.size());
        case Page::Standings:return 2;
        case Page::Jobs:return int(jobs.size());
        case Page::Garage:return int(models.size());
        case Page::Map:return assignment()?travelCount:placeCount;
        case Page::PinPoint:return placeCount;
        case Page::Events:return int(events.size());
        case Page::Settings:return 9;
        case Page::Help:return 1;
        case Page::Quit:return 2;
        case Page::Finish:case Page::Delivered:return 3;
        default:return 0;
    }
}
void DriveGame::cycleLighting(int direction){
    // Keep the original save IDs for day, sunset and night. All input
    // methods step through the same chronological order in either direction.
    constexpr std::array<int,daylight.size()> order{{3,0,4,1,2}};
    const int count=int(order.size());
    const int current=int(std::find(order.begin(),order.end(),profile.cfg.light)-order.begin());
    const int index=order[(current+direction+count)%count];
    profile.cfg.light=index;dirty=true;
    for(auto& c:cars)c.lamps=index==2;
    if(page==Page::Garage)showroom.vehicle.lamps=index==2;
}
void DriveGame::changeSetting(int direction){
    auto& s=profile.cfg;
    auto adjust=[direction](int& value,int limit,bool cycle=false) {
        const int count=limit+1;
        value=cycle?(value+direction+count)%count:std::clamp(value+direction,0,limit);
    };
    switch(selected) {
        case 0:adjust(s.sound,10);break;
        case 1:adjust(s.music,10);music=s.music>0;break;
        case 2:adjust(s.sensitivity,10);break;
        case 3:adjust(s.quality,2,true);break;
        case 4:cycleLighting(direction);break;
        case 5:adjust(s.traffic,1,true);break;
        case 6:adjust(s.units,1,true);break;
        case 7:adjust(s.invert,1,true);break;
        default:return;
    }
    dirty=true;sound(Sfx::Select,.7f);
}

void DriveGame::menuInput(float dt,const Input& in){
    bool back=in.pressed(Action::Back)||in.pressed(Action::Pause);
    if(page==Page::Photo){
        if(back||in.pressed(Action::Photo)||in.pressed(Action::Accept))resume();
        return;
    }
    const bool chart=page==Page::Map||page==Page::PinPoint;
    if(chart&&in.pressed(Action::Map))back=true;
    if(page==Page::Jobs&&in.pressed(Action::Jobs))back=true;
    if(page==Page::Events&&in.pressed(Action::Events))back=true;
    if(page==Page::Garage&&in.pressed(Action::Garage))back=true;
    int hover=-10;
    for(const auto& area:targets)if(area.includes(in.cursorX,in.cursorY))hover=area.row;
    bool click=in.pressed(Action::Click);
    if(click&&hover==-1)back=true;
    if(back){
        sound(Sfx::Cancel,.62f);
        switch(page){
            case Page::Title:previousMenu=page;previousSelection=selected;showPage(Page::Quit);break;
            case Page::Garage:closeGarage();break;
            case Page::Formula:showPage(Page::Missions,profile.tournament.pending()?1:0);break;
            case Page::Missions:closeMissions();break;
            case Page::Standings:startRoam(circuitPlace);break;
            case Page::Pause:case Page::Finish:case Page::Delivered:
                if(page==Page::Finish||page==Page::Delivered)startRoam(nearestPlace(center()));
                else showPage(Page::World);
                break;
            default:showPage(previousMenu,previousSelection);break;
        }
        return;
    }
    int old=selected;
    if(page==Page::PinPoint&&pinPointInput(dt,in,hover))return;
    if(((in.mouseMoved&&page!=Page::Formula)||click)&&hover>=0&&hover<rows())selected=hover;
    int delta=int(in.pressed(Action::Down))-int(in.pressed(Action::Up));
    int horizontal=int(in.pressed(Action::Right))-int(in.pressed(Action::Left));
    // One axis at a time, including when a diagonal passes between two tabs.
    // A stick still held from driving gets a short grace period on menu entry.
    repeat=std::max(0.f,repeat-dt);
    const float x=std::abs(in.steer),y=std::abs(in.forward);
    if(!in.pad||std::max(x,y)<.40f)repeat=0;
    else if(!delta&&!horizontal&&std::max(x,y)>.56f&&repeat<=0&&pageTime>.22f){
        if(x>y)horizontal=in.steer>0?1:-1;
        else delta=in.forward>0?-1:1;
        repeat=.21f;
    }
    if(page==Page::Settings&&hover<=-20&&(in.mouseMoved||click)){
        selected=(-hover)%10;
        if(click){changeSetting(hover>-30?-1:1);return;}
    }
    if(page==Page::Settings&&horizontal){
        changeSetting(horizontal);return;
    }
    if(chart&&(horizontal||(click&&hover<=-12&&hover>-12-mapTabs()))){
        const int tab=horizontal?(mapTab()+horizontal+mapTabs())%mapTabs():-12-hover;
        const int here=currentPlace();
        selected=here>=mapSections[tab]&&here<mapSections[tab+1]?here:mapSections[tab];
        if(page==Page::Map)previewPin();
        else pinpoint.focus(selected);
        sound(Sfx::Select,.57f);return;
    }
    const bool companionRow=(page==Page::Title||page==Page::Pause)&&selected==7;
    if(companionRow&&horizontal){
        setCompanion(horizontal>0);return;
    }
    if(page!=Page::Settings)delta+=horizontal;
    if(in.pressed(Action::Prev))--delta;
    if(in.pressed(Action::Next))++delta;
    if(rows()>0)selected=(selected+delta+rows())%rows();
    if(old!=selected){
        if(page==Page::Map)previewPin();
        if(page==Page::PinPoint)pinpoint.focus(selected);
        sound(Sfx::Select,.57f);
    }
    if(page==Page::Map&&(in.pressed(Action::Use)||(click&&hover==-4))){
        togglePin();return;
    }
    if(!in.pressed(Action::Accept)&&!(click&&(hover>=0||hover==-5)))return;
    if(page==Page::Formula&&click&&hover>=0)return;
    if(page==Page::Title||page==Page::Pause){
        if(selected==6){
            menu(Page::PinPoint,page==Page::Title?profile.lastPlace:mapPin>=0?mapPin:currentPlace());
            return;
        }
        if(selected==7){setCompanion(!profile.cfg.showCompanion);return;}
        if(selected==8){openMissions();return;}
    }
    switch(page){
        case Page::Title:
            if(selected==0){startRoam(profile.lastPlace);sound(Sfx::Confirm);}
            else if(selected==1)menu(Page::Events);
            else if(selected==2)openGarage();
            else if(selected==3)menu(Page::Jobs,suggestedJob());
            else if(selected==4)menu(Page::Settings);
            else if(selected==5)menu(Page::Help);
            else if(selected==9&&visitorAvailable)requestVisitor=true;
            else menu(Page::Quit);
            break;
        case Page::Pause:
            if(selected==0)resume();
            else if(selected==1)menu(Page::Events,race.active()?race.id:0);
            else if(selected==2){
                if(gp.active()){gp.fullMap=!gp.fullMap;resume();}
                else menu(Page::Map,mapPin>=0?mapPin:currentPlace());
            }
            else if(selected==3){if(assignment())startRoam(gp.active()?circuitPlace:currentPlace());else {recover();resume();}}
            else if(selected==4){
                if(gp.active())startGrandPrix();
                else if(race.active())startRace(race.id);
                else if(job.active())startJob(job.id);
                else if(interaction()){resume();notify("Finish using the door first");}
                else openGarage();
            }
            else if(selected==5)menu(Page::Jobs,job.active()?job.id:suggestedJob());
            else if(selected==9)menu(Page::Settings);
            else if(selected==10)menu(Page::Help);
            else if(selected==11){
                showTitle();
            } else menu(Page::Quit);
            break;
        case Page::Missions:
            if(profile.tournament.pending()&&selected==0){
                if(gp.active()){closeMissions();resume();}
                else startGrandPrix();
            }else{
                showPage(Page::Formula,std::max(0,profile.tournament.choice));
                sound(Sfx::Confirm);
            }
            break;
        case Page::Formula:startGrandPrix(selected);break;
        case Page::Standings:
            if(selected==1)startRoam(circuitPlace);
            else if(profile.tournament.pending())startGrandPrix();
            else {startRoam(circuitPlace);pause();selected=8;openMissions();showPage(Page::Formula,profile.tournament.choice);}
            break;
        case Page::Settings:
            if(selected==8){showPage(previousMenu,previousSelection);sound(Sfx::Confirm);}
            else changeSetting(1);
            break;
        case Page::Garage:pickVehicle();break;
        case Page::Jobs:startJob(selected);break;
        case Page::Delivered:
            if(selected==0)menu(Page::Jobs,(job.id+1)%int(jobs.size()));
            else if(selected==1)startJob(job.id);
            else startRoam(currentPlace());
            break;
        case Page::Events:startRace(selected);sound(Sfx::Confirm);break;
        case Page::Map:
            if(isRoadStop(selected))togglePin();
            else {warp(selected);sound(Sfx::Confirm);}
            break;
        case Page::PinPoint:teleport();break;
        case Page::Finish:
            if(selected==0)startRace(race.id);
            else if(selected==1)menu(Page::Events,(race.id+1)%int(events.size()));
            else startRoam(currentPlace());
            sound(Sfx::Confirm);
            break;
        case Page::Help:showPage(previousMenu,previousSelection);sound(Sfx::Confirm);break;
        case Page::Quit:
            if(selected==1){quit=true;dirty=true;}
            else showPage(previousMenu,previousSelection);
            break;
        default:break;
    }
}
}
