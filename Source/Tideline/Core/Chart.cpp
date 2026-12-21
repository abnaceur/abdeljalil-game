#include "Ink.h"
#include "Boulevard.h"
#include "Maryah.h"

namespace td {
using namespace style;

struct MapSpace {
    V origin,center,forward,right;
    float factor;
    MapSpace(V c,float side,V p,float span,float angle)
        :origin(c),center(p),forward(dir(angle)),right(forward.right()),factor(side/span){}
    V point(V p) const {
        const V a=p-center;return origin+V(a.dot(right),-a.dot(forward))*factor;
    }
    V sample(V offset) const {
        return center+(right*offset.x-forward*offset.y)/factor;
    }
    bool clip(V& a,V& b,float limit,bool round) const {
        const V p=a-origin,d=b-a;
        float lo=0,hi=1;
        if(round){
            const float projection=p.dot(d),len=d.len2();
            const float disc=sq(projection)-len*(p.len2()-sq(limit));
            if(disc<=0||len<.0001f)return false;
            const float root=std::sqrt(disc);
            lo=std::max(lo,(-projection-root)/len);
            hi=std::min(hi,(-projection+root)/len);
        }else{
            auto axis=[&](float pos,float delta){
                if(std::abs(delta)<.0001f)return std::abs(pos)<limit;
                float u=(-limit-pos)/delta,v=(limit-pos)/delta;
                lo=std::max(lo,std::min(u,v));
                hi=std::min(hi,std::max(u,v));
                return lo<hi;
            };
            if(!axis(p.x,d.x)||!axis(p.y,d.y))return false;
        }
        if(lo>=hi)return false;
        b=a+d*hi;a+=d*lo;
        return true;
    }
};
void Hud::routeLine(int event,V origin,float size,V center,float span,float angle,bool round){
    const bool courier=event>=int(events.size());
    const auto& t=courier?game->runs[event-events.size()]:game->world.tracks[events[event].track];
    const float total=courier?t.length():game->eventLength(event);
    const float progress=courier?game->job.progress:game->race.progress;
    pathLine(t,total,progress,origin,size,center,span,angle,round);
}
void Hud::pathLine(const Route& t,float total,float progress,V origin,float size,V center,float span,float angle,bool round){
    const MapSpace map(origin,size,center,span,angle);
    const float start=round?std::max(0.f,progress-span*.56f):0.f;
    const float end=round?std::min(total,progress+span*.83f):total;
    const int count=std::clamp(int((end-start)*map.factor/3.2f),20,850);
    const auto within=[&](V p,float pad){
        const V d=p-origin;
        return round?d.len2()<sq(size*.5f-pad):
                     std::max(std::abs(d.x),std::abs(d.y))<size*.5f-pad;
    };
    V prev=map.point(t.at(start));
    for(int i=1;i<=count;++i){
        float s=mix(start,end,float(i)/count);
        const V q=map.point(t.at(s));
        V a=prev,b=q;
        if(map.clip(a,b,size*.5f-3,round)){
            const unsigned col=(round&&s<progress)?0x90ffffff:gold;
            line(a+(a-b).unit()*.26f,b+(b-a).unit()*.26f,round?4:5,col);
        }
        prev=q;
    }
    if(!round){
        V a=map.point(t.at(0)),b=map.point(t.at(total));
        if(within(b,10)){circle(b,10,ink);circle(b,7,paper);}
        if(within(a,11)){circle(a,11,ink);circle(a,7,mint);}
    }
}
void Hud::chart(float x,float y,float size,V center,float span,float angle,bool round,bool detail) {
    const V origin{x,y};
    const float radius=size*.5f;
    const MapSpace map(origin,size,center,span,angle);
    const bool west=center.x-radius/map.factor>=chartOrigin.x-.01f&&center.x+radius/map.factor<=chartOrigin.x+chartSpan+.01f&&
                    center.y-radius/map.factor>=chartOrigin.y-.01f&&center.y+radius/map.factor<=chartOrigin.y+chartSpan+.01f;
    const V source=west?chartOrigin:regionOrigin;
    texture=west?1:2;
    auto vertex=[&](V offset){
        V point=map.sample(offset);
        return Vertex2{x+offset.x,y+offset.y,(point.x-source.x)/(west?chartSpan:regionWidth),
                       (point.y-source.y)/(west?chartSpan:regionHeight),round?0xf0ffffffu:0xffffffffu};
    };
    if(round){
        auto mid=vertex({}),p=vertex({radius,0});
        for(int i=1;i<=72;++i){
            const auto v=vertex(dir(tau*i/72)*radius);
            tri(mid,p,v);p=v;
        }
    }else {
        // A square view of the entire region extends beyond the atlas.
        // Keep the margins as water instead of stretching the outer islands.
        const float left=std::max(-radius,(regionOrigin.x-center.x)*map.factor);
        const float top=std::max(-radius,(regionOrigin.y-center.y)*map.factor);
        const float right=std::min(radius,(regionOrigin.x+regionWidth-center.x)*map.factor);
        const float bottom=std::min(radius,(regionOrigin.y+regionHeight-center.y)*map.factor);
        if(left>-radius||top>-radius||right<radius||bottom<radius){
            texture=0;
            box(x-radius,y-radius,size,size,0xff163447);
            texture=west?1:2;
        }
        auto a=vertex({left,top}),b=vertex({right,top}),c=vertex({right,bottom}),d=vertex({left,bottom});
        tri(a,b,c);tri(a,c,d);
    }
    texture=0;
    if(!detail){
        routeLine(game->selected+(game->page==Page::Jobs?int(events.size()):0),origin,size,center,span,angle,false);
        return;
    }
    const bool teleport=!round&&game->page==Page::PinPoint;
    const auto& pin=game->pinpoint;
    if(teleport)area(x-radius,y-radius,size,size,PinPoint::chart);
    if(span<=1050&&(!round||!game->drivingNow())){
        const float pad=span*.5f;
        for(const auto& path:game->world.passages){
            const V a=path.a-center,b=path.b-center;
            if(std::min(a.x,b.x)>pad||std::max(a.x,b.x)<-pad||
               std::min(a.y,b.y)>pad||std::max(a.y,b.y)<-pad)continue;
            if(round&&(std::min(a.z,b.z)>4.5f||std::max(a.z,b.z)<-4.5f))continue;
            V u=map.point(path.a),v=map.point(path.b);
            if(!map.clip(u,v,radius-3,round))continue;
            const V n=(v-u).unit();
            const bool slope=std::abs(a.z-b.z)>.12f*(a-b).xy().length();
            line(u-n*.8f,v+n*.8f,round?3.6f:clamp(2.2f*map.factor,2.f,6.f),
                 slope?0xff87b4b9:0xff547884);
        }
    }
    if(!teleport&&game->job.active())routeLine(int(events.size())+game->job.id,origin,size,center,span,angle,round);
    if(!teleport&&game->race.active())routeLine(game->race.id,origin,size,center,span,angle,round);
    const auto& guide=round?game->gps:game->mapPreview;
    if(!teleport&&!game->assignment()&&!game->flying()&&(!round||game->mapPin>=0)&&guide.active()){
        pathLine(guide.road,guide.road.length(),guide.progress,origin,size,center,span,angle,round);
    }
    if(round&&!game->race.active()){
        for(int i=0;i<int(game->cars.size());++i){
            const auto& c=game->cars[i];
            if(i==game->driving||distance2(c.p,center)>sq(span*.47f)||!game->visible(i))continue;
            const V p=map.point(c.p);
            const V f=dir(c.yaw-angle-pi*.5f)*(span<210?2.8f:1.6f);
            line(p-f,p+f,span<210?3:2,c.path>=0?0xe2f9ffff:0xa9b7c7ce);
        }
    }
    for(int i=round?0:game->mapFirst();i<(round?placeCount:game->mapEnd());++i) {
        if(round&&isRoadStop(i))continue;
        V p=map.point(game->world.point(i));
        if(round&&(distance2(origin,p)>sq(radius-9)||game->race.active()))continue;
        if(!round&&std::max(std::abs(p.x-x),std::abs(p.y-y))>radius-8)continue;
        const bool pinned=game->mapPin==i;
        const bool found=game->profile.visited(i);
        float r=round?4:5;
        circle(p,r+2,ink,12);
        circle(p,r,pinned?gold:found?mint:paper,12);
        if(!found&&!pinned)circle(p,r-1.9f,slate,12);
        if(!round&&(!teleport||!pin.custom))area(p.x-6,p.y-6,12,12,i);
    }
    if(teleport&&pin.custom){
        const V point=map.point(pin.cursor);
        const unsigned color=pin.valid?mint:coral;
        circle(point,9,ink);circle(point,5,color);
        arc(point,15,0,tau,2.5f,color,40);
        for(int i=0;i<4;++i){
            const V axis=dir(i*pi*.5f);
            line(point+axis*13,point+axis*23,2.5f,color);
        }
    }else if(!round){
        V p=map.point(game->world.point(game->selected));
        arc(p,12+4*pulse(game->uiTime*3.8f),0,tau,3,gold,32);
        circle(p,6,gold);
        string location=game->mapName(game->selected);
        float tw=width(location,14,strong)+30;
        float left=clamp(p.x-tw*.5f,x-radius+15,x+radius-15-tw);
        float top=p.y-64<y-radius?p.y+27:p.y-64;
        slant(left,top,tw,36,gold,7);
        text(location,left+tw*.5f+3,top+10,14,ink,strong,.5f);
    }else if(game->assignment()||game->mapPin>=0){
        V target=map.point(game->guided()?guide.road.at(guide.progress+span*.42f):game->destination());
        if(distance(origin,target)>radius-9)target=origin+(target-origin).unit()*(radius-9);
        circle(target,8,ink,12);circle(target,6,gold,12);
    }
    const auto p=map.point(game->center());
    if(!round&&std::max(std::abs(p.x-x),std::abs(p.y-y))>radius-19)return;
    const V f=dir(game->heading()-angle-pi*.5f),r=f.right();
    const bool covered=!round&&distance2(p,map.point(teleport&&pin.custom?pin.cursor:game->world.point(game->selected)))<225;
    if(!covered){
        for(float scaleArrow:{1.23f,.95f}){
            float m=scaleArrow*(round?1.05f:.93f);
            unsigned c=scaleArrow>1?ink:foam;
            for(float side:{-1.f,1.f})poly(p+f*(14*m),p+(r*(10*side)-f*10)*m,p-f*(5*m),c);
        }
    }
}
void Hud::mapPage(){
    const float x=minX+103,y=h*.5f-239;
    const float end=w-minX-100;
    const float leftWidth=std::min(557.f,end-x-735);
    const int tab=game->mapTab();
    const char* sections[]={"CITY","MINA","GPS 1-13","GPS 14-26","GPS 27-34","SAADIYAT","YAS + AIRPORT","PARKS"};
    const bool teleport=game->page==Page::PinPoint;
    const auto& pin=game->pinpoint;
    const bool custom=teleport&&pin.custom;
    if(teleport){
        const string hint=game->assignment()?(game->gp.active()?"Teleporting leaves this round.":game->race.active()?"Teleporting ends this trial.":"Teleporting ends this job."):
            game->usingPad?"Choose a stop or move the pin with the left stick.":"Select a stop or click on land to arrive on foot.";
        text(hint,x+4,y-36,14,game->assignment()?gold:muted,strong);
    }
    const bool more=game->mapTabs()>5;
    for(int k=0;k<game->mapTabs();++k){
        const float cellWidth=leftWidth/(k<5?std::min(5,game->mapTabs()):game->mapTabs()-5);
        const float left=x+(k%5)*cellWidth,top=y-13+(k>=5?42:0);
        slant(left,top,cellWidth-6,38,k==tab?0xff284c5e:0x76274456,7);
        text(sections[k],left+cellWidth/2,top+12,13,k==tab?mint:muted,strong,.5f,.5f);
        if(k==tab)box(left+6,top+35,cellWidth-13,2,mint);
        area(left,top,cellWidth,40,-12-k);
    }
    const float lineHeight=more?(game->mapEnd()-game->mapFirst()>12?33.f:36.f):39.f;
    for(int i=game->mapFirst();i<game->mapEnd();++i){
        const float yy=y+(more?80:42)+lineHeight*(i-game->mapFirst());
        const bool active=!custom&&i==game->selected;
        unsigned col=active?ink:paper;
        if(active)slant(x,yy,leftWidth,lineHeight-2,gold,8);
        const bool found=game->profile.visited(i);
        if(isRoadStop(i))text(two(i-travelCount+1),x+29,yy+11,13,active?ink:mint,strong,.5f);
        else{
            circle({x+26,yy+18},5,active?ink:found?mint:subdued,14);
            if(!found)circle({x+26,yy+18},3,active?gold:ink,14);
        }
        text(game->mapName(i),x+52,yy+9,17,col,strong);
        const auto target=game->world.point(i);
        string d=distanceText(distance(game->center(),target),game->profile.cfg.units);
        text(game->mapPin==i?"PINNED":d,x+leftWidth-19,yy+13,14,active?ink:muted,strong,1);
        area(x,yy,leftWidth+5,lineHeight,i);
    }
    if(custom){
        text(pin.valid?"READY TO TELEPORT":"CHOOSE CLEAR GROUND",x+6,y+532,14,pin.valid?mint:coral,strong,0,1.f);
        if(pin.valid)text(distanceText(distance(game->center(),pin.landing),game->profile.cfg.units),
                          x+leftWidth-13,y+532,14,paper,strong,1);
    }else text(to_string(game->profile.discovered())+" / "+to_string(landmarkCount)+"  VISITED",x+6,y+532,13,muted,strong,0,1.f);
    if(!teleport&&!game->assignment()){
        const auto& plan=game->mapPreview;
        const string info=plan.active()?"Drive   /   "+distanceText(plan.road.length(),game->profile.cfg.units):
            distanceText(distance(game->center(),game->world.point(game->selected)),game->profile.cfg.units);
        text(info,x+leftWidth-13,y+532,14,mint,strong,1);
    }
    const float cx=(end+x+leftWidth)*.5f+7;
    auto frameView=chartView(game->selected);
    if(!teleport&&!game->assignment()&&game->mapPreview.active()){
        const auto& plan=game->mapPreview;
        V lo=plan.goal,hi=lo;
        auto include=[&](V p){
            lo.x=std::min(lo.x,p.x);lo.y=std::min(lo.y,p.y);
            hi.x=std::max(hi.x,p.x);hi.y=std::max(hi.y,p.y);
        };
        include(plan.origin);
        for(V p:plan.road.pts)include(p);
        const V a=lo-frameView.center,b=hi-frameView.center;
        if(std::max({-a.x,-a.y,b.x,b.y})>frameView.span*.46f)
            frameView={(hi+lo)*.5f,std::max({frameView.span,(hi.x-lo.x)*1.19f,(hi.y-lo.y)*1.19f})};
    }
    const float span=teleport?pin.span:frameView.span;
    chart(cx,y+223,628,teleport?pin.center:frameView.center,span,-pi*.5f,false,true);
    text("N",cx+279,y-56,15,paper,strong,.5f);
    poly({cx+279,y-76},{cx+273,y-62},{cx+285,y-62},gold);
    const int metres=span>24000?5000:span>11000?2000:span>5000?1000:span>2500?500:span>1200?200:span>600?100:span>300?50:span>150?20:10;
    text(metres>=1000?to_string(metres/1000)+" km":to_string(metres)+" m",cx+257,y+504,12,muted,strong,.5f);
    box(cx+257-314*metres/span,y+523,628*metres/span,2,paper);
    if(teleport){
        for(int k=0;k<2;++k){
            const float left=cx-297+49*k;
            box(left,y+478,44,43,0xeb071824);
            box(left+13,y+498,18,3,paper);
            if(k)box(left+20,y+490,3,19,paper);
            area(left,y+478,44,43,k?PinPoint::closer:PinPoint::farther);
        }
        const float zoom=frameView.span/pin.span;
        const string scale=zoom>=1?to_string(int(std::round(zoom)))+"x":"REGION";
        text(scale,cx-184,y+492,14,paper,strong,0,0,true);
    }
}
void Hud::routePreview(const Route& r,float d,float cx,float y){
    V lo=r.at(0),hi=lo;
    for(int i=0;i<=240;++i){
        V p=r.at(d*i/240.f);
        lo.x=std::min(lo.x,p.x);lo.y=std::min(lo.y,p.y);
        hi.x=std::max(hi.x,p.x);hi.y=std::max(hi.y,p.y);
    }
    const float span=std::max(180.f,std::max(hi.x-lo.x,hi.y-lo.y)*1.22f);
    chart(cx,y+126,395,(hi+lo)*.5f,span,-pi*.5f,false,false);
}
void Hud::eventPage(){
    const float x=minX+100,y=h*.5f-240;
    const float end=w-minX-100;
    const float leftWidth=548;
    const int choice=game->selected;
    const bool units=game->profile.cfg.units!=0;
    for(int i=0;i<int(events.size());++i){
        const auto& e=events[i];
        const float yy=y+44*i;
        const bool active=i==choice;
        if(active)slant(x,yy,leftWidth,42,gold,10);
        else box(x+10,yy+43,leftWidth-4,1,0x38a8d5e5);
        unsigned c=active?ink:paper,b=active?slate:muted;
        text(two(i+1),x+20,yy+12,17,active?ink:subdued,display);
        text(e.title,x+64,yy+12,17,c,strong);
        text(e.vehicle>=0?"Drive":"Run",x+269,yy+14,13,b,strong);
        text(distanceText(game->eventLength(i),units),x+389,yy+14,13,b,sans,1);
        const float best=game->profile.records[i];
        text(best?clockText(best):"--:--.--",x+leftWidth-24,yy+13,15,c,strong,1);
        if(best){
            if(active)circle({x+417,yy+21},9,ink);
            circle({x+417,yy+21},6,best<=e.gold?gold:best<=e.silver?paper:coral);
        }
        area(x,yy,leftWidth+10,44,i);
    }
    const auto& e=events[choice];
    const auto& r=game->world.tracks[e.track];
    const float d=game->eventLength(choice);
    const float cx=(x+leftWidth+end)*.5f+18;
    routePreview(r,d,cx,y);
    text(caps(e.area),cx,y+351,21,paper,display,.5f);
    text(e.vehicle<0?"Abdeljalil":models[e.vehicle].name,cx,y+397,16,muted,strong,.5f);
    for(int k=0;k<2;++k){
        float left=cx-220+245*k;
        circle({left,y+475},8,k?paper:gold);
        text(k?"SILVER":"GOLD",left+19,y+468,14,k?paper:gold,strong);
        text(clockText(k?e.silver:e.gold,false),left+106,y+466,18,paper,numbers);
    }
    text("Map data \x7f OpenStreetMap contributors",cx,y+530,10,subdued,sans,.5f);
    text(to_string(game->profile.medals())+" / "+to_string(events.size())+"  MEDALS",end,y-89,14,mint,strong,1,1.6f);
}
void Hud::radar(){
    const V origin={minX+164,h-166};
    const float radius=104;
    const float span=game->drivingNow()?283+std::abs(game->car().speed)*5.6f:144.f;
    const float angle=game->camera.yaw;
    circle(origin,radius+6,0xb9061420,72);
    chart(origin.x,origin.y,radius*2,game->center(),span,angle,true,true);
    arc(origin,radius,0,tau,2,0xc2e9ffff,72);
    const auto n=origin+dir(-pi-6.35f*deg-angle)*(radius-2);
    circle(n,13,ink,24);
    text("N",n.x,n.y-6,12,paper,strong,.5f);
    const auto name=game->mapName(game->currentPlace());
    if(!game->drivingNow()&&!game->showNora()&&!game->fight.active()&&game->toastTime>0&&
       maryah::weight(game->hero.p)>.5f&&maryah::arrival(game->toast)>=0)return;
    text(name,origin.x,h-45,15,paper,strong,.5f,0,true);
}
} // namespace td
