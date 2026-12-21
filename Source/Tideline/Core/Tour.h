#pragma once
#include "DriveGame.h"

namespace td {
// Deterministic scene changes for the Unreal renderer integration test. The
// engine draws each result for several frames before requesting a real PNG.
struct Tour {
    static constexpr const char* scenes[]={
        "title","foot","door","driver","drive","exit","map","run","jump",
        "trial","garage","jobs","pickup","parcel","park","delivery","delivered",
        "waterfront","dusk","night","night-drive","planner","guidance",
        "luxury","barq","electric","saqr","falak-flight","air-view","mangrove","shams","galleria",
        "portrait","greeting","jab","block","kick","midday","sunrise","radio","collision",
        "campus","school-door","lab","auditorium","cafe","market","arts","marsa","terminal",
        "mina-map","campus-gps","waterfront-trials","campus-drive","campus-run",
        "nora-title","pin-point","free-pin","nora-walk","nora-wave","passenger","nora-drive","companion",
        "saadiyat-map","louvre","zayed","nyu","yas-circuit","marina-bridge","marina-hotel","yas-mall",
        "parking-p2","ferrari-world","one-ocean","fountain-avenue","waterworld","airport","airport-car","islands-gps",
        "polar-sky","marina-dusk","yas-night","indoor-map",
        "missions","marina-series","formula-barq","formula-sahil","formula-najm",
        "starting-grid","overtake","race-camera","circuit-map","sprint-results",
        "reverse-grid","final-lap","championship","marina-return"
    };
    int index=-1;
    const char* error=nullptr;
    bool finished() const {return index>=int(std::size(scenes));}
    const char* name() const {return index>=0&&!finished()?scenes[index]:"end";}
    bool advance(DriveGame& g) {
        using A=Action;
        auto wait=[&](int count,Input input={}){
            for(int i=0;i<count;++i){g.tick(1.f/60.f,input);input.buttons=0;}
        };
        auto key=[&](A action){Input in;in.press(action);wait(1,in);};
        auto walkTo=[&](V goal) {
            for(int i=0;i<480&&g.live()&&distance2(goal,g.center())>.6f;++i){
                const float angle=(goal-g.center()).angle()-g.camera.yaw;
                Input in;in.sprint=true;in.forward=std::cos(angle);in.steer=std::sin(angle);
                wait(1,in);
            }
        };
        auto fail=[&](const char* what){error=what;return false;};
        Input gas;gas.forward=1;
        auto compete=[&](int laps){
            Input driving;driving.forward=1;driving.sprint=true;
            for(int i=0;i<3000&&g.live()&&g.gp.field[0].laps<laps;++i)g.tick(.1f,driving);
            return g.gp.field[0].laps==laps;
        };
        switch(++index){
        case 0:wait(82);break;
        case 1:
            key(A::Accept);
            if(!g.live()||g.available<0)return fail("free roam");
            break;
        case 2:key(A::Use);wait(18);break;
        case 3:{
            wait(49);
            if(!g.drivingNow()||g.car().kind!=5)return fail("enter");
            key(A::Photo);
            Input orbit;orbit.dx=wrap(g.heading()+1.65f-g.camera.yaw)/.0027f;
            orbit.dy=(g.camera.pitch+.106f)/.0027f;orbit.zoom=1.98f;
            wait(1,orbit);wait(241);
            break;
        }
        case 4:
            g.resume();key(A::Recenter);key(A::Horn);key(A::Lights);key(A::Radio);
            wait(201,gas);
            if(g.car().speed<15||!g.car().lamps||g.music)return fail("car controls");
            break;
        case 5:{
            Input brake;brake.brake=true;wait(230,brake);
            key(A::Use);wait(64);
            if(g.drivingNow()||!g.hero.grounded)return fail("exit");
            break;
        }
        case 6:key(A::Map);if(g.page!=Page::Map)return fail("map");break;
        case 7:
            key(A::Map);key(A::Events);key(A::Down);key(A::Accept);wait(198);
            gas.sprint=true;wait(42,gas);
            if(g.race.id!=1||g.drivingNow())return fail("running trial");
            break;
        case 8:
            gas.sprint=true;gas.holdJump=true;key(A::Jump);wait(22,gas);
            if(g.hero.grounded)return fail("jump");
            break;
        case 9:
            wait(65);if(!g.hero.grounded)return fail("landing");
            key(A::Events);key(A::Up);key(A::Accept);wait(55);
            wait(448,gas);
            if(g.race.id!=0||!g.drivingNow()||g.race.next==0)return fail("checkpoint");
            break;
        case 10:g.startRoam();key(A::Garage);key(A::Down);wait(32);break;
        case 11:
            key(A::Back);g.profile.cfg.traffic=0;key(A::Jobs);
            if(g.page!=Page::Jobs)return fail("courier board");
            break;
        case 12:key(A::Accept);wait(15);break;
        case 13:
            walkTo(g.job.pickup);walkTo(g.cars[g.dispatchCar()].local(0,1.73f));wait(15);
            if(g.job.stage!=ParcelStage::Transit||g.available!=g.dispatchCar())return fail("collection");
            key(A::Use);wait(65);
            if(!g.drivingNow())return fail("courier car");
            wait(341,gas);
            break;
        case 14:
            for(int i=0;i<1100&&!g.job.parked;++i){
                const float target=std::sqrt(17.f*std::max(0.f,g.remainingRoute()-3.f));
                Input in;in.forward=clamp(.42f*(target-g.car().speed),-1,1);wait(1,in);
            }
            if(!g.job.parked)return fail("parking");
            break;
        case 15:key(A::Use);wait(59);break;
        case 16:
            walkTo(g.job.drop);
            if(g.page!=Page::Delivered||g.profile.completedJobs()!=1)return fail("delivery");
            break;
        case 17:g.profile.cfg.traffic=1;g.startRoam(1);wait(91);break;
        case 18:case 19:g.profile.cfg.light=index-17;g.startRoam(6);wait(184);break;
        case 20:
            g.startRoam();key(A::Use);wait(68);wait(151,gas);
            if(!g.drivingNow())return fail("night driving");
            break;
        case 21:
            key(A::Map);key(A::Right);key(A::Right);
            for(int i=0;i<8;++i)key(A::Down);
            if(!g.mapPreview.active()||g.selected!=travelCount+8)return fail("GPS preview");
            break;
        case 22:
            key(A::Accept);wait(10,gas);
            if(!g.guided())return fail("routing");
            break;
        case 23:case 24:case 25:case 26:{
            const int kind=index==26?13:index-15;
            if(index==23){g.profile.cfg.traffic=0;g.profile.cfg.light=0;g.startRoam();key(A::Garage);}
            for(size_t n=0;n<models.size()&&g.selected!=kind;++n)key(A::Down);
            if(g.page!=Page::Garage||g.selected!=kind)return fail("collection");
            wait(index==26?176:26);
            break;
        }
        case 27:{
            g.profile.garage|=1u<<12;
            key(A::Up);key(A::Accept);
            if(!g.drivingNow()||g.car().kind!=12)return fail("flight selection");
            key(A::Flight);wait(160);
            if(!g.flying()||g.car().deploy<.95f)return fail("lift fans");
            gas.sprint=true;wait(199,gas);
            if(g.center().z<55)return fail("climb");
            break;
        }
        case 28:{
            g.profile.cfg.light=1;
            gas.steer=.24f;wait(21,gas);
            const auto& c=g.car();
            V p=c.local(-6,4.69f,1.83f),d=c.p+up(.8f)-p;
            key(A::Photo);g.pageTime=5;
            g.camera={p,d.angle(),std::atan2(d.z,d.xy().length()),33};
            break;
        }
        case 29:case 30:case 31:{
            const int door=index==31?5:index-29;
            const auto& e=g.world.entrances[door];
            g.profile.cfg.light=index==30?2:0;
            g.startRoam(index==29?8:index==30?7:3);
            gas.sprint=true;
            for(int i=0;i<200&&e.local(g.hero.p).x>-.95f;++i)wait(1,gas);
            wait(10);
            if(g.insideLobby()<.8f||g.doors[door].open<.99f)return fail("automatic doors");
            key(A::Photo);g.pageTime=5;
            V p=e.position(7.45f,.92f,1.93f),d=e.position(-2.1f,0,2.07f)-p;
            g.camera={p,d.angle(),std::atan2(d.z,d.xy().length()),46};
            break;
        }
        case 32:case 33:case 34:case 35:case 36:{
            g.profile.cfg.light=0;g.profile.cfg.traffic=1;g.startRoam();
            if(g.people.empty())return fail("no residents");
            const V forward=dir(g.hero.yaw);
            auto friendPose=g.people.front();
            friendPose.style=231578;friendPose.size=1;friendPose.pace=0;
            friendPose.p=g.hero.p+forward*(index<=33?1.84f:1.02f);
            friendPose.floorZ=friendPose.p.z=g.world.floor(friendPose.p+up(.32f));
            friendPose.greet=2.7f;friendPose.yaw=wrap(g.hero.yaw+pi);
            g.people.assign(1,friendPose);g.toastTime=0;
            if(index==32)wait(7);
            if(index==33){key(A::Wave);wait(62);}
            if(index==34){key(A::Strike);wait(9);}
            if(index==35){key(A::Strike);wait(33);Input block;block.focus=true;wait(51,block);}
            if(index==36){key(A::Kick);wait(21);}
            if(index>=34&&g.people[0].balance>=1)return fail("no contact");
            key(A::Photo);g.pageTime=5;
            V target=(g.people[0].p+g.hero.p)*.5f+up(1.08f);
            V p=target-forward.right()*3.76f+forward*.83f+up(.13f);
            if(index==32){
                target=g.hero.p+up(1.56f);
                p=target+dir(g.hero.yaw+.45f)*1.36f+up(.058f);
            }
            const V d=target-p;
            g.camera={p,d.angle(),std::atan2(d.z,d.xy().length()),index==32?31.f:36.f};
            break;
        }
        case 37:case 38:{
            g.profile.cfg.light=index==37?0:2;g.startRoam(6);key(A::Time);wait(184);
            if(g.profile.cfg.light!=(index==37?4:3))return fail("sun controls");
            break;
        }
        case 39:{
            g.profile.cfg.light=0;g.profile.cfg.music=4;g.startRoam();key(A::Use);wait(81);
            key(A::Next);wait(78,gas);
            if(!g.drivingNow()||g.radio.banner<=0)return fail("radio");
            break;
        }
        case 40:{
            g.startRoam();key(A::Use);wait(62);
            if(!g.drivingNow())return fail("car contact setup");
            auto& other=g.cars[0];other={};other.kind=1;
            auto& player=g.car();
            other.p=player.local(player.spec().halfLength()+other.spec().halfWidth+.24f,.89f);
            other.p.z=g.world.floor(other.p+up(.4f));other.yaw=wrap(player.yaw+pi*.5f);
            player.speed=17;wait(9);
            if(g.motor.impact<=0||other.loose<=0)return fail("car impulse");
            key(A::Photo);g.pageTime=5;
            V p=player.local(-3.f,-7.2f,2.57f),d=(player.p+other.p)*.5f+up(.78f)-p;
            g.camera={p,d.angle(),std::atan2(d.z,d.xy().length()),41.f};
            break;
        }
        case 41:
            g.profile.cfg.light=0;g.profile.cfg.traffic=1;g.startRoam(13);wait(48);
            break;
        case 42:{
            const auto& entry=g.world.entrances[7];
            gas.sprint=true;
            for(int i=0;i<200&&entry.local(g.hero.p).x>-.95f;++i)wait(1,gas);
            wait(10);
            if(g.insideLobby()<.8f||g.doors[7].open<.99f)return fail("42 entrance");
            break;
        }
        case 43:case 44:case 45:case 46:case 47:case 48:case 49:{
            constexpr int stops[]={14,18,19,15,17,12,16};
            const int stop=stops[index-43];
            Input input;input.travel=stop;wait(1,input);wait(50);
            if(g.profile.lastPlace!=stop||!g.live())return fail("Waterfront travel");
            break;
        }
        case 50:
            key(A::Map);
            if(g.page!=Page::Map||g.mapTab()!=1)return fail("Mina map");
            break;
        case 51:
            key(A::Back);g.startRoam();key(A::Map);
            for(int tab=0;tab<4;++tab)key(A::Left);
            if(!g.mapPreview.active()||g.selected!=travelCount+26)return fail("42 GPS");
            break;
        case 52:
            key(A::Back);key(A::Events);
            for(int i=0;i<7;++i)key(A::Down);
            if(g.page!=Page::Events||g.selected!=7)return fail("Waterfront trials");
            break;
        case 53:
            key(A::Accept);wait(205);wait(63,gas);
            if(!g.drivingNow()||g.race.id!=7||g.car().speed<2)return fail("Campus Express");
            break;
        case 54:
            key(A::Events);key(A::Down);key(A::Down);key(A::Accept);
            wait(205);wait(22,gas);
            if(g.drivingNow()||g.race.id!=9)return fail("Through 42");
            break;
        case 55:
            g.startRoam();key(A::Pause);g.selected=11;key(A::Accept);
            g.selected=7;key(A::Accept);wait(62);
            if(g.page!=Page::Title||!g.showNora())return fail("Show companion");
            break;
        case 56:
            key(A::Up);key(A::Accept);key(A::Right);key(A::Down);
            if(g.page!=Page::PinPoint||g.selected!=13)return fail("Pin Point list");
            break;
        case 57:{
            key(A::Use);Input zoom;zoom.zoom=1;wait(4,zoom);
            if(!g.pinpoint.valid||g.pinpoint.span!=chartSpan/16)return fail("Free pin");
            break;
        }
        case 58:
            key(A::Use);key(A::Accept);
            if(!g.live()||g.currentPlace()!=13||!g.showNora())return fail("Teleport");
            g.startRoam(1);wait(94,gas);
            if(g.nora.actor.motion!=Motion::Walk)return fail("Walking together");
            break;
        case 59:{
            g.startRoam(1);key(A::Wave);wait(66);
            if(g.nora.actor.motion!=Motion::Wave)return fail("Companion greeting");
            key(A::Photo);g.pageTime=5;
            const V target=(g.hero.p+g.nora.actor.p)*.5f+up(.99f);
            const V eye=target+dir(g.hero.yaw+.32f)*3.58f+up(.27f),d=target-eye;
            g.camera={eye,d.angle(),std::atan2(d.z,d.xy().length()),36.f};
            break;
        }
        case 60:{
            g.startRoam();key(A::Use);wait(210);
            if(!g.drivingNow()||!g.nora.seated)return fail("Companion boarding");
            key(A::Photo);g.pageTime=5;
            const V eye=g.car().local(2.62f,1.21f,1.23f),d=g.car().local(0,0,.89f)-eye;
            g.camera={eye,d.angle(),std::atan2(d.z,d.xy().length()),21.f};
            break;
        }
        case 61:
            key(A::Back);wait(72,gas);
            if(!g.nora.seated||g.car().speed<5.f)return fail("Nora passenger");
            break;
        case 62:
            key(A::Pause);g.selected=7;
            if(!g.showNora()||g.page!=Page::Pause)return fail("Passenger menu");
            break;
        case 63:
            g.profile.cfg.light=0;
            g.setCompanion(true);g.startRoam();key(A::Pause);g.selected=6;key(A::Accept);
            for(int tab=0;tab<3;++tab)key(A::Left);
            if(g.page!=Page::PinPoint||g.selected!=districtStart)return fail("Saadiyat map");
            break;
        case 64:case 65:case 66:case 67:case 68:case 69:case 70:
        case 71:case 72:case 73:case 74:case 75:case 76:{
            constexpr int stops[]={54,57,63,66,68,70,73,75,78,81,85,89,77};
            const int stop=stops[index-64];
            if(index!=64)g.menu(Page::PinPoint,stop);
            key(A::Accept);wait(72);
            if(!g.live()||!g.hero.grounded||!g.showNora()||g.currentPlace()!=stop||
               distance(g.hero.p,g.nora.actor.p)>3.f)return fail("Island arrival");
            break;
        }
        case 77:
            key(A::Use);wait(222);
            if(!g.drivingNow()||!g.nora.seated)return fail("Airport passenger");
            break;
        case 78:
            g.menu(Page::Map,5);
            if(!g.mapPreview.active()||g.mapPreview.road.length()<29000)return fail("Airport to Waterfront GPS");
            break;
        case 79:{
            // GP04's SWArmillary camera faces the Aurora material. Check it
            // on the packaged GPU as well as during shader compilation.
            g.startRoam(81);key(A::Photo);g.pageTime=5;
            const V eye(23430.466f,-926.714f,11.825f),d=V(23444.423f,-936.569f,15.971f)-eye;
            g.camera={eye,d.angle(),std::atan2(d.z,d.xy().length()),95.f};
            break;
        }
        case 80:case 81:
            g.profile.cfg.light=index==80?1:2;g.startRoam(index==80?68:70);wait(120);
            break;
        case 82:{
            g.profile.cfg.light=0;g.startRoam(81);g.menu(Page::PinPoint,81);
            key(A::Use);Input zoom;zoom.zoom=1;wait(4,zoom);
            if(!g.pinpoint.custom||g.pinpoint.span!=180)return fail("Indoor chart");
            break;
        }
        case 83:
            g.setCompanion(true);g.startRoam(circuitPlace);key(A::Pause);
            g.selected=11;key(A::Accept);wait(60);
            for(int i=0;i<8;++i)key(A::Down);
            if(g.page!=Page::Title||g.selected!=8)return fail("Missions row");
            break;
        case 84:
            key(A::Accept);wait(41);
            if(g.page!=Page::Missions||g.showNora())return fail("Marina Circuit Tournament");
            break;
        case 85:case 86:case 87:
            key(index==85?A::Accept:A::Down);wait(45);
            if(g.page!=Page::Formula||g.selected!=index-85||g.gridCar(0).kind!=firstFormula+g.selected)
                return fail("Formula selection");
            break;
        case 88:
            g.cameraMode=0;key(A::Up);key(A::Accept);wait(176,gas);
            if(!g.gp.active()||!g.drivingNow()||g.gp.rank()!=5||g.car().speed||g.showNora())return fail("starting grid");
            break;
        case 89:
            gas.sprint=true;wait(324,gas);
            if(g.car().speed<35||g.gp.rank()>=5)return fail("first pass");
            break;
        case 90:
            key(A::Camera);key(A::Camera);wait(190,gas);
            if(g.cameraMode!=2||!g.live())return fail("Formula camera");
            break;
        case 91:
            key(A::Camera);wait(78,gas);key(A::Map);
            if(!g.gp.fullMap)return fail("circuit map");
            break;
        case 92:
            key(A::Map);
            if(!compete(1)||g.page!=Page::Standings||g.profile.tournament.round!=1)return fail("sprint classification");
            break;
        case 93:
            key(A::Accept);wait(59,gas);
            if(g.gp.round!=1||g.gp.order.front()!=g.profile.tournament.order.back())return fail("reverse grid");
            break;
        case 94:
            if(!compete(1)||g.page!=Page::Standings)return fail("round two");
            key(A::Accept);
            if(g.gp.laps!=2||!compete(1)||!g.live())return fail("final lap");
            wait(38,gas);
            break;
        case 95:
            if(!compete(2)||g.page!=Page::Standings||g.profile.tournament.pending()||!g.profile.tournament.valid())
                return fail("championship");
            break;
        case 96:
            key(A::Down);key(A::Accept);wait(59);
            if(!g.live()||g.assignment()||!g.showNora()||g.drivingNow())return fail("free roam after racing");
            break;
        default:return false;
        }
        if(!g.camera.eye.finite()||!g.center().finite())return fail("invalid position");
        return true;
    }
};
}
