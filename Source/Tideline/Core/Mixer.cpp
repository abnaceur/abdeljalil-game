#include "Mixer.h"

namespace td {
bool Mixer::load(Reader in){
    if(!in.tag("TDS1")||in.get<int>()!=hz||in.get<int>()!=int(samples.size()))return false;
    for(auto& sample:samples){
        sample.channels=in.count(2);
        int frames=in.count(hz*240);
        if(!sample.channels||frames<2||!in.ok)return false;
        sample.wave.resize(sample.channels*frames);
        if(!in.read(sample.wave.data(),sample.wave.size()*2))return false;
    }
    for(int i=0;i<loopCount;++i){
        loops[i].clip=firstLoop+(i==Reprise?Theme:i>=EVLeft?Electric:i);loops[i].loop=true;
        pitch[i]=1;
    }
    return in.done();
}

void Mixer::update(DriveGame& game){
    const auto& cfg=game.profile.cfg;
    const bool menu=!game.live();
    const bool driver=game.drivingNow()&&!menu;
    const float speed=driver?std::abs(game.car().speed):0;
    effects=float(cfg.sound)*.1f;
    master=1;
    for(const Sound& fx:game.sounds){
        auto chosen=std::min_element(voices.begin(),voices.end(),[](const Voice& a,const Voice& b){
            return (a.clip==-1?-1.f:a.gain)<(b.clip==-1?-1.f:b.gain);
        });
        *chosen={int(fx.which),0,fx.volume*.72f,fx.pitch,fx.pan,false};
    }
    game.sounds.clear();
    const auto& m=game.motor;
    level.fill(0);balance.fill(0);
    const float room=menu?0:game.insideLobby();
    const auto side=dir(game.camera.yaw).right();
    V velocity=game.hero.velocity;
    float altitude=0;
    if(driver){
        const auto& c=game.car();
        const auto& spec=c.spec();
        velocity=dir(c.yaw)*c.speed+dir(c.yaw).right()*c.slip+up(m.vertical);
        const bool air=game.flying();
        const float road=air||m.airborne?0.f:1.f;
        altitude=air?sat(m.clearance/80):0;
        if(spec.electric()){
            float rate=spec.shape==7?.86f:spec.shape==9?.95f:1.05f;
            level[Electric]=(.056f*sat(speed/3)+.119f*m.load+.053f*sat(speed/29))*(air?.48f:1);
            pitch[Electric]=rate*(.47f+2.6f*sat(speed/spec.topSpeed)+.12f*m.load);
            level[Regen]=road*.113f*m.regen;
            pitch[Regen]=rate*(.51f+1.6f*sat(speed/50));
            level[Reverse]=road*(c.speed<-.7f?.058f:0.f);
            level[Fan]=c.deploy*(.29f+.083f*m.load+.063f*sat(std::abs(m.vertical)/9));
            pitch[Fan]=(spec.shape==9?.87f:1.f)*(.75f+.26f*c.deploy+.28f*m.load+.19f*clamp(m.vertical/13,-1,1));
            level[Thrust]=c.deploy*(.12f+.22f*sat(std::abs(m.vertical)/9)+.10f*m.load+.11f*(1-altitude));
            pitch[Thrust]=.77f+.41f*sat(speed/46);
            balance[Thrust]=-.25f*clamp(m.turnRate,-1,1);
        }else{
            const int voice=c.singleSeater()?V12:spec.shape==1||spec.shape==4?V8:spec.shape==5?V12:Engine;
            const float tuning=c.singleSeater()?1.38f:spec.shape==1?.85f:spec.shape==2?1.15f:spec.shape==4?.94f:spec.shape==5?.91f:.98f;
            level[voice]=(.118f+.203f*m.load+.059f*m.rpm)*(m.shiftTimer>0?.72f:1.f);
            pitch[voice]=tuning*(.55f+2.54f*m.rpm);
            balance[voice]=-.13f*side.dot(dir(c.yaw));
        }
        level[Scrape]=m.scrape*.48f;
        pitch[Scrape]=.66f+.55f*sat(speed/24);
        balance[Scrape]=m.scrapeSide;
        level[Skid]=road*m.skid*.36f;
        pitch[Skid]=.78f+sat(speed/37.f)*.41f;
        balance[Skid]=clamp(c.slip*.055f,-.52f,.52f);
        level[Tread]=road*sat(speed/24)*(.135f+.04f*m.braking);
        pitch[Tread]=.62f+sat(speed/50)*.75f;
        level[Wind]=sat(velocity.length()/61)*.36f;
        pitch[Wind]=.67f+sat(velocity.length()/63)*.81f;
        balance[Wind]=clamp(-m.turnRate*.14f,-.28f,.28f);
    }
    // Keep the strongest pass on each side of the camera. Relative radial speed
    // blends following traffic into the background and bends pitch on a fly-by.
    if(!menu&&(cfg.traffic||game.gp.active())&&!game.race.active()){
        for(int i=game.gp.active()?game.gridIndex(1):game.fleetStart();i<int(game.cars.size());++i){
            const auto& c=game.cars[i];
            if((c.path<0&&!game.gp.active())||!game.visible(i))continue;
            const V delta=c.p-game.camera.eye;
            const float d=delta.length();
            if(d>58)continue;
            const V unit=delta.unit();
            const float pan=clamp(unit.dot(side),-.91f,.91f);
            const int channel=pan>0?PassRight:PassLeft;
            const float radial=(dir(c.yaw)*c.speed-velocity).dot(unit);
            const float gain=sq(1-d/58)*(.059f+.011f*c.speed+.003f*std::abs(radial))
                *(driver?.69f:1.f)*(1-.74f*room);
            const float ratio=clamp(343.f/(343.f+radial),.74f,1.37f);
            if(c.spec().electric()){
                const int voice=pan>0?EVRight:EVLeft;
                const float motorGain=gain*.42f*sat(c.speed/6);
                if(motorGain>level[voice]){
                    level[voice]=motorGain;balance[voice]=pan;
                    pitch[voice]=(.49f+.045f*c.speed)*ratio;
                }
            }
            const float roadGain=gain*(c.singleSeater()?.35f:c.spec().electric()?.39f:1);
            if(roadGain<=level[channel])continue;
            level[channel]=roadGain;
            balance[channel]=pan;
            pitch[channel]=(.71f+c.speed*.032f)*ratio;
        }
    }
    level[Shore]=(driver?.069f:menu?.045f:.167f)*(1-.79f*room)*(1-altitude);
    level[Foyer]=.113f*room;
    level[Theme]=menu?.032f*cfg.music:0;
    // Time the segue against PCM playback. Frame rate, pause, photos and a
    // stopped audio device must never skip part of a track or advance twice.
    if(driver&&game.music&&cfg.music>0&&!game.leaving){
        constexpr std::array<Loop,playlist.size()> channel{{Freeway,AllNight,HotRoad,Radio,Reprise}};
        auto& station=game.radio;
        if(tuned==station.song&&lastTune==station.tune){
            const auto& playing=loops[channel[tuned]];
            const auto& source=samples[playing.clip];
            const double length=double(source.wave.size()/source.channels);
            station.progress=sat(float(playing.phase/length));
            if(playing.phase+hz*.78>=length)station.skip(1);
        }
        if(tuned!=station.song||lastTune!=station.tune){
            tuned=station.song;lastTune=station.tune;
            auto& next=loops[channel[tuned]];
            next.phase=0;next.gain=0;
        }
        level[channel[tuned]]=(tuned<3?.099f:.075f)*cfg.music*(1-.27f*m.impact);
    }
}

void Mixer::render(std::int16_t* dest,int frames) {
    constexpr int samplesPerBlock=256;
    for(int start=0;start<frames;start+=samplesPerBlock){
        int n=std::min(samplesPerBlock,frames-start);
        float channel[2][samplesPerBlock]{};
        auto mixVoice=[&](Voice& v,float target,float speed,float pan,bool music){
            if(v.clip<0)return;
            const auto& sample=samples[v.clip];
            const int count=int(sample.wave.size())/sample.channels;
            if(count==0)return;
            const float slew=music?.000069f:.0005f;
            if(v.loop&&target<=.0001f&&v.gain<.0001f){v.gain=0;v.rate=speed;return;}
            for(int j=0;j<n;++j){
                if(v.phase>=count-1){
                    // A radio track ends once. Hold its cursor at EOF even
                    // if a large callback runs past the segue window.
                    if(music && &v!=&loops[Theme]){v.phase=count;v.gain=0;break;}
                    if(v.loop)v.phase=std::fmod(v.phase,count-1);
                    else{v.clip=-1;break;}
                }
                if(v.loop){
                    v.gain+=(target-v.gain)*slew;v.pan+=(pan-v.pan)*.00055f;v.rate+=(speed-v.rate)*.00085f;
                }
                const int k=int(v.phase)*sample.channels;
                const float t=float(v.phase-int(v.phase));
                float left=mix(float(sample.wave[k]),float(sample.wave[k+sample.channels]),t);
                float right=sample.channels==1?left:mix(float(sample.wave[k+1]),float(sample.wave[k+3]),t);
                const float vol=v.gain*(music?1.f:effects);
                channel[0][j]+=left*vol*(1-std::max(0.f,v.pan));
                channel[1][j]+=right*vol*(1+std::min(0.f,v.pan));
                v.phase+=v.rate;
            }
        };
        for(auto& v:voices)mixVoice(v,0,0,0,false);
        for(int i=0;i<loopCount;++i)mixVoice(loops[i],level[i],pitch[i],balance[i],i==Theme||i==Radio||i==Reprise||(i>=Freeway&&i<=HotRoad));
        for(int ch=0;ch<2;++ch)for(int j=0;j<n;++j){
            const float x=channel[ch][j]*(master/32768);
            dest[(start+j)*2+ch]=std::int16_t(32100*std::tanh(x*1.3f));
        }
    }
}
}
