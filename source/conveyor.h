// Included in Game. Packet positions survive edits to the queue.
    bool delivery() const {return stage==15;}
    bool beltDay() const {return stage==14 || delivery() || seaFinale();}
    bool finalTalk=false,afterTrophy=false;
    void beginWrap(bool outro){
        finalTalk=true;afterTrophy=outro;lines=0;storyTime=pennyTime=0;scene=Scene::story;
    }
    void advanceWrap(){
        if(!lines && storyTime<1.45)return;
        int count=seaFinale()?int(std::size(gameData::seaOutro)):standDay()?(stage==25?1:stage==26?4:2):extraMemory()?(stage==23?3:2):presetDay() && stage==19?4:mowerGoal()?2:afterTrophy?int(delivery()?std::size(gameData::deliveryOutro):std::size(gameData::lastDayOutro)):1;
        if(++lines<count){
            startLine();
        }else{
            finalTalk=false;
            if(protectDay() || (standDay() && !afterTrophy))offerSeeds();
            else if(afterTrophy)enterMap();
            else if(presetDay()){scene=Scene::lawn;time=-panTotal();cues.push_back(Cue::pan);}
            else {scene=Scene::lawn;time=0;}
        }
    }
    static constexpr int beltCapacity=9;
    static constexpr double beltStride=71, beltEnd=650;
    std::array<double,beltCapacity> beltY{};
    double beltWait=1,beltScroll=0;
    int beltIndex=-1;
    void removePacket(int n){
        if(n<0 || n>=packetCount)return;
        for(int i=n;i+1<packetCount;++i){
            packetOrder[i]=packetOrder[i+1];beltY[i]=beltY[i+1];
        }
        packetOrder[--packetCount]=-1;beltIndex=-1;
    }
    void updateBelt(double dt){
        using namespace gameData;
        double speed=seaFinale()?seaSpeed:beltSpeed;
        beltScroll=std::fmod(beltScroll+speed*dt,18.);
        for(int i=0;i<packetCount;++i)
            beltY[i]=std::max(9.+beltStride*i,beltY[i]-speed*dt);
        beltWait-=dt;
        if(beltWait>1e-8 || packetCount==beltCapacity)return;
        // APK 0x1ebff4: both queued packets and planted units influence the draw.
        std::span<const BeltSeed> choices=seaFinale()?std::span<const BeltSeed>(seaSeeds):delivery()?std::span<const BeltSeed>(deliverySeeds):std::span<const BeltSeed>(beltSeeds);
        std::array<double,std::max(std::size(beltSeeds),std::size(seaSeeds))> weights{};
        for(int i=0;i<int(choices.size());++i){
            auto d=choices[i];
            int n=count(Kind(d.id))+int(std::count(packetOrder.begin(),packetOrder.begin()+packetCount,d.id));
            weights[i]=d.weight*(n<d.minCount?10.:d.maxCount>=0 && n>=d.maxCount?.1:1.);
        }
        auto n=std::discrete_distribution<int>(weights.begin(),weights.begin()+choices.size())(random);
        packetOrder[packetCount]=choices[n].id;
        beltY[packetCount++]=beltEnd;
        for(auto d:seaFinale()?std::span<const BeltDelay>(seaDelay):std::span<const BeltDelay>(beltDelay))if(packetCount>=d.threshold)beltWait=d.seconds;
        cues.push_back(Cue::beltArrive);
    }
