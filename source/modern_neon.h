// Inside Game. Concert actions run independently of each musician's looping PAM.
struct SoundWave {int row;double x,age;int column;};
vector<SoundWave> rays;
const ConcertAction* concertAction=nullptr;
int repeats=0,sinceFood=0;
double actionTime=0,concertWait=0;
void concertStart(){
    auto& set=concertSets[boss.phase];
    boss.hp=boss.rule().hp;boss.play(set.clip);
    concertAction=nullptr;repeats=sinceFood=0;actionTime=0;
    concertWait=roll(boss.rule().idleMin,boss.rule().idleMax);
    scheduledJam=set.jam;setJam(scheduledJam);
}
void summonWave(const auto& a,int lane=-1){
    int budget=a.low+pick(a.high-a.low+1);
    auto first=enemies.size();
    vector<int> rows{0,1,2,3,4};shuffle(rows.begin(),rows.end(),rng);
    while(budget>0){
        vector<const string*> eligible;
        for(auto& id:a.pool)if(breeds.at(id).points>0&&breeds.at(id).points<=budget)eligible.push_back(&id);
        if(eligible.empty())break;
        auto& id=*eligible[pick(int(eligible.size()))];
        budget-=int(breeds.at(id).points);
        spawn(id,lane>=0?lane:rows[(enemies.size()-first)%5],cx(boss.script->grid.col+a.offset)+roll(-a.variance,a.variance),roll(0,a.end-a.begin));
    }
    if(enemies.size()>first&&sinceFood++>=a.food){
        enemies[first+pick(int(enemies.size()-first))].food=true;sinceFood=0;
    }
    ++boss.volley;
}
void concertMove(const ConcertAction& a){
    concertAction=&a;
    if(a.drop){
        vector<Cell> tiles;vector<int> weights;
        for(int r=0;r<5;r++)for(int c=a.first;c<=a.last;++c){
            if(stone(c,r))continue;
            tiles.push_back({c,r});
            bool adjacent=false;
            for(auto& p:plants)if(p.hp>0&&abs(p.c-c)<=1&&abs(p.r-r)<=1){adjacent=true;break;}
            weights.push_back(at(c,r)?a.plantWeight:adjacent?a.nearWeight:a.emptyWeight);
        }
        if(tiles.empty()){repeats=0;concertAction=nullptr;return;}
        boss.targets={tiles[discrete_distribution<int>(weights.begin(),weights.end())(rng)]};
        boss.lockTime=0;actionTime=a.drop;
    }else if(a.clear){
        vector<Grave*> live;
        for(auto& g:graves)if(g.kind==5&&g.hp>0&&g.timer<=0)live.push_back(&g);
        if(live.empty()){repeats=0;concertAction=nullptr;return;}
        auto& g=*live[pick(int(live.size()))];
        g.timer=duration("speakers/flash")+duration("speakers/blast");g.age=0;
        actionTime=a.clear;
    }else actionTime=a.begin;
}
void speakerTick(){
    for(auto& g:graves)if(g.kind==5&&g.hp>0){
        if(mower[g.r]>371&&mower[g.r]<1400&&abs(mower[g.r]-cx(g.c))<35){g.hp=0;continue;}
        double prev=g.age;g.age+=dt;
        if(g.timer<=0)continue;
        double flash=duration("speakers/flash");
        for(auto& cue:speakerCues){
            double at=cue.time+(string_view(cue.clip)=="blast"?flash:0);
            if((string_view(cue.clip)=="flash"||string_view(cue.clip)=="blast")&&prev<=at&&at<g.age)audio.play(cue.event);
        }
        if(prev<=speakerFire&&g.age>speakerFire)rays.push_back({g.r,cx(g.c),0,g.c-1});
        g.timer-=dt;
    }
    for(auto& q:rays){
        q.x-=dt*540;q.age+=dt;
        if(q.column>=0&&q.x<=cx(q.column)){
            if(auto p=at(q.column,q.row);p&&p->burst<=0){
                p->hp=0;effects.push_back({"neonSonicHit/animation",cx(p->c),cy(p->r)+43});
            }
            --q.column;
        }
    }
    erase_if(rays,[](auto& q){return q.x<leftX-45;});
}
void tickConcert(double length){
    auto& b=boss;
    if(b.dying){
        if(b.t>=length){
            if(b.clip=="die")b.play("die_talk");
            else if(b.clip=="die_talk")b.play("die_exit");
            else finish(true);
        }
        return;
    }
    if(b.clip=="intro"){if(b.t>=length)concertStart();return;}
    if(b.t>=length)b.t-=length;
    speakerTick();
    if(concertAction&&actionTime>0){
        auto& a=*concertAction;
        double prev=actionTime;actionTime-=dt;
        if(a.drop&&!b.targets.empty()){
            for(auto& cue:speakerCues)if(string_view(cue.clip)=="drop"&&prev>=speakerHit-cue.time&&actionTime<speakerHit-cue.time)
                audio.play(cue.event);
        }
        if(actionTime>0)return;
        if(a.drop&&!b.targets.empty()){
            auto [c,r]=b.targets.front();b.targets.clear();
            auto p=at(c,r);
            if(!stone(c,r)&&(!p||p->burst<=0)){
                if(p)p->hp=0;
                graves.push_back({c,r,speakerHP,0,speakerHit,5});
                for(auto& plant:plants)if(plant.burst<=0&&abs(c-plant.c)<=1&&abs(r-plant.r)<=1)plant.hp-=sonicDamage;
            }
        }else if(!a.pool.empty())summonWave(a);
        if(repeats>0){--repeats;concertMove(a);return;}
        concertAction=nullptr;
        concertWait=roll(b.rule().idleMin,b.rule().idleMax);
        return;
    }
    if((concertWait-=dt)>0)return;
    auto& moves=concertSets[b.phase].moves;
    bool live=any_of(graves.begin(),graves.end(),[](auto& g){return g.kind==5&&g.hp>0&&g.timer<=0;});
    vector<int> weights;
    for(auto& action:moves)weights.push_back(action.clear&&!live?0:action.weight);
    auto& a=moves[discrete_distribution<int>(weights.begin(),weights.end())(rng)];
    repeats=a.repeatMin+pick(a.repeatMax-a.repeatMin+1);
    concertMove(a);
}
