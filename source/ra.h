// Inside Game. ZombieRaSubSystem links the sun to a staff while the
// collectable remains on the lawn. Each sun has an independent clock.
    static constexpr double staffX=-36.,staffY=-95.;
    static bool raBusy(const Zombie& z) {
        return z.ra && z.spell>=0 && !z.lowering;
    }
    static bool raDisabled(const Zombie& z) {
        return !z.ra || z.hp<=0 || z.headless || z.lift>0 || inStorm(z);
    }
    static void releaseSun(Drop& sun) {
        sun.claimant=0;sun.claim=0;sun.settled=0;
        sun.ground=std::max(sun.y,sun.ground);
    }
    void claimSun(Drop& s) {
        // 0x67159c, 0x67185c. Wait one second. Choose the nearest eligible
        // zombie by distance along the ground, independent of sun height.
        Zombie* best=nullptr;
        double distance=1.e20;
        for(auto& z:zombies){
            if(raDisabled(z) || z.lowering || z.butter>0 || z.frozen>0 ||
               z.x<cx(0)+30*boardUnit || z.x>cx(8)+30*boardUnit ||
               z.stolen+z.claimed+sunValue()>gameData::raCapacity)continue;
            double dx=z.x-s.x,dy=cy(z.row*9)-s.ground;
            double d=dx*dx+dy*dy;
            if(d<distance){distance=d;best=&z;}
        }
        if(!best)return;
        auto& z=*best;
        if(!z.id)z.id=++nextId;
        if(!raBusy(z)){
            z.eating=false;
            z.spell=z.phase=0;
            cues.push_back(Cue::siphon);
        }
        z.claimed+=sunValue();s.claimant=z.id;
        s.drift=0;s.claim=0;s.settled=0;
        s.flying=false;s.dx=s.dy=s.dz=0;
    }
    static bool pullSun(Drop& s,const Zombie& z,double dt){
        // 0x671290. The wand tugs three times, then pulls continuously.
        // Integrate the native 30 Hz steps even if a render tick is skipped.
        int before=animationFrame(s.claim,30);
        s.claim+=dt;
        int after=animationFrame(s.claim,30);
        for(int frame=before+1;frame<=after;++frame){
            double t=frame/30.;
            if(!((t>.1 && t<.25) || (t>.8 && t<.95) || (t>1.4 && t<1.55) || t>1.8))continue;
            double dx=z.x+staffX-s.x;
            double dy=cy(z.row*9)+gameData::walkerFoot-s.ground;
            double dz=dy-(cy(z.row*9)+staffY-s.y);
            double dist=std::sqrt(dx*dx+dy*dy+dz*dz);
            if(dist<=15*boardUnit)return true;
            double step=std::min(1.,std::clamp(5*t,5.,1000.)*boardUnit/dist);
            s.x+=step*dx;s.ground+=step*dy;s.y+=step*(dy-dz);
        }
        return false;
    }
    void linkSuns(double dt){
        if(!egypt() || suns.empty())return;
        bool absorbed=false;
        for(auto& s:suns)if(s.claimant){
            auto found=std::find_if(zombies.begin(),zombies.end(),[&](const Zombie& z){
                return z.id==s.claimant && !raDisabled(z);
            });
            if(found==zombies.end()){releaseSun(s);continue;}
            auto& z=*found;
            if(z.frozen<=0 && z.butter<=0 && pullSun(s,z,dt)){
                z.stolen+=sunValue();s.claimant=-1;absorbed=true;
            }else z.claimed+=sunValue();
        }
        if(absorbed)std::erase_if(suns,[](const Drop& s){return s.claimant==-1;});
        for(auto& s:suns)if(!s.claimant && s.age>1)claimSun(s);
    }
    bool casting(Zombie& z,double dt){
        if(!z.ra || z.spell<0)return false;
        using namespace gameData;
        if(!z.claimed && !z.lowering){
            z.lowering=true;z.phase=0;
        }
        if(z.lowering){
            z.phase+=dt;
            if(z.phase+1.e-7>=raDownDuration){
                z.lowering=false;z.spell=-1;z.phase=0;
            }
        }else{
            z.spell+=dt;
            z.phase=z.spell<raUpDuration?z.spell:std::fmod(z.spell-raUpDuration,raPowerDuration);
        }
        return true;
    }
    void releaseRa(const Zombie& z){
        if(z.id)for(auto& s:suns)if(s.claimant==z.id)releaseSun(s);
        cues.push_back(Cue::raDeath);
        // 0x17ff18 fans the refund out in equal angular intervals.
        int count=z.stolen/sunValue();
        constexpr double pi=3.141592653589793;
        for(int i=0;i<count;++i){
            double a=pi*.5+pi*(i+1)/(count+1);
            suns.push_back(thrownSun(z.x,cy(z.row*9),56,100*std::sin(a),0,-100*std::cos(a)));
        }
    }
