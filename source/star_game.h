    // StarChallengeModule in the APK selects a tier by the number of stars
    // already earned on this node. Pin it when dealing the level so save
    // merges during a wave cannot change its rules.
    using Goal=gameData::Goal;
    struct Challenge {
        int tier=-1,rank=0;
        int placements=0,plants=0,spent=0,produced=0,defeated=0;
        int met=0,failed=0;
        double lastSpend=0,flowersAt=-1,warningAt=-1;
        bool warning=false;
        std::vector<double> kills;
    } objective;
    bool replayStar() const {return objective.tier>=0;}
    bool starReward() const {return sideGame() || replayStar();}
    bool failedStar() const {return mowerFailed || objective.failed!=0;}
    std::span<const gameData::GoalSpec> goals() const {
        if(!replayStar())return {};
        auto tier=gameData::starTiers[objective.tier];
        return {gameData::goalDefs+tier.begin,size_t(tier.count)};
    }
    int target(Goal goal) const {
        for(auto& spec:goals())if(spec.type==goal)return spec.amount;
        return 0;
    }
    void startGoals(){
        if(stage<4 || stage>14 || profile.progress()<lastDay)return;
        auto info=gameData::starDays[stage-4];
        if(info.always)return;
        objective.rank=std::min(info.stars-1,profile.dayStars(stage-3));
        objective.tier=info.first+objective.rank;
    }
    static int goalBit(Goal type){return 1<<int(type);}
    bool goalFailed(Goal type) const {return (objective.failed&goalBit(type))!=0;}
    bool goalReached(Goal type) const {return (objective.met&goalBit(type))!=0;}
    void finishGoal(Goal type,bool ok){
        if(goalFailed(type) || goalReached(type))return;
        if(ok)objective.met|=goalBit(type);else objective.failed|=goalBit(type);
        if(type==Goal::flowers)objective.flowersAt=defenseAge;
        if(!ok){
            cues.push_back(Cue::goalMiss);
            if(type==Goal::mowers)mowerFailed=true;
            for(auto spec:goals())if(spec.type==type)message(spec.text,3.);
        }else if(type==Goal::mold)cues.push_back(Cue::moldWin);
        else if(type==Goal::combo || type==Goal::hold || type==Goal::produced || type==Goal::flowers)
            cues.push_back(Cue::goalMet);
    }
    bool mold(int tile) const {return replayStar() && tile%9<target(Goal::mold);}
    double flowerLine() const {return left+cell*target(Goal::flowers);}
    int score(Goal type) const {
        switch(type){
        case Goal::lost:return objective.placements-objective.plants;
        case Goal::capacity:return objective.plants;
        case Goal::spent:return objective.spent;
        case Goal::produced:return objective.produced;
        case Goal::hold:return int(defenseAge-objective.lastSpend+1e-7);
        case Goal::combo:return int(objective.kills.size());
        default:return 0;
        }
    }
    void countPlant(int price){
        if(!replayStar())return;
        ++objective.placements;
        if(price>0){
            objective.spent+=price;
            if(!goalReached(Goal::hold))objective.lastSpend=defenseAge;
        }
        countLivingPlants();
    }
    void countLivingPlants(){
        objective.plants=int(std::count_if(plants.begin(),plants.end(),[](const Plant& p){return p.kind!=Kind::none;}));
        for(auto type:{Goal::capacity,Goal::lost,Goal::spent})
            if(int n=target(type);n>0 && score(type)>n)finishGoal(type,false);
    }
    void plantSun(Drop drop){
        if(replayStar())objective.produced+=sunValue();
        suns.push_back(drop);
    }
    void updateGoals(bool ending){
        countLivingPlants();
        for(auto spec:goals()){
            auto k=spec.type;
            if(goalReached(k) || goalFailed(k))continue;
            if(k==Goal::mowers){
                if(std::any_of(mowers.begin(),mowers.end(),[](auto& m){return m.used;}))finishGoal(k,false);
            }else if(k==Goal::flowers){
                double distance=9999;
                for(auto& z:zombies)if(z.hp>0 && !inStorm(z))distance=std::min(distance,z.x-flowerLine());
                if(distance<=0.)finishGoal(k,false);
                else if((distance<82.)!=objective.warning){
                    objective.warning=!objective.warning;objective.warningAt=defenseAge;
                    if(objective.warning)cues.push_back(Cue::goalFlash);
                }
            }else if(k==Goal::combo || k==Goal::produced || k==Goal::hold){
                if(k==Goal::combo){
                    // The Android counter stores death times in a moving window.
                    auto& times=objective.kills;
                    std::erase_if(times,[&](double t){return t+spec.seconds<defenseAge-1e-7;});
                    while(objective.defeated<defeated){times.push_back(defenseAge);++objective.defeated;}
                }
                if(score(k)>=spec.amount)finishGoal(k,true);
                else if(ending)finishGoal(k,false);
            }
            if(ending && !goalFailed(k))finishGoal(k,true);
        }
    }
    void saveChallenge(){
        if(!replayStar() || failedStar())return;
        profile.dayStarBits|=1u<<(3*(stage-4)+objective.rank);
    }
