// Included inside Game. The attack clocks and effect clocks have different
// frame rates, and a flame can outlive the animation that released it.
    struct Breath {int tile,clip;double age,life;};
    std::vector<Breath> flames;
    bool snapTarget(int t,const Zombie& z,bool power) const {
        using namespace gameData;
        if(z.hp<=0 || z.swingAge>=0 || z.lift>0 || std::abs(t/9-z.row)>1 ||
           (z.crew==Zombie::parrot && z.perch<0))return false;
        auto body=triggerBody(t,z);
        return body.x+body.w>=0 && body.x<(power?snapFoodRange:snapRange);
    }
    bool snapGrave(int t,int other,bool power) const {
        return graves[other]>0 && std::abs(t/9-other/9)<=1 && other%9>t%9 && other%9-t%9<=(power?3:2);
    }
    void breathe(int t,bool power){
        using namespace gameData;
        double damage=power?snapFoodDamage:snapDamage;
        for(auto& z:zombies)if(snapTarget(t,z,power)){
            if(z.frozen>0)z.frozen=0;
            strike(z,damage);
        }
        for(int i=0;i<45;++i)if(snapGrave(t,i,power))damageGrave(i,damage);
        auto& p=plants[t];
        if(!power){
            flames.push_back({t,p.swing?snapFire2:snapFire,0,snapFireDuration});
            cues.push_back(Cue::snapAttack);
        }
    }
    void dragonStep(int t,double previous){
        using namespace gameData;
        auto& p=plants[t];
        if(previous>0 && !p.released && snapAttackDuration-p.motion+1.e-7>=snapHit){
            breathe(t,false);p.released=1;
        }
        if(p.motion>0 || p.timer>0)return;
        bool target=false;
        for(auto& z:zombies)if(snapTarget(t,z,false)){target=true;break;}
        if(!target)for(int i=0;i<45;++i)if(snapGrave(t,i,false)){target=true;break;}
        if(!target)return;
        p.motion=snapAttackDuration;p.timer=jitter(snapMin,snapMax);
        p.swing^=1;p.released=0;
    }
    double dragonPower(int t){
        using namespace gameData;
        auto& p=plants[t];
        if(!p.released && p.boost+1.e-7>=snapLaunch){
            // The fire effect itself carries the expanding projectile. Its
            // explosion lands near the end of the 24 Hz timeline.
            flames.push_back({t,snapBurst,0,snapBurstDuration});
            flames.push_back({t,p.swing?snapBall2:snapBall,0,snapBlast-snapLaunch});
            p.released=1;
        }
        if(p.released==1 && p.boost+1.e-7>=snapBlast){
            breathe(t,true);p.released=2;
        }
        return snapFoodDuration;
    }
    void spikeStep(int t){
        using namespace gameData;
        auto& p=plants[t];
        if(p.timer>0)return;
        for(auto& z:zombies)if(groundedAt(t,z) && z.swingAge<0 && !inStorm(z)){
            auto body=triggerBody(t,z);
            if(body.x>=spikeReach || body.x+body.w<=-spikeReach)continue;
            strike(z,spikeDamage);
            p.timer=spikeInterval;p.motion=spikeAttackDuration;
        }
    }
    double spikePowerStep(int t,double dt){
        using namespace gameData;
        auto& p=plants[t];
        int ticks=std::min(int(spikeBoost/spikeTick),int((p.boost+1.e-7)/spikeTick));
        double move=spikeSpeed*cell*dt;
        for(auto& z:zombies)if(groundedAt(t,z) && z.swingAge<0 && !inStorm(z) && z.x<=left+9*cell){
            if(z.crew!=Zombie::turret)z.x+=std::clamp(cx(t)-z.x,-move,move);
            z.eating=false;
            if(ticks>p.released)strike(z,spikeFoodDamage*(ticks-p.released));
        }
        p.released=ticks;
        return spikeBoost;
    }
