// Danger Room runs use a private stage and reward ledger. No synthesized
// level is inserted into the Adventure itinerary or its first-clear records.
#include "modern_zone_land.h"
#include "modern_zone_events.h"
ZoneBook zones;
Stage zoneStage{};
bool inZone=false,zoneSaveFailed=false;
int zoneBought=0,zonePowers=0;
vector<int> zoneCards;
int zoneParent()const{
    if(world>0)for(auto& d:decorations)
        if(d.world==world&&string_view(d.key).starts_with("danger")&&done.contains(d.parent))
            for(int i=0;i<int(std::size(stages));++i)if(stages[i].id==d.parent)return i;
    return -1;
}
bool storeZone(const ZoneRun& next,int delta=0){
    auto& wallet=host.wallet;
    if(wallet.balance+delta<0||!validZone(world,next))return false;
    ZoneBook trial=zones;
    trial[world]=next;
    if(host.saveZones){
        if(!host.saveZones(trial,delta,wallet))return false;
        zones.swap(trial);
    }else{
        zones.swap(trial);
        int old=wallet.balance;
        wallet.balance=min(100000000,old+delta);
        if(!save.empty()&&!saveProgress()){
            wallet.balance=old;zones.swap(trial);return false;
        }
    }
    return true;
}
int zonePayout()const{
    auto& z=zones.at(world);
    int clears=z.depth-1,limit=int(std::size(zoneRanks));
    return clears>0?int(min(100000000LL,zoneRanks[min(clears,limit)-1]+
         1LL*max(0,clears-limit)*zoneRankStep)):0;
}
int zoneFoodLimit()const{
    if(host.gardenUpgrades)for(auto& s:stages)
        if(s.reward=="upgrade_pf_slots_lvl1"&&done.contains(s.id))return 4;
    return 3;
}
bool prepareZone(){
    if(zoneParent()<0)return false;
    auto& rule=zoneRules[world-1];
    ZoneRun z;
    if(zones.contains(world))z=zones.at(world);
    if(!z.lives||!z.seed||z.deck.empty()){
        int best=z.best;
        z={};z.lives=zoneLives;z.seed=unsigned(rng())|1u;
        z.best=best;z.deck=rule.starters;
        if(!storeZone(z))return false;
    }
    zoneCards.clear();
    for(int k:z.deck)if(k<0||k>=int(std::size(seeds)))return false;
    if(z.pick>=0)return true;
    // Returning from the chooser must not reroll the card selection.
    mt19937 gen(z.seed+0x9e3779b9u*z.depth);
    vector<int> pool,weights;
    auto add=[&](int k,int weight){pool.push_back(k);weights.push_back(weight);};
    for(int k=0;k<int(std::size(seeds));++k)
        if((k<5||(*unlockDay[k]&&done.contains(unlockDay[k])))&&
            !count(z.deck.begin(),z.deck.end(),k)&&!count(rule.excluded.begin(),rule.excluded.end(),k))add(k,100);
    if(z.mowers!=31)add(-1,zoneMowerWeight);
    if(z.food<zoneFoodLimit())add(-2,zoneFoodWeight);
    add(-3,zoneSunWeight);
    while(!pool.empty()&&zoneCards.size()<4){
        int i=discrete_distribution<int>(weights.begin(),weights.end())(gen);
        zoneCards.push_back(pool[i]);
        pool.erase(pool.begin()+i);weights.erase(weights.begin()+i);
    }
    return true;
}
void zoneChoose(int i){
    if(i<0||i>=int(zoneCards.size()))return;
    auto z=zones.at(world);
    if(z.pick>=0)return;
    int k=zoneCards[i];
    if(k>=0)z.deck.push_back(k);
    else if(k==-1)z.mowers|=(z.mowers+1)&~z.mowers;
    else if(k==-2)z.food=min(zoneFoodLimit(),z.food+1);
    else z.sun+=50;
    z.pick=i;
    zoneSaveFailed=!storeZone(z,i==3?-zonePrice:0);
}
void zoneResult(bool win){
    auto z=zones.at(world);
    if(win){
        z.best=max(z.best,z.depth);
        ++z.depth;
        z.food=food;z.sun=0;z.pick=-1;
        z.mowers=0;
        for(int r=0;r<5;++r)if(mower[r]==371)z.mowers|=1<<r;
    }else if(--z.lives<=0){
        int best=z.best;z={};z.best=best;z.lives=0;
    }
    zoneSaveFailed=!storeZone(z);
    // DangerRoom levels suppress Adventure awards. Unused mowers carry over.
    if(win)for(auto& c:coins)takeCoin(c);
    coins.clear();entered=false;countFrom=host.wallet.balance;
}
void makeZone(int parent){
    auto& z=zones.at(world);
    auto& rule=zoneRules[world-1];
    int depth=z.depth;
    mt19937 gen(z.seed^unsigned(depth)*0x85ebca6bu);
    auto draw=[&](int a,int b){return uniform_int_distribution<int>(a,b)(gen);};
    auto& s=zoneStage;
    s={};s.wi=world;s.day=depth;s.world=rule.world;s.id=s.world+"_dangerroom";
    s.lanes=5;s.sun=50+z.sun;s.first=zoneFirst;s.low=.70;s.high=.85;s.mult=1;
    s.drop=rule.drop;s.base=rule.base;s.range=rule.range;s.inc=rule.inc;s.cap=rule.cap;
    s.standFood=s.sunLimit=s.lossLimit=s.plantLimit=-1;
    s.hasMowers=s.choose=s.preset=true;s.powerSet=world==4?2:1;
    s.deck=z.deck;s.street=stages[parent].street;s.street.skip=false;s.street.lineup.clear();
    s.street.out=max(.5,s.street.out);s.street.back=max(.5,s.street.back);
    auto flags=zoneFlags[0],leaves=zoneLeaves[0];
    for(auto& f:zoneFlags)if(depth>=f[0])flags=f;
    for(auto& f:zoneLeaves)if(depth>=f[0])leaves=f;
    s.markers=flags[1];
    // DangerRoomJitteredWaveGenerator rolls the interval and roster once per level.
    int size=draw(flags[2],flags[3]),foodCount=0;
    for(int f=0;f<s.markers;++f)foodCount+=draw(leaves[1],leaves[2]);
    auto pool=rule.pool; // Stage basic first, then up to four different specials.
    int rosterSize=min(5,int(pool.size()));
    for(int i=1;i<rosterSize;++i)swap(pool[i],pool[draw(i,int(pool.size())-1)]);
    pool.resize(rosterSize);
    auto step=rule.step+1LL*rule.growth*depth;
    for(int f=0;f<s.markers;++f){
        for(int i=0;i<size;++i){
            int budget=int(min(60000LL,rule.start+step*int(s.waves.size())));
            auto& w=s.waves.emplace_back();
            w.flag=i==size-1;
            while(budget>0&&w.spawn.size()<50){
                vector<const string*> options;
                for(auto& id:pool)if(breeds.at(id).points<=budget)options.push_back(&id);
                if(options.empty())break;
                auto& id=*options[draw(0,int(options.size())-1)];
                w.spawn.push_back({id,-1,9,9,0});
                budget-=max(1,int(breeds.at(id).points));
            }
            if(w.spawn.empty())w.spawn.push_back({rule.pool.front(),-1,9,9,0});
            if(w.flag)w.spawn.push_back({rule.flag,-1,9,9,0});
        }
    }
    zoneLand(s,depth,gen);zoneEvents(s,depth,gen);
    vector<vector<Spawn*>> carriers;
    auto assignFood=[&](vector<Spawn*>& row){
        row[draw(0,int(row.size())-1)]->food=true;
        --foodCount;
    };
    for(auto& w:s.waves){
        vector<Spawn*> wave;
        for(auto& spawn:w.spawn){
            auto& id=spawn.id;
            if(id==rule.flag)continue;
            if(breeds.at(id).canCarryFood)wave.push_back(&spawn);
            auto& preview=s.street.lineup;
            if(preview.size()<12&&!count(preview.begin(),preview.end(),id))preview.push_back(id);
        }
        if(wave.empty())continue;
        if(w.flag&&foodCount>0)assignFood(wave);
        else carriers.push_back(std::move(wave));
    }
    while(foodCount>0&&!carriers.empty()){
        int i=draw(0,int(carriers.size())-1);
        assignFood(carriers[i]);
        carriers.erase(carriers.begin()+i);
    }
}
