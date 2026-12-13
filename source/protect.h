// Save Our Seeds. The endangered tiles and the secondary star objective
// are separate. A mower costs the goal, losing a protected plant ends play.
    bool standDay() const {return stage>=25 && stage<=27;}
    int standLine() const {return (stage==25?0:stage==26?1:5)+lines;}
    const gameData::StandRule& standRules() const {return gameData::standRules[stage-25];}
    bool planning=false,viewInvaders=false;
    double viewPan=0;
    bool inspecting() const {return scene==Scene::lawn && planning && (viewInvaders || viewPan>0);}
    int standPacket(int slot) const {
        for(int k=0;k<=int(Kind::bloomerang);++k){
            if(k==int(Kind::bloomerang) && !extraBloom())continue;
            if(!(standRules().blacklist&(1<<k)) && slot--==0)return k;
        }
        return -1;
    }
    int standChoices() const {
        int n=0;
        while(standPacket(n)>=0)++n;
        return n;
    }
    int requiredPackets() const {return replayStar()?6:standDay()?std::min(standChoices(),int(level().seeds)):level().seeds;}
    void viewOpponents(){
        if(!planning || paused || time<0 || scene!=Scene::lawn)return;
        cancelTool();viewInvaders=!viewInvaders;
        cues.push_back(Cue::pan);
    }
    void launchStand(){
        if(!planning || inspecting() || paused || time<0 || scene!=Scene::lawn)return;
        cancelTool();planning=false;time=showReady;
        cues.push_back(Cue::rockUp);
        cues.push_back(Cue::ready);
        spawnTimer=2.;
    }
    void planDefense(double dt){
        viewPan=std::clamp(viewPan+(viewInvaders?1.:-1.)*dt/.78,0.,1.);
        // Animate new plantings during setup without running attacks, cooldowns,
        // mines, enemy spawners, or loot rolls until the player starts combat.
        for(auto& p:plants)if(p.kind!=Kind::none && (p.kind!=Kind::mine || p.age<.45))p.age+=dt;
    }
    bool presetDay() const {return stage>=19 && stage<=21;}
    int presetLine() const {return (stage==19?0:stage==20?4:6)+lines;}
    bool mowerGoal() const {return protectDay() || presetDay() || standDay();}
    bool protectDay() const {return stage>=16 && stage<=18;}
    int protectIndex() const {return stage-16;}
    std::array<bool,45> endangered{};
    std::array<double,45> busterDust{};
    bool lostPlant=false,mowerFailed=false;
    void startProtect(){
        using namespace gameData;
        const auto setup=protectSetup[standDay()?stage-25+6:protectIndex()];
        for(int n=0;n<setup.plants;++n){
            int tile=savePlants[setup.offset+n];
            endangered[tile]=true;
            plants[tile]={Kind::flower,double(seed(1).hp),initialBloom(Kind::flower)};
            plants[tile].age=2.;
        }
        // The grave spawner uses 1-based columns. Forced tile positions use
        // 0-based indices. Shuffle without replacement and avoid occupied tiles.
        std::vector<int> deck;
        for(int t=0;t<45;++t)if(!endangered[t] && t%9+1>=setup.firstColumn && t%9+1<=setup.lastColumn)deck.push_back(t);
        std::shuffle(deck.begin(),deck.end(),random);
        for(int n=0;n<setup.count && n<int(deck.size());++n)graves[deck[n]]=graveHealth;
    }
    void verifyPlants(){
        if(!mowerFailed && std::any_of(mowers.begin(),mowers.end(),[](const auto& m){return m.used;})){
            mowerFailed=true;message(gameData::protectText[2],4.);
        }
        for(int t=0;t<45;++t)if(endangered[t] && plants[t].kind!=Kind::flower){
            lostPlant=true;
            if(scene!=Scene::lost)cues.push_back(Cue::loss);
            scene=Scene::lost;clearPower();return;
        }
    }
    bool starEarned() const {return sideGame() && !lostPlant && !mowerFailed;}
    void eatGrave(int t){
        auto& p=plants[t];
        if(p.age+1e-7<gameData::busterTime && graves[t]>0)return;
        graves[t]=0;graveFlash[t]=0;p={};
        busterDust[t]=gameData::busterDirt;
    }
    const wchar_t* sideGoal() const {
        if(standDay())return gameData::standText[0];
        if(extraMemory())return gameData::matchText[0];
        if(presetDay())return gameData::presetText[0];
        return protectDay()?gameData::protectText[0]:gameData::deliveryText[1];
    }
