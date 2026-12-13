// Mummy Memory has its own wave actions, input and win condition. No plants,
// lawnmowers, Plant Food or power gestures participate in a card deal.
    bool extraMemory() const {return stage>=22 && stage<=24;}
    bool memoryDay() const {return stage==11 || extraMemory();}
    int matchLine() const {return (stage==22?0:stage==23?2:5)+lines;}
    int symbolCount() const {return extraMemory()?gameData::matchRules[stage-22].symbols:gameData::memoryCardTypesUsed;}
    double lastSpawnX() const {return extraMemory()?gameData::matchRules[stage-22].endX:gameData::memoryMinSpawnXEnd;}
    bool noPackets() const {return shootingGallery() || powerDay() || memoryDay();}
    enum class Panel {hidden,opening,face,closing,matched,falling};
    struct MemoryCard {
        int row,part,symbol,id;
        double x,rise,step;
        Panel pose=Panel::hidden;
        double age=0;
        int loot=0;
        bool dazed=false;
        // The speed condition is assigned at spawn (1ab648). A later
        // wave must not change the pace of panels already walking.
        int haste=0,sourceWave=-1;
        double pace() const {
            // 1ace48 clears the respective condition below 320/400/480.
            // The tracker at 62c12c supplies the walk and animation rates.
            if(!haste || x<memoryX(240.+80*haste))return 1.;
            return haste==1?1.25:haste==2?1.5:2.;
        }
        bool removed() const {return pose==Panel::matched || pose==Panel::falling;}
        bool selectable() const {return rise>=riseTime && pose==Panel::hidden;}
        static constexpr double riseTime=1.;
    };
    std::vector<MemoryCard> cards;
    std::vector<int> deck;
    int firstCard=0,secondCard=0,dealCount=0,pairsFound=0,dealSize=0;
    bool memoryLesson=false,initialGroups=false;
    int lowerChain=0;
    double pairTime=0,memoryPraise=0;
    static int groupLength(int armor){return armor==9?6:armor==6?4:3;}
    static double cardY(int row){return cy(row*9)-22;}
    void startMemory(){
        using namespace gameData;
        for(auto& m:mowers)m.used=true;
        memoryLesson=!extraMemory() && profile.progress()<8;
        // States 1 to 4 are interactive. Only the non-lesson path goes
        // through Ready, Set, Match (1aab10).
        time=memoryLesson?openingEnd:0.;
        spawnTimer=memoryLesson?memoryInitialTutorialZombieRiseDelay:0.;
        // Count every segment in the authored waves, including the separate
        // groups that are spawned in the native level module before wave 1.
        // Freeze this deal's layout. A profile merge from another window can
        // mark the day cleared while the first pair is still face down.
        lowerChain=memoryLesson?3:4;
        int n=(memoryLesson?3:0)+3+lowerChain;
        for(int i=0;i<level().waves;++i){
            const auto& w=egyptWaves[level().first+i];
            for(int j=0;j<w.count;++j)n+=groupLength(egyptEnemies[w.first+j].armor);
        }
        dealSize=n;
        deck.reserve(dealSize);
    }
    static double memoryX(double x){return left+(x-200)*boardUnit;}
    int dealSymbol(){
        if(memoryLesson)return 0; // 1ab484 forces all three practice suns.
        const int types=symbolCount();
        if(dealSize-dealCount<=4){
            // The last four panels first close any outstanding odd counts.
            std::array<int,5> counts{};
            for(int k:deck)++counts[k];
            for(int i=0;i<types;++i)if(counts[i]%2)return i;
        }else if(wave+1<level().waves){
            // 1ac5b8 rescues a single copy near the house. Use spawn
            // order when two eligible symbols cross the line together.
            std::array<int,5> live{};
            for(auto& c:cards)if(!c.removed())++live[c.symbol];
            for(auto& c:cards)if(!c.removed() && c.x<memoryX(400) && live[c.symbol]==1)return c.symbol;
        }
        return std::uniform_int_distribution<int>(0,types-1)(random);
    }
    void addCards(int row,int count,double x){
        using namespace gameData;
        double step=jitter(0,camelWalkFrames/30.);
        for(int i=0;i<count;++i){
            int part=i==0?0:i+1==count?2:1;
            double offset=std::fmod(step+(i*memoryWalkCycleOffset+camelWalkFrames*2)/30.,camelWalkFrames/30.);
            int symbol=dealSymbol();deck.push_back(symbol);++dealCount;
            cards.push_back({row,part,symbol,dealCount,x+i*memoryCamelSegmentOffset,-i*memoryCamelSegmentRiseStagger,offset});
            if(!memoryLesson)cards.back().haste=wave*4>level().waves*3?3:wave*2>level().waves?2:1;
        }
    }
    void dealChain(int count){
        using namespace gameData;
        // 1aca30 replaces the wave's provisional row at the head of each
        // chain. The next chain sees the new right edge immediately.
        std::array<double,5> edge{};
        for(const auto& c:cards)if(!c.removed())
            edge[c.row]=std::max(edge[c.row],200.+(c.x-left)/boardUnit);
        double limit=*std::min_element(edge.begin(),edge.end())+100.;
        std::array<int,5> candidates{};int n=0;
        for(int r=0;r<5;++r)if(edge[r]<limit)candidates[n++]=r;
        int row=candidates[std::uniform_int_distribution<int>(0,n-1)(random)];
        double progress=double(wave)/level().waves;
        double x=std::max(edge[row],std::lerp(double(memoryMinSpawnXStart),lastSpawnX(),progress));
        if(x<memoryMaxSpawnX)x=jitter(x,memoryMaxSpawnX);
        addCards(row,count,memoryX(x+memoryAdditionalXBufferBetweenChains));
    }
    void dealWave(){
        using namespace gameData;
        int first=dealCount;
        if(!initialGroups){
            initialGroups=true;
            dealChain(3);dealChain(lowerChain);
            // The two opening chains belong to the module. The first
            // authored wave follows the non-conveyor setup clock (553a34).
            spawnTimer=18.;
        }else{
            announceFirstWave();
            if(spawned)++wave;
            const auto& w=roster();
            for(int i=0;i<w.count;++i){
                const auto& e=egyptEnemies[w.first+i];
                auto head=cards.size();dealChain(groupLength(e.armor));
                cards[head].loot=lootFor(wave,i);
            }
            // NewWaves (5578d4) stores this wave's initial health.
            // Each touch panel contributes the same amount. Older cards
            // and the initial two groups cannot hold up the next wave.
            for(auto& c:cards)if(c.id>first)c.sourceWave=wave;
            ++spawned;
            waveHealth=(dealCount-first)*memoryHitpoints;
            nextWaveHealth=int(waveHealth*jitter(.5,.65));
            spawnTimer=jitter(25.,31.);
        }
        waveAge=0;
    }
    void flipCard(double x,double y){
        if(scene!=Scene::lawn || paused || openingPhase()<3)return;
        MemoryCard* card=nullptr;double closest=1e6;
        for(auto& c:cards)if(c.selectable()){
            double dx=std::abs(x-c.x),dy=std::abs(y-cardY(c.row));
            if(dx>34 || dy>49 || dx*dx+dy*dy>=closest)continue;
            closest=dx*dx+dy*dy;card=&c;
        }
        if(!card)return;
        // 1ad684 checks the previous pair immediately on a fresh tap.
        // A mismatch can turn back over while the next panel is opening.
        if(secondCard){
            int before=pairsFound;
            finishPair(0,true);
            if(secondCard || before!=pairsFound)return;
        }
        card->pose=Panel::opening;card->age=0;
        if(!firstCard)firstCard=card->id;
        else {
            secondCard=card->id;pairTime=0;
            if(memoryLesson){memoryLesson=false;memoryPraise=3.5;spawnTimer=0;}
        }
        cues.push_back(Cue::cardFlip);
    }
    void finishPair(double dt,bool nextTap=false){
        using namespace gameData;
        MemoryCard *a=nullptr,*b=nullptr;
        for(auto& c:cards){
            if(c.id==firstCard)a=&c;
            if(c.id==secondCard)b=&c;
        }
        if(!a || !b)return;
        bool same=a->symbol==b->symbol;
        pairTime+=dt;
        if(!nextTap && pairTime<=memoryCardMatchingTime+(same?memoryCardMatchTime:memoryCardNoMatchTime)+1e-8)return;
        a->pose=b->pose=same?Panel::matched:Panel::closing;
        a->age=b->age=0;firstCard=secondCard=0;
        if(!same)return;
        ++pairsFound;
        for(auto card:{a,b})if(card->loot)dropPrize(card->loot,card->x,cardY(card->row));
        rewardX=b->x;rewardY=cardY(b->row);
        cues.push_back(Cue::cardSuccess);
    }
    void updateMemory(double dt){
        using namespace gameData;
        memoryPraise=std::max(0.,memoryPraise-dt);
        spawnTimer-=dt;waveAge+=dt;
        int remaining=0;
        for(auto& c:cards){
            if(c.rise<=0 && c.rise+dt>0)cues.push_back(Cue::sandRumble);
            c.rise+=dt;c.age+=dt;
            if(!c.removed() && c.sourceWave==wave)remaining+=int(memoryHitpoints);
            if(c.rise<MemoryCard::riseTime)continue;
            if(c.pose==Panel::opening && c.age*30+1e-6>=cardShowFrames){c.pose=Panel::face;c.age=0;}
            if(c.pose==Panel::closing && c.age*30+1e-6>=cardHideFrames){c.pose=Panel::hidden;c.age=0;}
            if(c.pose==Panel::matched && c.age*30+1e-6>=cardSolveFrames){
                c.pose=Panel::falling;c.age=0;
                // 629578 rolls on the matched zombie as its board breaks.
                c.dazed=jitter(0.,1.)<memoryPostMatchStunChance;
            }
            if(c.removed())continue;
            if(!memoryLesson){
                double tiles=dt*memorySpeed*c.pace();
                c.x-=tiles*cell;c.step+=tiles*64/camelTrack.groundSpeed;
                if(c.x<left-82){scene=Scene::lost;cues.push_back(Cue::loss);return;}
            }
        }
        std::erase_if(cards,[](auto& c){return c.pose==Panel::falling && c.age*30>=cardBreakFrames && (!c.dazed || c.age>=memoryPostMatchStunDuration);});
        if(secondCard)finishPair(dt);
        if(memoryLesson){
            if(!dealCount && spawnTimer<=1e-8)addCards(1,3,memoryX(520));
            return;
        }
        if(dealCount<dealSize){
            if(spawnTimer<=1.e-8 || (spawned && waveAge+1.e-8>=4 && remaining<=nextWaveHealth))dealWave();
        }else if(cards.empty()){
            if(bagPrize())bagLine=std::uniform_int_distribution<int>(1,int(std::size(gameData::bagText))-1)(random);
            scene=Scene::pickup;fast=false;
        }
    }
    const wchar_t* memoryHint() const {
        if(memoryLesson)return cards.empty()?gameData::memoryAdvice[3]:gameData::memoryAdvice[firstCard?1:0];
        if(memoryPraise>0)return gameData::memoryAdvice[2];
        return !initialGroups?gameData::memoryAdvice[3]:L"";
    }

