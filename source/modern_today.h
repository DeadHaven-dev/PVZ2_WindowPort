// Modern Day can mix multiple eras in one lane. Dispatch by breed, not background.
static int nativeEra(string_view id){
    if(id.starts_with("beach"))return 10;
    if(id.starts_with("dino"))return 9;
    if(id.starts_with("eighties"))return 8;
    if(id.starts_with("dark"))return 7;
    if(id.starts_with("future")||id=="football_mech"||id=="disco_mech"||id=="mech_cone")return 6;
    if(id.starts_with("lostcity"))return 5;
    if(id.starts_with("iceage"))return 4;
    if(id.starts_with("cowboy")||id.starts_with("west_")||id.starts_with("chicken")||
       id=="prospector"||id=="piano"||id=="poncho")return 3;
    if(id.starts_with("pirate")||id=="cannon"||id=="swashbuckler"||id=="barrelroller"||id=="seagull")return 2;
    if(id.starts_with("tutorial")||id.starts_with("modern_"))return 11;
    return 1;
}
void openRift(const Portal& p){
    auto& rule=(p.roster.empty()?riftRules:zoneRifts).at(p.id);
    auto& gate=portals.emplace_back(Rift{p.c,p.r,p.roster.empty()?rule.pool:p.roster,&rule,0,duration("portal/spawn")});
    shuffle(gate.ids.begin(),gate.ids.end(),rng);
    audio.play("Play_UI_Modern_Portal_Start");
}
void tickRifts(){
    for(auto& gate:portals){
        gate.time+=dt;
        if(gate.closing||(gate.wait-=dt)>0)continue;
        if(gate.ids.empty()){
            gate.closing=true;gate.time=0;
            audio.play("Play_UI_Modern_Portal_End");
        }else{
            auto& rule=*gate.rule;
            spawn(gate.ids.back(),gate.r,cx(gate.c)+rule.offset*cw/64);
            gate.ids.pop_back();
            gate.wait=gate.ids.empty()?.6:roll(rule.low,rule.high);
        }
    }
    erase_if(portals,[&](auto& g){return g.closing&&g.time>=duration("portal/end");});
}
void drawRifts(double){
    for(auto& g:portals){
        double lead=duration("portal/spawn");
        bool loop=!g.closing&&g.time>=lead;
        pose(g.closing?"portal/end":loop?"portal/loop":"portal/spawn",g.time-(loop?lead:0),cx(g.c),cy(g.r)+39);
    }
}

// Beghouled uses the live plants as the tiles. Moving one preserves health and cooldown.
const MatchRules* match=nullptr;
static constexpr int matchCols=8,matchSize=matchCols*5;
using Board=array<int,matchSize>;
vector<int> palette;
int cascade=0,matches=0,held=-1,swapA=-1,swapB=-1;bool matchDirty=false;
double slideTime=0,slideLength=.16;
array<bool,matchSize> craters{};
bool matchFull()const{return plants.size()+count(craters.begin(),craters.end(),true)==matchSize;}
void startSlide(double seconds){
    slideTime=slideLength=seconds;held=-1;matchDirty=true;
}
void matchLoss(const Plant& p){
    // A mushroom that expires on its own leaves room for a replacement.
    if(p.k!=46||p.age<puffTime)craters[p.r*matchCols+p.c]=true;
    matchDirty=true;held=-1;
}
array<double,matchSize> driftX{},driftY{};
Board matchBoard(){
    Board grid;grid.fill(-1);
    for(auto& p:plants)if(p.hp>0&&p.c<matchCols)grid[p.r*matchCols+p.c]=p.k;
    return grid;
}
struct MatchRun {int start,step,length;};
static bool markMatches(const Board& grid,vector<MatchRun>* runs=nullptr){
    // Resolve from left to right, then top to bottom. A cross counts twice.
    for(int c=0;c<matchCols;++c)for(int i=c;i<matchSize;i+=matchCols)if(grid[i]>=0){
        for(int step:{1,matchCols}){
            int pos=step==1?c:i/matchCols;
            if(pos&&grid[i-step]==grid[i])continue;
            int limit=step==1?matchCols:5,n=1;
            while(pos+n<limit&&grid[i+n*step]==grid[i])++n;
            if(n<3)continue;
            if(!runs)return true;
            runs->push_back({i,step,n});
        }
    }
    return runs&&!runs->empty();
}
void resolveMatches(const vector<MatchRun>& runs,Board& clear){
    // Snapshot boosts before scoring. A crossing cannot power the same plant twice.
    Board powers{},charge{};
    for(auto& p:plants)if(p.hp>0&&p.c<matchCols)
        powers[p.r*matchCols+p.c]=p.burst>0||p.anim=="plantfood";
    for(auto [start,step,n]:runs){
        audio.play("Play_UI_MiniGame_Beghouled_Match",.275f,false,exp2f(min(cascade,12)/12.f));
        if(++matches>=match->goal){finish(true);return;}
        int target=start;
        bool powered=true;
        for(int j=0,i=start;j<n;++j,i+=step){
            if(i==swapA||i==swapB)target=i;
            powered&=powers[i]!=0;
            ++clear[i];
        }
        if(n>=4&&charge[target]>=0)charge[target]=1;
        if(powered)for(int j=0;j<n;++j)charge[start+j*step]=-1;
        // Beghouled module 0x2257660. Each preceding line adds one sun, including cascades.
        int count=powered?5:clamp(n-2+cascade+(n>4?2:0),1,5);
        ++cascade;
        double x=viewX(232+64*(start%matchCols)+(step==1?40*(n-1):0));
        double y=viewY(222+76*(start/matchCols)+(step==matchCols?40*(n-1):0));
        for(int j=0;j<count;++j)drops.push_back({x,y,y,0,sunValue,false,roll(-40,40),0,roll(170,340)});
    }
    for(int i=0;i<matchSize;++i)if(clear[i]){
        int c=i%matchCols,r=i/matchCols;
        if(charge[i]>=0&&(powers[i]||clear[i]>1||charge[i])){
            if(auto p=at(c,r);p&&(powers[i]||canFeed(*p))){
                if(!powers[i])feed(*p);
                clear[i]=0;continue;
            }
        }
        effects.push_back({"splat/animation",cx(c),cy(r)});
    }
}
static pair<int,int> hint(Board grid){
    for(int i=0;i<matchSize;++i)for(int delta:{1,matchCols}){
        int j=i+delta;
        if(j>=matchSize||(delta==1&&j%matchCols==0)||grid[i]<0||grid[j]<0||grid[i]==grid[j])continue;
        swap(grid[i],grid[j]);if(markMatches(grid))return {i,j};
        swap(grid[i],grid[j]);
    }
    return {-1,-1};
}
void shuffleMatch(){
    plants.clear();swapA=swapB=held=-1;
    Board grid;
    for(int tries=0;tries<256;++tries){
        for(int i=0;i<matchSize;++i){
            if(craters[i]){grid[i]=-1;continue;}
            int k;
            do{k=palette[pick(int(palette.size()))];}
            while((i%matchCols>1&&grid[i-1]==k&&grid[i-2]==k)||
                  (i>=2*matchCols&&grid[i-matchCols]==k&&grid[i-2*matchCols]==k));
            grid[i]=k;
        }
        if(hint(grid).first>=0)break;
        // Even a completely blocked board needs a free way back into play.
        if(tries==127)craters.fill(false);
    }
    for(int i=0;i<matchSize;++i)if(grid[i]>=0)plant(i%matchCols,i/matchCols,grid[i]);
}
void reshuffle(){
    if(power.kind!=PowerShuffle||power.left>0||!activatePower())return;
    // Refill from the upgraded palette. Craters stay at their original cells.
    shuffleMatch();
    driftX.fill(0);driftY.fill(-5*rh);startSlide(.5);
    audio.play("Play_UI_MiniGame_Beghouled_Shuffle");
}
void shovelMatch(int i){
    if(power.left>0)return;
    auto p=at(i%matchCols,i/matchCols);
    if((!p&&!craters[i])||!activatePower())return;
    if(craters[i]){
        craters[i]=false;audio.play("Play_UI_MiniGame_Beghouled_CraterRemove");
    }else plants.erase(plants.begin()+(p-plants.data()));
    held=-1;matchDirty=true;
}
void upgradeChoices(){
    deck.clear();
    for(auto [from,to]:match->upgrades)
        if(count(palette.begin(),palette.end(),from))deck.push_back(to);
    cooldown.assign(deck.size(),0);
}
void startMatch(){
    craters.fill(false);
    palette=match->initial;sun=0;waveTimer=match->rounds.front().delay;
    shuffleMatch();upgradeChoices();
}
void upgradeMatch(int j){
    if(power.kind>=0||age<0||j<0||j>=int(deck.size())||sun<cost(deck[j]))return;
    int k=deck[j];
    for(auto [from,to]:match->upgrades)if(to==k){
        sun-=cost(k);audio.play("Play_UI_MiniGame_Beghouled_Upgrade");
        replace(palette.begin(),palette.end(),from,k);
        for(auto& p:plants)if(p.k==from)p=makePlant(p.c,p.r,k);
        upgradeChoices();held=-1;return;
    }
}
void matchCell(int c,int r){
    if(c>=matchCols||slideTime>0||matchDirty)return;
    int i=r*matchCols+c;
    if(power.kind==PowerShovel){shovelMatch(i);return;}
    if(power.kind>=0||craters[i]||!at(c,r))return;
    if(i==held){held=-1;return;}
    int x=held%matchCols,y=held/matchCols;
    if(held<0||abs(x-c)+abs(y-r)!=1){held=i;audio.play("Play_UI_MiniGame_Beghouled_Click");return;}
    auto a=at(x,y),b=at(c,r);
    if(a&&b&&a->k!=b->k){
        auto grid=matchBoard();swap(grid[held],grid[i]);
        if(markMatches(grid)){
            swap(a->c,b->c);swap(a->r,b->r);
            driftX.fill(0);driftY.fill(0);
            driftX[i]=(x-c)*cw;driftX[held]=-driftX[i];
            driftY[i]=(y-r)*rh;driftY[held]=-driftY[i];
            swapA=held;swapB=i;startSlide(.16);audio.play("click");
        }
    }
    held=-1;
}
void tickMatch(){
    if(age>0&&(waveTimer-=dt)<=1e-7){
        auto round=&match->rounds.front();
        for(auto& phase:match->rounds)if(matches>=phase.threshold)round=&phase;
        spawn(round->pool[pick(int(round->pool.size()))],-1,1215);
        waveTimer=round->delay;
    }
    if(slideTime>0){
        slideTime-=dt;
        if(slideTime>1e-8)return;
        slideTime=0;
    }
    if(!matchDirty&&matchFull())return;
    auto grid=matchBoard();Board clear{};
    vector<MatchRun> lines;
    bool runs=markMatches(grid,&lines);
    if(!runs&&matchFull()){
        if(hint(grid).first<0){shuffleMatch();audio.play("Play_UI_MiniGame_Beghouled_Shuffle");}
        cascade=0;swapA=swapB=-1;
        matchDirty=false;return;
    }
    if(runs){
        resolveMatches(lines,clear);
        if(matches>=match->goal)return;
    }
    swapA=swapB=-1;
    held=-1;driftX.fill(0);driftY.fill(0);
    erase_if(plants,[&](auto& p){return clear[p.r*matchCols+p.c]!=0;});
    for(int c=0;c<matchCols;++c){
        // Craters block landing, but plants can fall past them.
        int to=4;
        for(int r=4;r>=0;--r)if(auto p=at(c,r)){
            while(to>=0&&craters[to*matchCols+c])--to;
            driftY[to*matchCols+c]=(r-to)*rh;
            p->r=to--;
        }
        for(int r=0;r<=to;++r)if(!craters[r*matchCols+c]){
            plant(c,r,palette[pick(int(palette.size()))]);
            driftY[r*matchCols+c]=-(to+1)*rh;
        }
    }
    startSlide(.5);
}
