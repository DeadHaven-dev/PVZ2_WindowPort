// Included in Game. Keep the bone after its thrower dies. Commit a
// gravestone only if the destination is still free on impact.
    struct BoneFlight {
        int tile;
        double x,y,spin,age=0;
    };
    std::vector<BoneFlight> flyingBones;
    std::array<double,45> rising{};
    static constexpr double boneTime=.9, riseDuration=.35;
    bool canRaise(int tile) const {
        if(plants[tile].kind!=Kind::none || graves[tile]>0 || reserved[tile])return false;
        for(const auto& b:flyingBones)if(b.tile==tile)return false;
        for(const auto& z:zombies)if(z.hp>0 && z.raiser && z.boneTarget==tile)return false;
        return true;
    }
    int chooseTomb(const Zombie& z){
        // ARM 0x677438. Prefer the eighth column on the first throw.
        int first=z.row*9+7;
        if(z.bonesLeft==gameData::raiserAmmo && canRaise(first))return first;
        int col=std::clamp(int((z.x-left)/cell),0,8);
        int mid=std::max(2,col-2);
        std::array<int,15> open{};int n=0;
        for(int c=mid-1;c<=mid+1;++c)for(int t=c;t<45;t+=9)
            if(canRaise(t))open[n++]=t;
        return n?open[std::uniform_int_distribution<int>(0,n-1)(random)]:-1;
    }
    bool raising(Zombie& z,double dt){
        using namespace gameData;
        if(z.bonesLeft==0 && !z.castingLeft)return false;
        z.raiseWait=std::max(0.,z.raiseWait-dt);
        if(!z.castingLeft){
            if(z.x>cx(8) || z.eating || z.raiseWait>0)return false;
            z.boneTarget=chooseTomb(z);
            if(z.boneTarget<0){z.raiseWait=.33;return false;}
            z.castingLeft=std::min(raiserBatch,z.bonesLeft);
            z.phase=0;cues.push_back(Cue::boneCharge);
        }
        z.phase+=dt;
        unsigned frame=animationFrame(z.phase,30);
        if(z.boneTarget>=0 && frame>=boneRelease){
            // The last attached bone center is (120.1,166.8) in this PAM.
            flyingBones.push_back({z.boneTarget,z.x-33,cy(z.row*9)-13,jitter(boneMinSpin,boneMaxSpin)});
            z.boneTarget=-1;--z.bonesLeft;cues.push_back(Cue::boneThrow);
        }
        if(frame>=raiserPowerFrames){
            z.phase=0;
            if(--z.castingLeft>0){
                z.boneTarget=chooseTomb(z);
                if(z.boneTarget>=0)cues.push_back(Cue::boneCharge);
                else z.castingLeft=0;
            }
            if(!z.castingLeft)z.raiseWait=raiserRest;
        }
        return true;
    }
    void landBones(double dt){
        using namespace gameData;
        for(auto& t:rising)t=std::max(0.,t-dt);
        for(auto& b:flyingBones)if((b.age+=dt)>=boneTime){
            int t=b.tile;
            if(plants[t].kind==Kind::none && !reserved[t] && !graves[t]){
                graves[t]=graveHealth;rising[t]=riseDuration;
                smashes.push_back({boneRise,cx(t),cy(t)+52,boneRiseFrames/30.});
                cues.push_back(Cue::tombRise);
            }else if(splatWait<=0){
                cues.push_back(Cue::splat);splatWait=splatInterval;
            }
        }
        std::erase_if(flyingBones,[](const BoneFlight& b){return b.age>=boneTime;});
    }

