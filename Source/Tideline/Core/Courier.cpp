#include "DriveGame.h"

namespace td {
int Profile::completedJobs() const {
    return int(std::count_if(deliveries.begin(),deliveries.end(),[](float t){return t>0;}));
}
int DriveGame::suggestedJob() const {
    for(int i=0;i<int(jobs.size());++i)if(!profile.deliveries[i])return i;
    return 0;
}
void DriveGame::prepareJobs(){
    for(size_t i=0;i<jobs.size();++i){
        const auto& task=jobs[i];
        const auto& path=world.tracks[task.track];
        auto& run=runs[i];
        run={};run.drive=true;run.add(path.at(task.start));
        for(size_t k=0;k<path.pts.size();++k)
            if(path.metres[k]>task.start&&path.metres[k]<task.end)run.add(path.pts[k]);
        run.add(path.at(task.end));
    }
}
void DriveGame::startJob(int index){
    if(index<0||index>=int(jobs.size()))return;
    job={};job.id=index;race={};gp={};mapPin=-1;driving=-1;
    cars=savedCars;
    const auto& task=job.info();
    const auto& path=world.tracks[task.track];
    const Pose bay=path.along(task.start);
    auto point=[this,&path](float d,float offset){
        const auto p=path.along(d);
        V spot=p.p+dir(p.yaw).right()*offset;
        spot.z=world.floor(spot+up(.41f));
        if(spot.z<.2f||std::abs(spot.z-p.p.z)>.39f||world.obstacle(spot,.48f,1.94f,.33f))return p.p;
        return spot;
    };
    job.park=path.at(task.end);
    // The width of each boulevard varies. These lateral offsets place the
    // boxes on the corresponding pavement, clear of lane centres and trees.
    constexpr float collection[]={7.75f,10.8f,6.95f,8.65f,11.7f};
    constexpr float delivery[]={8.55f,6.7f,8.7f,8.3f,7.8f};
    job.drop=point(task.end+17.f,delivery[index]);
    job.pickup=point(task.start-7.f,collection[index]);
    hero={};hero.p=point(task.start-13.f,collection[index]+1.9f);
    hero.yaw=wrap((bay.p-hero.p).angle()-.09f);
    // Keep the collection spot and the handover clear while retaining city traffic.
    for(int i=0;i<int(cars.size());++i){
        if(i==loaner)continue;
        auto& c=cars[i];
        if(distance2(c.p,job.pickup)<sq(17.f)||distance2(c.p,job.drop)<sq(23.f)||distance2(c.p,job.park)<sq(11.f)){
            if(c.path>=0){
                const auto& lane=world.tracks[c.path];
                c.travel=std::fmod(c.travel+39.f,lane.length());
                Pose q=lane.along(c.travel);c.p=q.p;c.yaw=q.yaw;
            }else c.p.z=-120;
        }
    }
    Car& ready=cars[loaner];ready={};ready.p=bay.p;ready.yaw=bay.yaw;ready.kind=task.vehicle;
    ready.lamps=profile.cfg.light==2;settle(ready);
    toastTime=0;freeTime=0;carTime=0;
    showPage(Page::World);resetMotion();setView();sound(Sfx::Confirm,.85f);
}
bool DriveGame::inParkingZone() const {
    if(!job.active())return false;
    const auto& route=runs[job.id];
    const V offset=center()-job.park,f=dir(route.along(route.length()).yaw);
    return sq(offset.dot(f)/10.f)+sq(offset.dot(f.right())/4.75f)<1&&std::abs(offset.z)<1.8f;
}
void DriveGame::updateJob(float dt){
    job.seconds+=dt;
    if(job.stage==ParcelStage::Pickup){
        if(hero.grounded&&distance2(hero.p,job.pickup)<sq(1.65f)){
            job.stage=ParcelStage::Transit;
            sound(Sfx::Discover);toastTime=0;
        }
        return;
    }
    if(drivingNow()&&!leaving){
        job.vehicle=driving;
        job.stage=ParcelStage::Transit;
        job.routeTimer-=dt;
        const auto& run=runs[job.id];
        if(job.routeTimer<=0){
            job.routeTimer=.048f;
            job.progress=run.nearest(center(),0,run.length(),&job.error);
        }
        job.parked=inParkingZone()&&std::abs(car().speed)<=2.1f&&!motor.airborne;
    }
    if(!drivingNow()&&job.parked&&job.stage==ParcelStage::Transit){
        job.stage=ParcelStage::OnFoot;
        job.parked=false;
        sound(Sfx::Gate);toastTime=0;
    }
    if(job.stage!=ParcelStage::OnFoot||drivingNow()||interaction()||!hero.grounded||distance2(hero.p,job.drop)>sq(1.85f))return;
    auto& best=profile.deliveries[job.id];
    job.record=best==0||job.seconds<best;
    if(job.record)best=job.seconds;
    if(job.clean)profile.clean|=1u<<job.id;
    profile.lastPlace=nearestPlace(center());dirty=true;
    sound(Sfx::Win);showPage(Page::Delivered);
}
} // namespace td
