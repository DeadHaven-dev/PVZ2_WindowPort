#pragma once

struct PyramidRun {
    enum State { idle, draft, ready, active, cleared, failed, over };
    int state=idle,round=1,record=0,lives=gameData::doomStartingLives;
    int mowers=31,leaves=0,bonus=0,deck=7;
    unsigned seed=0;
    int seen=0;
    static constexpr int welcome=1,practice=2,power=4,success=8,loss=16;
    bool operator==(const PyramidRun&) const = default;
    int completed() const {return round-1+int(state==cleared);}
    int payout() const {
        int n=completed();
        if(n<1)return 0;
        constexpr int size=int(std::size(gameData::doomCashOutRanks));
        return gameData::doomCashOutRanks[std::min(n,size)-1]+std::max(0,n-size)*gameData::doomCashOutPerLevelAfterMax;
    }
    void reset(){
        int best=record,history=seen;
        *this={};record=best;seen=history;
    }
    void roll(unsigned next){seed=next|1u;state=draft;}
    void lose(){if(state==active)state=--lives?failed:over;}
    int packets() const {return std::popcount(unsigned(deck));}
    int packet(int slot) const {
        // Match the starting order of 0x42524c..0x4253b8.
        for(int id:{1,0,2,3,4,5,6,7,8,9,10,11,12,13})if((deck&(1<<id)) && !slot--)return id;
        return -1;
    }
    template<class Stream> void read(Stream& f){
        PyramidRun p;
        if(!(f>>p.state>>p.round>>p.record>>p.lives>>p.mowers>>p.leaves>>p.bonus>>p.deck>>p.seed>>p.seen))return;
        if(p.state<idle || p.state>over || p.round<1 || p.round>10000 || p.lives<0 ||
           p.lives>gameData::doomStartingLives || p.leaves<0 || p.leaves>4 || p.bonus<0 || p.bonus>500 ||
           p.record<0 || p.record>10000 || (p.mowers&~31) || (p.deck&7)!=7 || (p.deck&~2047) ||
           (p.state==over)!=(p.lives==0) || (p.state!=idle && !p.seed))return;
        *this=p;
    }
    std::string save() const {
        return " "+std::to_string(state)+" "+std::to_string(round)+" "+std::to_string(record)+
            " "+std::to_string(lives)+" "+std::to_string(mowers)+" "+std::to_string(leaves)+
            " "+std::to_string(bonus)+" "+std::to_string(deck)+" "+std::to_string(seed)+" "+std::to_string(seen);
    }
};

// A Challenge Zone level has no authored waves. Materialize the same tables
// as a campaign level, using a private stream so lanes, loot and sounds cannot
// reroll the chooser preview or the board on returning from the world map.
struct PyramidBoard {
    gameData::Stage level{};
    int interval=0;
    std::array<int,5> pool{};
    std::vector<gameData::Enemy> enemies;
    std::vector<gameData::EgyptSpawn> entries;
    std::vector<gameData::Wave> waves;
    std::vector<gameData::WaveExtras> extras;
    std::vector<int> graves;

    void generate(int round,unsigned seed,int slots){
        using namespace gameData;
        std::mt19937 dice(seed);
        auto roll=[&](int a,int b){return std::uniform_int_distribution<int>(a,b)(dice);};
        // ARM 0x21672c..0x216880 chooses uniformly among all unlocked
        // patterns. Only the Plant Food ranges use the tightest unlocked cap.
        int eligible=0;
        for(auto row:doomFlags)eligible+=row.level<=round;
        auto flags=doomFlags[roll(0,eligible-1)];
        interval=roll(flags.low,flags.high);
        level={0,flags.count*interval,5,slots,50};
        auto limits=doomFood[0];
        for(auto row:doomFood)if(row.level<=round){
            limits.low=std::min(limits.low,row.low);
            limits.high=std::min(limits.high,row.high);
        }
        extras.assign(level.waves,{0,0,0,0,0,1});
        int remaining=0;
        for(int i=0;i<flags.count;++i)remaining+=roll(limits.low,limits.high);
        // 0x2168ec: one per flag wave first, then independent wave draws.
        for(int w=interval-1;remaining>0 && w<level.waves;w+=interval,--remaining)++extras[w].food;
        for(;remaining>0;--remaining)++extras[roll(0,level.waves-1)].food;

        // 0x216a38..0x216c08. The standard mummy is always in the pool.
        // Four more distinct types are taken from DangerRoomModule.ZombiePool.
        std::vector<int> choices;
        for(int i=1;i<int(std::size(doomTypes));++i)choices.push_back(i);
        for(int i=1;i<int(pool.size());++i){
            int pick=roll(0,int(choices.size())-1);
            pool[i]=choices[pick];choices.erase(choices.begin()+pick);
        }
        enemies.clear();entries.clear();waves.clear();
        std::array<bool,std::size(doomTypes)> seen{};
        const int step=doomBasePointIncrementPerWave+doomBasePointIncrementPerLevel*round;
        for(int w=0;w<level.waves;++w){
            bool flag=(w+1)%interval==0;
            int begin=int(enemies.size()),food=extras[w].food;
            if(flag){enemies.push_back({-1,3,false});entries.push_back({0,false});}
            // Wave generator 0x55530c..0x55550c. Multiply the flag budget,
            // then give any unseen type a place in the last wave if affordable.
            int points=doomStartingPoints+step*w;
            if(flag)points=points*5/2;
            auto add=[&](int id){
                const auto& z=doomTypes[id];
                bool carries=z.carrier && food>0;
                enemies.push_back({-1,z.armor,z.ra});
                entries.push_back({z.width,carries});
                food-=carries;points-=z.cost;seen[id]=true;
            };
            if(w+1==level.waves)for(int id:pool)
                if(!seen[id] && doomTypes[id].cost<points)add(id);
            while(points>0){
                int total=0;
                for(int id:pool)if(doomTypes[id].cost<=points)total+=doomTypes[id].weight;
                if(!total)break;
                int n=roll(1,total);
                for(int id:pool)if(doomTypes[id].cost<=points && (n-=doomTypes[id].weight)<=0){
                    add(id);break;
                }
            }
            extras[w].food-=food;
            waves.push_back({begin,int(enemies.size())-begin});
        }

        // 0x2172fc..0x2176fc, 0x244ccc. The last wave gets the first
        // sandstorm. Other batches take distinct waves starting at wave 5.
        auto shifted=[&](int floor,int maxColumn,double slope){
            int offset=int(std::ceil(float(slope)*round));
            return std::clamp(maxColumn+offset,floor,maxColumn);
        };
        int cap=int(doomMaxSandstormsPerFlagWave)*flags.count;
        int low=std::min(cap,doomBaseSandstormCount+int(round*doomMinSandstormCountPerLevel));
        int high=std::min(cap,int(round*doomBaseSandstormCountPerLevel));
        int storms=roll(low,std::max(low,high));
        int few=std::min(doomMaxSandstormZombies,doomBaseSandstormZombiesCount+int(round*doomMinSandstormZombiesCountPerLevel));
        int many=std::min(doomMaxSandstormZombies,int(round*doomBaseSandstormZombiesCountPerLevel));
        int left=shifted(doomMinStartingSandstormSpawnCol,doomMaxStartingSandstormSpawnCol,doomMaxStartingSandstormSpawnColOffsetPerLevel);
        int right=shifted(doomMinEndingSandstormSpawnCol,doomMaxEndingSandstormSpawnCol,doomMaxEndingSandstormSpawnColOffsetPerLevel);
        choices.clear();
        for(int w=doomBaseSandstormStartWave-1;w+1<level.waves;++w)choices.push_back(w);
        for(int i=0;i<storms;++i){
            int w=level.waves-1;
            if(i){
                if(choices.empty())break;
                int pick=roll(0,int(choices.size())-1);
                w=choices[pick];choices.erase(choices.begin()+pick);
            }
            auto& e=extras[w];
            e.low=std::min(left,8);e.high=right;e.group=roll(2,5);e.interval=2.;
            e.storm=roll(few,std::max(few,many));
        }
        // 0x280030..0x280168. Both column draws use one-based bounds.
        int count=roll(doomMinGravestoneCount,std::min(doomMaxGeneratedGravestones,int(doomBaseGravestoneCountPerLevel*round)));
        int first=roll(doomMinStartingGravestoneSpawnCol,shifted(doomMinStartingGravestoneSpawnCol,
            doomMaxStartingGravestoneSpawnCol,doomMaxStartingGravestoneSpawnColOffsetPerLevel));
        int last=roll(doomMinEndingGravestoneSpawnCol,shifted(doomMinEndingGravestoneSpawnCol,
            doomMaxEndingGravestoneSpawnCol,doomMaxEndingGravestoneSpawnColOffsetPerLevel));
        graves.clear();
        for(int t=0;t<45;++t)if(t%9+1>=first && t%9+1<=last)graves.push_back(t);
        std::shuffle(graves.begin(),graves.end(),dice);
        graves.resize(std::min(graves.size(),size_t(count)));
    }
};
