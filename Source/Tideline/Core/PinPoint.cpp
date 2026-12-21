#include "DriveGame.h"

namespace td {
bool DriveGame::landingSpot(V point,V& spot,bool custom) const {
    if(!point.finite())return false;
    if(custom){
        point.z=world.floor({point.x,point.y,32},true);
        if(point.z<.15f)return false;
    }
    // Search outward only if the requested ground is occupied. Never move
    // between a bridge and a path below it while finding space for the player.
    for(int i=0;i<(custom?72:150);++i){
        V p=point+dir(i*2.399963f)*(i==0?0.f:.39f*std::sqrt(float(i))+.025f*i);
        p.z=world.floor(p+up(.34f),custom);
        if(p.z<.15f||std::abs(p.z-point.z)>.48f||world.obstacle(p,.36f,1.95f,.33f))continue;
        bool panel=false;
        for(const auto& entry:world.entrances){
            if(distance2(entry.p,p)>sq(5))continue;
            const V q=entry.local(p);
            if(std::abs(q.x)<.44f&&std::abs(q.y)<entry.halfWidth+.36f){panel=true;break;}
        }
        if(panel||hitCars(p,.36f,1.95f,-1,true))continue;
        // Exclude narrow ledges, canopies and the outer edge of the quay.
        if(custom){
            bool supported=true;
            for(V offset:{V(.33f,0),V(-.33f,0),V(0,.33f),V(0,-.33f)})
                if(std::abs(world.floor(p+offset+up(.34f),true)-p.z)>.4f){supported=false;break;}
            if(!supported)continue;
        }
        spot=p;
        return true;
    }
    return false;
}

void DriveGame::aimPin(V point){
    auto& pin=pinpoint;
    pin.custom=true;
    pin.cursor={clamp(point.x,regionOrigin.x,regionOrigin.x+regionWidth),
                clamp(point.y,regionOrigin.y,regionOrigin.y+regionHeight)};
    pin.valid=landingSpot(pin.cursor,pin.landing,true);
}

void DriveGame::teleport(){
    if(!pinpoint.custom&&isLandmark(selected)){
        warp(selected);
        if(!live()){sound(Sfx::Cancel);return;}
    }else{
        V p;
        const bool custom=pinpoint.custom;
        if((custom&&!pinpoint.valid)||!landingSpot(custom?pinpoint.cursor:world.point(selected),p,custom)){
            pinpoint.valid=false;
            sound(Sfx::Cancel);
            return;
        }
        float yaw=heading();
        if(!custom){
            const auto& arrival=world.roads[world.stops[selected-travelCount].arrivals.front()];
            if(!arrival.incoming.empty())yaw=(arrival.p-world.roads[arrival.incoming.front()].p).angle();
        }
        arrive({p,yaw},-1,custom?"Pin Point   /   "+mapName(nearestPlace(p)):mapName(selected));
    }
    sound(Sfx::Confirm);
}

bool DriveGame::pinPointInput(float dt,const Input& in,int hover){
    auto& pin=pinpoint;
    const bool click=in.pressed(Action::Click);
    const bool wheel=in.pressed(Action::Prev)||in.pressed(Action::Next);
    // A destination marker sits above the map for clicks. Scrolling over
    // that same marker should still zoom towards the pointer.
    const bool onChart=hover==PinPoint::chart||(wheel&&hover>=0&&
        std::any_of(targets.begin(),targets.end(),[&](const auto& area){
            return area.row==PinPoint::chart&&area.includes(in.cursorX,in.cursorY);
        }));
    if(in.pressed(Action::Use)||(click&&hover==PinPoint::aim)){
        if(pin.custom)pin.focus(selected);
        else aimPin(world.point(selected));
        sound(Sfx::Select,.57f);
        return true;
    }
    if(onChart&&(in.mouseMoved||click||wheel)){
        // The chart is north up. Hit areas and pointer positions are both
        // viewport fractions, including when letterboxed or on ultrawide.
        for(const auto& area:targets)if(area.row==PinPoint::chart){
            const V target=pin.center+V((in.cursorX-area.left)/(area.right-area.left)-.5f,
                                        (in.cursorY-area.top)/(area.bottom-area.top)-.5f)*pin.span;
            aimPin(target);
            if(target.y<regionOrigin.y||target.y>regionOrigin.y+regionHeight){
                if(!wheel)pin.cursor=target;
                pin.valid=false;
                if(click)sound(Sfx::Cancel);
                if(!wheel)return true;
            }
            break;
        }
        if(click){teleport();return true;}
    }
    if(!onChart&&(in.mouseMoved||click)&&hover>=0)pin.focus(hover);
    const int zoomStep=int(in.zoom>0||in.pressed(Action::Prev)||(click&&hover==PinPoint::closer))-
                       int(in.zoom<0||in.pressed(Action::Next)||(click&&hover==PinPoint::farther));
    if(zoomStep&&(in.zoom!=0||pin.custom||onChart||hover==PinPoint::closer||hover==PinPoint::farther)){
        if(!pin.custom)aimPin(world.point(selected));
        const float span=clamp(pin.span*(zoomStep>0?.5f:2.f),96,regionWidth);
        pin.center=onChart?pin.cursor+(pin.center-pin.cursor)*(span/pin.span):pin.cursor;
        pin.span=span;
    }else if(pin.custom){
        const float x=float(in.pressed(Action::Right))-float(in.pressed(Action::Left));
        const float y=float(in.pressed(Action::Down))-float(in.pressed(Action::Up));
        const V axis{in.steer?in.steer:x,in.forward?-in.forward:y};
        if(axis.len2()>.0001f){
            const V offset=axis/std::max(1.f,axis.length())*(pin.span*dt*(in.sprint?.0625f:.43f));
            aimPin(pin.cursor+offset);
            const auto d=pin.cursor-pin.center;
            const float r=pin.span*.38f;
            pin.center=pin.cursor-V(clamp(d.x,-r,r),clamp(d.y,-r,r));
        }
        if(in.pressed(Action::Accept)||(click&&hover==-5))teleport();
    }else return false;
    if(click&&hover<=-12&&hover>-12-mapTabs()){pin.focus(selected);return false;}
    const float r=pin.span*.5f;
    pin.center.x=clamp(pin.center.x,regionOrigin.x+r,regionOrigin.x+regionWidth-r);
    pin.center.y=pin.span>=regionHeight?regionOrigin.y+regionHeight*.5f:
                 clamp(pin.center.y,regionOrigin.y+r,regionOrigin.y+regionHeight-r);
    return true;
}
}
