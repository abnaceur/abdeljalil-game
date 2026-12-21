#include "Checks.h"
#include "DriveHUD.h"
#include "Presentation.h"
#include "RoadFX.h"
#include "Mixer.h"

using namespace test;
using A=Action;
using P=Page;

namespace {
void survey(const Islands& world){
    const auto start=marinaPoint(0);
    REQUIRE_GAME(distance(start.p,V(22302.4f,977.92f,2.663f))<.2f);
    REQUIRE_GAME(distance(marinaPoint(-1).p,marinaPoint(circuitLength-1).p)<.001f);
    REQUIRE_GAME(distance(marinaPoint(2*circuitLength).p,start.p)<.001f);
    int seen=0;
    float height=0;
    for(int i=0;i<2*int(circuitLength);++i){
        const float metres=i*.5f;
        const auto q=marinaPoint(metres),next=marinaPoint(metres+.5f);
        REQUIRE_GAME(q.left>4.8f&&q.right>4.8f&&q.pace>10);
        REQUIRE_GAME(std::abs(distance(q.p,next.p)-.5f)<.015f);
        REQUIRE_GAME(std::abs(wrap(q.yaw-next.yaw))<.10f);
        height=std::max(height,q.p.z);
        float until=0;
        const int number=marinaTurn(metres,until);
        REQUIRE_GAME(number>=1&&number<=16&&until>=0&&until<1300);
        seen|=1<<(number-1);
        for(float fraction:{-1.f,-.5f,0.f,.5f,1.f}){
            const auto p=q.offset(fraction*((fraction<0?q.left:q.right)-1.10f));
            REQUIRE_GAME(std::abs(world.floor(p+up(.4f),true)-p.z)<.004f);
            REQUIRE_GAME(!world.obstacle(p,.98f,1.22f,.23f));
        }
    }
    REQUIRE_GAME(seen==65535&&height>7);
    std::puts("GP04 grid and finish stripe, 16 turns, widths, elevation and 52,810 road probes passed.");
}

void checkUi(DriveGame& g,Hud& hud,int w=1280,int h=720){
    const auto& frame=hud.draw(g,w,h);
    REQUIRE_GAME(!frame.vertices.empty()&&frame.vertices.size()<100000);
    for(const auto& v:frame.vertices)
        REQUIRE_GAME(std::isfinite(v.x)&&std::isfinite(v.y)&&std::abs(v.x)<w*2&&std::abs(v.y)<h*2);
    for(const auto& r:g.targets)
        REQUIRE_GAME(r.left>=0&&r.top>=0&&r.right<=1&&r.bottom<=1&&r.left<r.right&&r.top<r.bottom);
    REQUIRE_GAME(g.view(float(w)/h).fov>10&&g.view(float(w)/h).fov<130);
}
void click(DriveGame& g,Hud& hud,int row){
    checkUi(g,hud,1024,768);
    Input in;in.mouseMoved=true;
    for(const auto& hit:g.targets)if(hit.row==row){
        in.cursorX=(hit.left+hit.right)*.5f;
        in.cursorY=(hit.top+hit.bottom)*.5f;break;
    }
    REQUIRE_GAME(in.cursorX>0);
    g.tick(.016f,in);in.press(A::Click);g.tick(.016f,in);
}
void menus(DriveGame& g,Hud& hud){
    auto hit=[&](int i){click(g,hud,i);};
    const auto old=g.profile.encode();
    REQUIRE_GAME(old.size()==140&&old[3]=='6');
    hit(7);REQUIRE_GAME(g.showNora());
    const auto eye=g.camera.eye;
    hit(8);REQUIRE_GAME(g.page==P::Missions&&!g.showNora());
    hit(0);REQUIRE_GAME(g.page==P::Formula&&g.rows()==3);
    for(int choice:{0,2,1}){
        hit(choice);REQUIRE_GAME(g.page==P::Formula&&g.selected==choice);
        const auto& c=g.gridCar(0);
        REQUIRE_GAME(c.kind==firstFormula+choice&&c.singleSeater());
        REQUIRE_GAME(CarDraw(c,true).count==5&&CarDraw(c,false).count==5);
        REQUIRE_GAME(CarDraw(c,true).parts[0].mesh==formulaMesh+choice*2);
        checkUi(g,hud,3440,1440);
    }
    hit(-1);hit(-1);
    REQUIRE_GAME(g.page==P::Title&&g.selected==8&&g.showNora()&&distance(eye,g.camera.eye)<.01f);
    g.startRace(0);
    const Car previous=g.car();
    button(g,A::Pause);hit(8);hit(0);hit(2);hit(-1);hit(-1);
    REQUIRE_GAME(g.page==P::Pause&&g.race.active()&&g.drivingNow());
    REQUIRE_GAME(g.car().kind==previous.kind&&distance(previous.p,g.car().p)==0);
    hit(8);hit(0);hit(2);hit(-5);
    REQUIRE_GAME(g.gp.active()&&g.car().kind==firstFormula+2&&!g.race.active()&&g.mapPin<0);
    REQUIRE_GAME(g.profile.cfg.showCompanion&&!g.showNora()&&g.profile.tournament.pending());
    REQUIRE_GAME(g.profile.encode().size()==228&&g.profile.encode()[3]=='7');
    REQUIRE_GAME(g.gp.rank()==5&&g.mapName(circuitPlace)=="Yas Marina Circuit");
    int visible=0;
    for(int i=0;i<int(g.cars.size());++i)visible+=g.visible(i);
    REQUIRE_GAME(visible==8);
    for(int k:driverIds){
        const auto& r=g.gp.field[g.gp.order[k]];
        REQUIRE_GAME(std::abs(r.metres+15.21f+k*8.021f)<.01f);
        REQUIRE_GAME(r.offset*(k%2?1:-1)>3.2f);
    }
    std::puts("Missions, back, car selection and Join tournament passed by pointer. The trial car was restored on cancel.");
}

void controls(DriveGame& g,Hud& hud){
    Input drive;drive.forward=1;drive.sprint=true;
    RoadFX fx;
    const auto start=g.center();
    ticks(g,220,drive);fx.gather(g);
    REQUIRE_GAME(g.gp.countdown>0&&gridLights(g.gp.countdown)==5&&g.car().speed==0&&distance(start,g.center())==0);
    REQUIRE_GAME(!fx.triangles.empty()&&heard(g,Sfx::Count));
    checkUi(g,hud);
    ticks(g,94,drive);
    REQUIRE_GAME(heard(g,Sfx::Go)&&g.car().speed>18&&g.gp.field[0].boosting&&g.gp.field[0].energy<1);
    const float energy=g.gp.field[0].energy,launchSpeed=g.car().speed;
    Input slow;slow.brake=true;
    ticks(g,20,slow);
    REQUIRE_GAME(g.gp.field[0].energy>energy&&g.car().speed<launchSpeed-8&&g.car().stopping);
    button(g,A::Use);REQUIRE_GAME(!g.profile.tournament.assist&&g.drivingNow());
    const float side=g.gp.field[0].offset;
    drive.steer=1;ticks(g,29,drive);REQUIRE_GAME(g.gp.field[0].offset>side+.5f);
    drive.steer=0;
    button(g,A::Map);REQUIRE_GAME(g.gp.fullMap&&g.live());checkUi(g,hud);
    button(g,A::Photo);REQUIRE_GAME(g.page==P::Photo);button(g,A::Back);
    for(int i=1;i<=3;++i){button(g,A::Camera);REQUIRE_GAME(g.cameraMode==i%3);}
    button(g,A::Pause);
    const double prior=g.gp.seconds;
    const Car car=g.car();ticks(g,10,drive);
    click(g,hud,8);click(g,hud,1);click(g,hud,1);button(g,A::Back);
    REQUIRE_GAME(g.page==P::Missions&&g.rows()==2);
    click(g,hud,0);REQUIRE_GAME(g.live()&&g.gp.seconds==prior&&distance(car.p,g.car().p)==0);
    for(A key:{A::Garage,A::Events,A::Jobs})button(g,key);
    REQUIRE_GAME(g.live()&&g.gp.active()&&g.gp.seconds==prior);
    float d=g.gp.field[0].metres;
    button(g,A::Recover);
    REQUIRE_GAME(g.gp.reset>1.9f&&g.car().speed==0);
    ticks(g,112,drive);REQUIRE_GAME(g.gp.field[0].metres==d);
    ticks(g,47,drive);REQUIRE_GAME(g.gp.field[0].metres>d);
    button(g,A::Pause);click(g,hud,4);
    REQUIRE_GAME(g.live()&&g.gp.countdown>3.9f&&!g.gp.seconds&&!g.profile.tournament.assist);
    button(g,A::Use);REQUIRE_GAME(g.profile.tournament.assist);
    button(g,A::Pause);click(g,hud,6);REQUIRE_GAME(g.page==P::PinPoint);
    click(g,hud,circuitPlace);
    REQUIRE_GAME(g.live()&&!g.gp.active()&&!g.drivingNow()&&g.showNora());
    REQUIRE_GAME(g.profile.tournament.round==0&&g.profile.tournament.choice==2);
    button(g,A::Pause);click(g,hud,8);click(g,hud,0);
    REQUIRE_GAME(g.live()&&g.gp.countdown>3.9f&&g.car().kind==firstFormula+2);
    button(g,A::Pause);click(g,hud,3);
    REQUIRE_GAME(!g.assignment()&&g.showNora()&&g.currentPlace()==circuitPlace);
    std::puts("Lights, launch, boost, regeneration, steering, assist, map, reset, pause, retry, Pin Point and Nora passed.");
}


void compete(DriveGame& g,Hud& hud,int choice,const Bytes& map){
    button(g,A::Pause);click(g,hud,8);
    click(g,hud,g.profile.tournament.pending()?1:0);
    while(g.selected!=choice)button(g,A::Right);
    button(g,A::Accept);
    REQUIRE_GAME(g.live()&&g.gp.round==0&&g.profile.tournament.choice==choice);
    const int streetCount=int(g.cars.size())-gridSize+1;
    const auto garage=g.profile.garage;
    int bestPlace=gridSize;
    float maxSpeed=0;
    for(int round=0;round<3;++round){
        auto& cup=g.profile.tournament;
        REQUIRE_GAME(g.gp.round==round&&cup.round==round&&cup.valid());
        const auto points=cup.points;
        if(round==1)REQUIRE_GAME(std::equal(cup.order.rbegin(),cup.order.rend(),g.gp.order.begin()));
        if(round==2)REQUIRE_GAME(g.gp.order==cup.standings());
        REQUIRE_GAME(g.gp.laps==(round==2?2:1));
        Input gas;gas.forward=1;gas.sprint=true;
        int completed=0;
        RoadFX fx;
        for(int i=0;i<3500&&g.live();++i){
            const auto& player=g.gp.field[0];
            const float before=player.metres;
            g.tick(.1f,gas);
            g.sounds.clear();
            REQUIRE_GAME(g.camera.eye.finite()&&std::isfinite(g.camera.yaw)&&g.center().finite());
            REQUIRE_GAME(player.metres>=before&&player.metres-before<13.1f);
            REQUIRE_GAME(g.car().speed>=0&&g.car().speed<=formulas[choice].topSpeed+6.01f);
            maxSpeed=std::max(maxSpeed,g.car().speed);
            bestPlace=std::min(bestPlace,g.gp.rank());
            REQUIRE_GAME(g.motor.gear>=1&&g.motor.gear<=8&&player.energy>=0&&player.energy<=1);
            if(completed!=player.laps){
                REQUIRE_GAME(player.laps==completed+1&&player.lastLap>80&&player.lastLap<145);
                completed=player.laps;
            }
            if(i%11==0){
                fx.gather(g);
                for(auto& vert:fx.triangles)REQUIRE_GAME(vert.p.finite()&&vert.color.finite()&&vert.alpha>=0&&vert.alpha<=1);
                for(int id:driverIds){
                    const auto& r=g.gp.field[id];
                    const auto p=marinaPoint(r.metres);
                    REQUIRE_GAME(r.offset>=1.11f-p.left&&r.offset<=p.right-1.11f);
                    const auto& car=g.gridCar(id);
                    REQUIRE_GAME(car.singleSeater()&&car.p.finite()&&std::isfinite(car.wheel));
                    if(!g.gp.cleared(id))REQUIRE_GAME(distance(car.p,p.offset(r.offset))<.01f);
                }
            }
        }
        REQUIRE_GAME(g.page==P::Standings&&g.dirty&&g.profile.garage==garage&&completed==g.gp.laps);
        checkUi(g,hud,1024,576);
        REQUIRE_GAME(cup.valid()&&cup.round==round+1&&cup.order==g.gp.order&&cup.bestLap>80);
        float last=0;
        for(int place:driverIds){
            const int driver=cup.order[place];
            REQUIRE_GAME(cup.points[driver]==points[driver]+awards[place]);
            const auto& r=g.gp.field[driver];
            REQUIRE_GAME(r.finishTime>=last&&r.fastest>80&&r.finishTime>=r.fastest&&r.finishTime<299);
            last=r.finishTime;
        }
        const Bytes saved=g.profile.encode();
        Profile copy;REQUIRE_GAME(copy.decode(saved)&&copy.encode()==saved);
        REQUIRE_GAME(copy.cfg.showCompanion&&copy.tournament.standings()==cup.standings());
        if(round==0&&choice==0){
            // Leave after a completed round, then restart the application.
            click(g,hud,1);
            REQUIRE_GAME(g.live()&&g.showNora()&&!g.assignment()&&int(g.cars.size())==streetCount);
            DriveGame fresh;REQUIRE_GAME(fresh.load(map,g.profile.encode()));
            auto& t=fresh.profile.tournament;
            REQUIRE_GAME(t.choice==choice&&t.round==1&&t.points==cup.points&&t.order==cup.order);
            REQUIRE_GAME(fresh.showNora()&&fresh.profile.cfg.showCompanion);
            click(fresh,hud,8);click(fresh,hud,0);
            REQUIRE_GAME(fresh.gp.round==1&&fresh.car().kind==firstFormula+choice);
            g=std::move(fresh);
        }else if(round!=2)button(g,A::Accept);
    }
    auto& cup=g.profile.tournament;
    REQUIRE_GAME(maxSpeed>80&&bestPlace==1&&!cup.pending()&&cup.bestFinish>0);
    const auto previous=cup;
    const auto best=previous.bestLap;
    std::printf("Finished %s. P%d, %d points, best lap %.2f, top speed %.1f km/h.\n",
                formulas[choice].name,int(std::find(cup.order.begin(),cup.order.end(),0)-cup.order.begin())+1,
                cup.points[0],best,maxSpeed*3.6f);
    click(g,hud,0);REQUIRE_GAME(g.page==P::Formula&&g.selected==choice);
    button(g,A::Back);button(g,A::Back);
    REQUIRE_GAME(g.page==P::Pause);
    button(g,A::Back);REQUIRE_GAME(g.live()&&g.showNora()&&!g.gp.active());
    REQUIRE_GAME(g.profile.tournament.points==previous.points&&int(g.cars.size())==streetCount);
}

void saves(DriveGame& g){
    const auto complete=g.profile;
    REQUIRE_GAME(complete.tournament.titles>0&&complete.tournament.bestFinish==1);
    Profile check;
    auto reject=[&](auto change){
        auto bad=complete;
        change(bad.tournament);
        REQUIRE_GAME(!check.decode(bad.encode()));
    };
    reject([](auto& t){t.order[0]=t.order[1];});
    reject([](auto& t){t.points[1]+=1;});
    reject([](auto& t){t.choice=3;});
    reject([](auto& t){t.round=4;});
    reject([](auto& t){t.bestLap=std::nanf("");});
    reject([](auto& t){t.bestFinish=0;});
    auto bytes=complete.encode();
    bytes[188]^=16;REQUIRE_GAME(!check.decode(bytes));
    for(size_t n=0;n<bytes.size();++n)REQUIRE_GAME(!check.decode(Bytes(bytes.begin(),bytes.begin()+n)));
    Tournament tie;
    tie.order={4,1,5,0,2,7,6,3};tie.points={16,15,10,10,16,15,10,10};
    const Grid sorted{4,0,1,5,2,7,6,3};
    REQUIRE_GAME(tie.standings()==sorted);
    g.startGrandPrix(1);
    REQUIRE_GAME(g.profile.tournament.titles==complete.tournament.titles&&g.profile.tournament.bestLap==complete.tournament.bestLap);
    REQUIRE_GAME(g.profile.tournament.points==Grid{}&&g.profile.tournament.pending());
    g.startJob(0);REQUIRE_GAME(!g.gp.active()&&g.job.active());
    g.startGrandPrix();g.startRace(0);
    REQUIRE_GAME(!g.gp.active()&&g.race.active()&&g.drivingNow()&&!g.car().singleSeater());
    std::puts("Progress, replay, standings tiebreaker, checkpoint recovery and corrupt saves passed.");
}

void traffic(DriveGame& g){
    g.startGrandPrix(0);
    // Leave the player stationary while the whole field passes and finishes.
    for(int i=0;i<780;++i)g.tick(.2f,{});
    REQUIRE_GAME(g.live()&&g.gp.rank()==gridSize&&g.gp.field[0].laps==0);
    for(int i=1;i<gridSize;++i)REQUIRE_GAME(g.gp.cleared(i)&&!g.visible(g.gridIndex(i)));
    Input in;in.forward=1;
    for(int i=0;i<850&&g.live();++i)g.tick(.2f,in);
    REQUIRE_GAME(g.page==P::Standings&&g.gp.rank()==gridSize&&g.profile.tournament.points[0]==1);
    std::puts("Rivals can lap a stationary player. The last-place driver can still finish and continue.");
}
void manualLap(DriveGame& g){
    g.startGrandPrix(1);
    if(g.profile.tournament.assist)button(g,A::Use);
    // Steer into the left edge of the grid, then drive a full lap using
    // discrete throttle, brake and steering inputs at varying frame rates.
    bool contact=false,left=false,right=false,braked=false;
    for(int frame=0;frame<12000&&g.live();++frame){
        const auto& player=g.gp.field[0];
        const float v=g.car().speed;
        const auto curve=marinaPoint(player.metres+v*.12f);
        Input in;
        in.forward=v>curve.pace?-1.f:1.f;
        const float aim=curve.bend*v*v*.20f-player.offset*1.4f-player.lateral;
        in.steer=!contact||aim<-.6f?-1.f:aim>.6f?1.f:0.f;
        g.tick(frame%3==0?1.f/30:1.f/60,in);
        g.sounds.clear();
        contact|=g.motor.scrape>.1f;
        braked|=in.forward<0&&g.motor.braking>.5f;
        left|=in.steer<0;
        right|=in.steer>0;
        REQUIRE_GAME(!g.profile.tournament.assist&&g.camera.eye.finite()&&g.center().finite());
        REQUIRE_GAME(player.offset>=1.11f-marinaPoint(player.metres).left&&
                     player.offset<=marinaPoint(player.metres).right-1.11f);
    }
    REQUIRE_GAME(contact&&left&&right&&braked&&g.page==P::Standings);
    REQUIRE_GAME(g.gp.field[0].laps==1&&g.gp.field[0].finishTime>80);
    REQUIRE_GAME(g.profile.tournament.valid()&&g.profile.tournament.round==1);
    std::puts("Unassisted lap with wall contact, discrete steering, manual braking and mixed frame rates passed.");
}
}
int main(){
    const auto map=file("Islands");
    DriveGame g;Hud hud;
    REQUIRE_GAME(g.load(map)&&hud.load(Reader(file("Type"))));
    survey(g.world);
    menus(g,hud);
    controls(g,hud);
    for(int i=0;i<3;++i)compete(g,hud,i,map);
    saves(g);
    traffic(g);
    manualLap(g);
}

