// Original LootConfig and LootTable, ARM 0x5568bc / 0x56de74 / 0x2feb40.
// A level advances the table by 4+(waves-10)/3. Persist integer thirds.
// Every rule gets an independent uniform drop time within each period.
// Reconstruct the time from the garden seed and period on resume.
    enum Loot {noLoot, silverDrop, goldDrop, jewelDrop, keyDrop};
    struct PrizeDrop {
        int kind;
        double fromX,ground,dx,age=0,travel=-1;
        static constexpr double land=.59,flight=.49;
        double x() const {return fromX+std::min(1.,age/land)*dx;}
        double y() const {
            double u=std::min(1.,age/land);
            return ground-44*(1.-u)-225*u*(1-u)-std::max(0.,1.-std::abs(age-land-.115)/.115)*12;
        }
    };
    struct LootSlot {int group,slot,kind;};
    std::vector<PrizeDrop> treasure;
    std::vector<LootSlot> assigned;
    bool rolledLoot=false;
    void rollLoot(){
        if(rolledLoot || !egypt() || practicing() || shootingGallery() || (!pirateDay() && !pyramidDay() && !gameData::hasEgyptLoot[stage-4]))return;
        rolledLoot=true;
        // Drawing loot must never alter the zombie lanes, conveyor or sandstorms.
        auto stream=random;
        if(!profile.rollSeed)profile.rollSeed=stream()|1u;
        int length=level().waves+2;
        std::vector<int> pending;
        for(int i=0;i<int(std::size(gameData::lootRules));++i){
            const auto rule=gameData::lootRules[i];
            bool key=rule.kind==keyDrop;
            if(key && profile.progress()<3)continue;
            int start=key?profile.keyTicks:profile.lootTicks,end=start+length,period=3*rule.period;
            for(int n=start/period;n*period<end;++n){
                std::mt19937 dice(profile.rollSeed^(0x9e3779b9u*(i+1))^(0x85ebca6bu*unsigned(n)));
                double at=n*period+std::uniform_real_distribution<double>(0,period)(dice);
                if(at>=start && at<end)
                    pending.insert(pending.end(),std::uniform_int_distribution<int>(rule.least,rule.most)(dice),rule.kind);
            }
        }
        profile.lootTicks+=length;
        if(profile.progress()>=3)profile.keyTicks+=length;
        std::mt19937 draw(profile.rollSeed^unsigned(profile.lootTicks)*0x27d4eb2du);
        // Assign each drop to one authored spawn, reserving the Plant Food
        // carriers. Camel segments share a single spawn slot.
        std::vector<int> slots;
        for(int w=0;w<level().waves;++w){
            auto waveRow=waveAt(w);
            int room=waveRow.count-(stage>=5?waveExtras(w).food:0);
            for(int j=0;j<room;++j)slots.push_back(w);
        }
        std::shuffle(slots.begin(),slots.end(),draw);
        slots.resize(std::min(slots.size(),pending.size()));
        for(int w=0;w<level().waves;++w){
            auto waveRow=waveAt(w);
            int count=int(std::count(slots.begin(),slots.end(),w));
            if(!count)continue;
            std::vector<int> order;
            for(int i=0;i<waveRow.count;++i)
                if(stage<5 || !waveEntry(waveRow.first+i).carriesFood)order.push_back(i);
            std::shuffle(order.begin(),order.end(),draw);
            for(int j=0;j<count;++j){
                assigned.push_back({w,order[j],pending.back()});pending.pop_back();
            }
        }
    }
    int lootFor(int group,int slot) const {
        for(const auto& a:assigned)if(a.group==group && a.slot==slot)return a.kind;
        return noLoot;
    }
    void dropPrize(int kind,double x,double y){
        if(!kind)return;
        x=std::clamp(x,252.,941.);
        double spread=34.*(int(treasure.size()%2)*2-1);
        treasure.push_back({kind,x,std::min(y+8.,657.),std::clamp(x+spread,247.,958.)-x});
        if(kind==keyDrop)cues.push_back(Cue::coin);
        if(kind==jewelDrop)cues.push_back(Cue::jewelSpawn);
    }
    void takeLoot(PrizeDrop& item){
        if(item.travel>=0)return;
        item.travel=0;
        if(item.kind==keyDrop){
            if(pirateDay())++profile.pirateKeys;else ++profile.bonusKeys;
            cues.push_back(Cue::keyGet);
        }else{
            int value=item.kind==goldDrop?gameData::goldValue:item.kind==jewelDrop?gameData::diamondValue:gameData::silverValue;
            profile.coins=std::min(100000000,profile.coins+value);
            cues.push_back(item.kind==jewelDrop?Cue::jewelGet:Cue::silver);
        }
    }
    bool pickLoot(double x,double y){
        for(auto it=treasure.rbegin();it!=treasure.rend();++it){
            if(it->travel>=0)continue;
            bool key=it->kind==keyDrop;
            double w=key?gameData::keyWidth*.5:gameData::coinRadius,h=key?gameData::keyHeight*.5:w;
            if(std::abs(x-it->x())<=w && std::abs(y-it->y())<=h){takeLoot(*it);return true;}
        }
        return false;
    }
    void updateLoot(double dt){
        for(auto& p:treasure){
            if(p.travel>=0){p.travel+=dt;continue;}
            p.age+=dt;
            if(p.age>=p.land && p.age-dt<p.land)
                cues.push_back(p.kind==keyDrop?Cue::keyGround:p.kind==jewelDrop?Cue::jewelGround:Cue::coinFall);
            if(scene==Scene::pickup)takeLoot(p);
        }
        std::erase_if(treasure,[](const PrizeDrop& p){
            return p.travel>=0?p.travel>=p.flight:p.kind!=keyDrop && p.age>=p.land+gameData::coinLifetime;
        });
    }
