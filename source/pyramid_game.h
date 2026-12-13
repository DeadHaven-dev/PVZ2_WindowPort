// Included in Game. Keep the durable run separate from per-attempt effects.
    static constexpr int pyramidStage=28,moreSun=-1,moreFood=-2,moreMowers=-3;
    // Reward type 2 is formatted with 0xc8 at 0x221a3c. Types 5 and
    // 8 use the singular Plant Food and lawn mower strings.
    static constexpr int sunReward=200;
    bool pyramidDay() const {return stage==pyramidStage;}
    PyramidBoard pyramid;
    int leavesBought=0,powersBought=0;
    struct Hall {
        int choice=-1,dialogue=0,line=0;
        double age=0,slide=-1,flip=-1;
        bool retiring=false,freshRecord=false;
        std::vector<int> cards;
    } hall;
    bool leavePyramid=false;
    std::wstring pyramidText(std::wstring s) const {
        for(const auto& word:{std::wstring(L"{LEVEL_NUMBER}"),std::wstring(L"{NUMBER}"),std::wstring(L"%d")}){
            auto at=s.find(word);
            if(at!=std::wstring::npos)s.replace(at,word.size(),std::to_wstring(profile.run.round));
        }
        return s;
    }
    void preparePyramid(){
        auto& run=profile.run;
        if(!run.seed)run.roll(random());
        pyramid.generate(run.round,run.seed,std::min(6,run.packets()));
        for(int tile:pyramid.graves)graves[tile]=gameData::graveHealth;
        for(int row=0;row<5;++row)mowers[row].used=!(run.mowers&(1<<row));
        food=std::min(foodCapacity(),run.leaves);
        run.state=PyramidRun::ready;
    }
    void winPyramid(){
        auto& run=profile.run;
        run.mowers=0;
        for(int row=0;row<5;++row)if(!mowers[row].used)run.mowers|=1<<row;
        run.leaves=food;
        run.bonus=0;run.state=PyramidRun::cleared;
        hall.freshRecord=run.round>run.record;
        run.record=std::max(run.record,run.round);
    }
    void dealPyramid(){
        using namespace gameData;
        const auto& run=profile.run;
        std::mt19937 dice(run.seed^0x652c7d9u);
        auto& cards=hall.cards;
        cards.clear();
        std::vector<std::pair<int,int>> seeds,items;
        // Only offer plants this profile has earned. The first three were
        // seeded by DangerRoomInfo on new game (0x4251a4).
        int available=0xff|((profile.prizes&7)<<8);
        for(int id=3;id<11;++id)if((available&(1<<id)) && !(run.deck&(1<<id)) && doomPlantWeights[id])
            seeds.emplace_back(id,doomPlantWeights[id]);
        if(run.mowers!=31)items.emplace_back(moreMowers,doomRewardSmallMowerWeight);
        if(run.leaves<foodCapacity())items.emplace_back(moreFood,doomRewardSmallPlantfoodWeight);
        items.emplace_back(moreSun,doomRewardSmallSunWeight);
        auto draw=[&](auto& pool){
            int total=0;
            for(auto entry:pool)total+=entry.second;
            int n=std::uniform_int_distribution<int>(1,total)(dice);
            for(auto i=pool.begin();i!=pool.end();++i)if((n-=i->second)<=0){
                cards.push_back(i->first);pool.erase(i);return;
            }
        };
        // 0x21d32c chooses at least one supply card. Plant cards fill the
        // other places, with distinct weighted draws from each pool.
        int supplies=std::min(int(items.size()),std::max(1,3-int(seeds.size())));
        for(int i=0;i<supplies;++i)draw(items);
        while(cards.size()<4 && !seeds.empty())draw(seeds);
        std::shuffle(cards.begin(),cards.end(),dice);
        hall.choice=-1;hall.slide=hall.age;hall.flip=-1;
        cues.push_back(Cue::doomSlide);
    }
    std::span<const gameData::EgyptSpeech> pyramidLines() const {
        using namespace gameData;
        switch(hall.dialogue){
        case PyramidRun::welcome:return doomTalkIntroEgyptSpeech;
        case PyramidRun::practice:return doomTalkTutorialSpeech;
        case PyramidRun::success:return doomTalkSuccessSpeech;
        case PyramidRun::loss:return doomTalkFailureSpeech;
        case PyramidRun::power:return doomTalkPowerSpeech;
        case 32:return doomTalkIntrowrapupSpeech;
        default:return {};
        }
    }
    bool pyramidSpeech(int which){
        if(profile.run.seen&which)return false;
        hall.dialogue=which;hall.line=0;
        cues.push_back(Cue::mapVoice);return true;
    }
    void speakNext(){
        if(!hall.dialogue)return;
        if(++hall.line<int(pyramidLines().size())){cues.push_back(Cue::mapVoice);return;}
        int previous=hall.dialogue;
        profile.run.seen|=previous;
        hall.dialogue=hall.line=0;
        if(previous==32)pyramidSpeech(PyramidRun::power);
    }
    void showPyramid(){
        bool record=hall.freshRecord;
        hall={};hall.freshRecord=record;
        scene=Scene::pyramidHall;paused=fast=flagWarning=false;selected=Kind::none;
        leavePyramid=false;time=0;
        auto& run=profile.run;
        if(run.state==PyramidRun::idle)pyramidSpeech(PyramidRun::welcome);
        if(run.state==PyramidRun::draft){dealPyramid();pyramidSpeech(PyramidRun::practice);}
        if(run.state==PyramidRun::cleared)pyramidSpeech(PyramidRun::success);
        if(run.state==PyramidRun::failed)pyramidSpeech(PyramidRun::loss);
    }
    void openPyramid(){
        if(!available(pyramidStage))return;
        auto keep=profile;
        auto next=random();
        *this=Game{};profile=keep;stage=pyramidStage;
        random.seed(next);
        // If the previous process closed mid-battle, apply the same rule
        // as leaving the lawn with the confirmation panel.
        profile.run.lose();
        showPyramid();
    }
    void advancePyramid(double dt){
        double before=hall.age;
        time+=dt;hall.age+=dt;
        if(hall.slide>=0 && before<hall.slide+.36 && hall.age>=hall.slide+.36)
            cues.push_back(Cue::doomFlip);
    }
    void pickCard(int index){
        if(hall.dialogue || profile.run.state!=PyramidRun::draft || index<0 || index>=int(hall.cards.size()))return;
        hall.choice=index;hall.flip=hall.age;
        cues.push_back(Cue::doomSelect);
    }
    void acceptCard(){
        auto& run=profile.run;
        if(hall.choice<0 || hall.choice>=int(hall.cards.size()) || run.state!=PyramidRun::draft)return;
        int reward=hall.cards[hall.choice];
        if(reward>=0)run.deck|=1<<reward;
        else if(reward==moreSun)run.bonus+=sunReward;
        else if(reward==moreFood)run.leaves=std::min(foodCapacity(),run.leaves+1);
        else if(reward==moreMowers && run.mowers!=31)run.mowers|=1<<std::countr_one(unsigned(run.mowers));
        run.state=PyramidRun::ready;
        cues.push_back(Cue::doomReverse);cues.push_back(Cue::doomSlideBack);
        showPyramid();
        if(!pyramidSpeech(32))pyramidSpeech(PyramidRun::power);
    }
    void hallPrimary(){
        if(scene!=Scene::pyramidHall)return;
        if(hall.dialogue){speakNext();return;}
        auto& run=profile.run;
        if(hall.retiring || run.state==PyramidRun::over){
            profile.coins=std::min(100000000,profile.coins+run.payout());
            run.reset();showPyramid();cues.push_back(Cue::coin);return;
        }
        switch(run.state){
        case PyramidRun::idle:run.roll(random());showPyramid();break;
        case PyramidRun::draft:acceptCard();break;
        case PyramidRun::cleared:++run.round;run.roll(random());showPyramid();break;
        case PyramidRun::failed:
        case PyramidRun::ready:loadDay(pyramidStage);break;
        default:break;
        }
    }
